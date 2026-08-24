#!/bin/sh

set -eu

if [ "$#" -ne 3 ]; then
	echo "usage: $0 SOURCE PATCH OUTPUT" >&2
	exit 64
fi

source_file=$1
patch_file=$2
output_file=$3
output_dir=${output_file%/*}
temporary_dir=$(mktemp -d "${TMPDIR:-/tmp}/altstore-libimobiledevice.XXXXXX")

cleanup()
{
	rm -rf "$temporary_dir"
}
trap cleanup EXIT HUP INT TERM

mkdir -p "$temporary_dir/common" "$output_dir"
cp "$source_file" "$temporary_dir/common/socket.c"
/usr/bin/patch --silent -d "$temporary_dir" -p1 < "$patch_file"

if grep -q 'sin6_scope_id > addr->sin6_scope_id' "$temporary_dir/common/socket.c"; then
	echo "error: libimobiledevice scope_id patch was not applied completely" >&2
	exit 1
fi

mv "$temporary_dir/common/socket.c" "$output_file"
