#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
build=$(mktemp -d /private/tmp/h7111-tests.XXXXXX)
trap 'rm -rf "$build"' EXIT
clang++ -std=c++17 -Wall -Wextra -fsanitize=address,undefined "$root/tests/protocol_test.cpp" -o "$build/protocol"
"$build/protocol"
clang++ -std=c++17 -Wall -Wextra -fsanitize=address,undefined -I "$root/tests/stubs" -I "$root/../tests/stubs" "$root/tests/driver_test.cpp" "$root/components/govee_h7111/govee_h7111.cpp" -o "$build/driver"
"$build/driver"
clang++ -std=c++17 -Wall -Wextra -fsanitize=address,undefined -I "$root/tests/stubs" -I "$root/../tests/stubs" "$root/tests/auto_test.cpp" "$root/components/govee_h7111/govee_h7111.cpp" -o "$build/auto"
"$build/auto"
echo 'H7111 protocol, driver, Auto, restore, queue and temperature curve tests passed'
