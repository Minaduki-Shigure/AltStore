#!/bin/sh

set -eu

project_root=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
submodule_root="$project_root/Dependencies/libimobiledevice"
test_source="$project_root/Tests/LibimobiledeviceScopeIDTests.c"
fixed_source="$submodule_root/common/socket.c"
base_commit=9b98387dd8c78a3db388f10d0ac9bf980bbab777
temporary_dir=$(mktemp -d "${TMPDIR:-/tmp}/altstore-scope-id-backport.XXXXXX")

cleanup()
{
	rm -rf "$temporary_dir"
}
trap cleanup EXIT HUP INT TERM

base_source="$temporary_dir/socket-base.c"
git -C "$submodule_root" show "$base_commit:common/socket.c" > "$base_source"

compile_test()
{
	architecture=$1
	socket_source=$2
	output=$3
	sanitized=$4
	sanitizer_flags=

	if [ "$sanitized" = "yes" ]; then
		sanitizer_flags="-fsanitize=address,undefined -fno-omit-frame-pointer"
	fi

	# Word splitting is intentional for the optional sanitizer flags.
	# shellcheck disable=SC2086
	xcrun clang \
		-arch "$architecture" \
		-std=gnu11 \
		-Wall \
		-Wextra \
		-Werror \
		-Wno-unused-parameter \
		-Wno-deprecated-declarations \
		-DHAVE_GETIFADDRS=1 \
		"-DLIBIMOBILEDEVICE_SOCKET_SOURCE=\"$socket_source\"" \
		-I"$submodule_root/common" \
		$sanitizer_flags \
		"$test_source" \
		-o "$output"
}

run_test()
{
	architecture=$1
	binary=$2
	ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 \
		UBSAN_OPTIONS=halt_on_error=1 \
		/usr/bin/arch "-$architecture" "$binary"
}

verify_base_failure()
{
	architecture=$1
	binary="$temporary_dir/scope-id-base-$architecture"

	compile_test "$architecture" "$base_source" "$binary" no
	set +e
	output=$(run_test "$architecture" "$binary" 2>&1)
	status=$?
	set -e

	if [ "$status" -eq 0 ]; then
		echo "error: pinned source no longer reproduces the scope_id bug on $architecture" >&2
		exit 1
	fi

	case $output in
		*"FAIL fallback candidate: expected 11, got 15"*) ;;
		*)
			echo "$output" >&2
			echo "error: fallback candidate regression was not reproduced on $architecture" >&2
			exit 1
			;;
	esac

	case $output in
		*"FAIL matching address: expected 11, got 15"*) ;;
		*)
			echo "$output" >&2
			echo "error: matching-address regression was not reproduced on $architecture" >&2
			exit 1
			;;
	esac

	echo "PASS $architecture: pinned source reproduces both ordering failures"
}

verify_fixed_source()
{
	architecture=$1
	sanitized=$2
	suffix=$sanitized
	binary="$temporary_dir/scope-id-fixed-$architecture-$suffix"

	compile_test "$architecture" "$fixed_source" "$binary" "$sanitized"
	run_test "$architecture" "$binary"
	echo "PASS $architecture ($sanitized sanitizers): backport fixes both ordering failures"
}

for architecture in arm64 x86_64; do
	verify_base_failure "$architecture"
	verify_fixed_source "$architecture" no
	verify_fixed_source "$architecture" yes
done
