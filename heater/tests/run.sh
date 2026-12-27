#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
govee_dir=$(dirname "$root")
. "$govee_dir/tests/host-build.sh"
build=$(mktemp -d "${TMPDIR:-/tmp}/govee-heater-tests.XXXXXX")
trap 'rm -rf "$build"' EXIT
python3 "$root/tests/schema_test.py"
python3 -B -m unittest discover -s "$root/tests" -p 'test_*.py'
python3 "$root/tests/yaml_policy_fixture.py" "$build/yaml_policy_fixture.h"
for model in 7131 7134; do
  for test in "$root/tests/h$model/"*_test.cpp; do
    name=$(basename "$test" .cpp)
    compile_govee_test -I "$build" "$test" \
      "$root/components/govee_heater/govee_heater.cpp" "$root/components/govee_heater/heater_climate.cpp" \
      -o "$build/h$model-$name"
    "$build/h$model-$name"
    echo "H$model $name passed"
  done
done
