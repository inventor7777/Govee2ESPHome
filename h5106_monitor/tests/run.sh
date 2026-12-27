#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
govee_dir=$(dirname "$root")
. "$govee_dir/tests/host-build.sh"
build=$(mktemp -d "${TMPDIR:-/tmp}/govee-h5106-tests.XXXXXX")
trap 'rm -rf "$build"' EXIT
compile_govee_test "$root/tests/protocol_test.cpp" -o "$build/protocol"
"$build/protocol"
compile_govee_test -I "$root/tests/stubs" "$root/tests/component_test.cpp" \
  "$root/components/govee_h5106/govee_h5106.cpp" -o "$build/component"
"$build/component"
echo 'H5106 protocol, replay, timeout, queue and time-sync checks passed'
