#!/bin/sh

set -eu

project_root=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
temporary_dir=$(mktemp -d "${TMPDIR:-/tmp}/altstore-scope-id-test.XXXXXX")

cleanup()
{
	rm -rf "$temporary_dir"
}
trap cleanup EXIT HUP INT TERM

source_file="$project_root/Dependencies/libimobiledevice/common/socket.c"
patch_file="$project_root/Patches/libimobiledevice/0001-fix-ipv6-scope-id-lookup.patch"
generated_file="$temporary_dir/socket.c"
original_binary="$temporary_dir/scope-id-test-original"
patched_binary="$temporary_dir/scope-id-test-patched"

compile_test()
{
	test_source=$1
	test_binary=$2

	xcrun clang \
		-std=gnu11 \
		-Wall \
		-Wextra \
		-Werror \
		-Wno-unused-parameter \
		-DHAVE_GETIFADDRS=1 \
		-DALTSTORE_PATCHED_SOCKET_SOURCE="\"$test_source\"" \
		-I"$project_root/Dependencies/libimobiledevice/common" \
		"$project_root/Tests/LibimobiledeviceScopeIDTests.c" \
		-o "$test_binary"
}

compile_test "$source_file" "$original_binary"
set +e
original_output=$("$original_binary" 2>&1)
original_status=$?
set -e

if [ "$original_status" -eq 0 ]; then
	echo "error: pinned libimobiledevice source no longer reproduces the scope_id bug" >&2
	exit 1
fi

case $original_output in
	*"expected en0 scope_id 11, got 15"*) ;;
	*)
		echo "$original_output" >&2
		echo "error: unpatched source failed for an unexpected reason" >&2
		exit 1
		;;
esac

echo "unpatched regression reproduced: [15, 16, 11] -> 15"

"$project_root/Scripts/prepare-libimobiledevice-socket.sh" \
	"$source_file" \
	"$patch_file" \
	"$generated_file"

if grep -q 'sin6_scope_id > addr->sin6_scope_id' "$generated_file"; then
	echo "error: generated socket.c still assumes ordered scope IDs" >&2
	exit 1
fi

compile_test "$generated_file" "$patched_binary"
"$patched_binary"
