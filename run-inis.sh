#!/bin/bash
set -e

cd "$(dirname "$0")"
ini_dir=${1:-template_inis/tree}

find_qt_bin_windows() {
  local qt_dir="C:/Qt"
  if [ -d "$qt_dir" ]; then
    local qt_bin=$(find "$qt_dir" -type d -name "bin" -print -quit)
    if [ -n "$qt_bin" ]; then
      echo "$qt_bin"
    else
      echo "Error: Qt bin directory not found." >&2
      exit 1
    fi
  else
    echo "Error: Qt directory not found at $qt_dir." >&2
    exit 1
  fi
}

if [[ "$OSTYPE" == "msys" ]] || [[ "$OSTYPE" == "cygwin" ]] || [[ "$OSTYPE" == "win32" ]]; then
  QT_BIN_DIR=$(find_qt_bin_windows)
  export PATH="$QT_BIN_DIR:$PATH"
fi

shopt -s nullglob
inis=("$ini_dir"/*.ini)
if (( ${#inis[@]} == 0 )); then
  echo "No INIs found in $ini_dir" >&2
  exit 1
fi

renderer=""
for build_dir in build/tree-release build/build-projects_*-Release; do
  for candidate in "$build_dir/final_project" "$build_dir/final_project.exe"; do
    if [[ -x "$candidate" && -f "$candidate" ]]; then
      renderer=$candidate
      break 2
    fi
  done
done
if [[ -z "$renderer" ]]; then
  echo "Release build of final_project not found under build/" >&2
  exit 1
fi

for ini in "${inis[@]}"; do
  echo "Running $renderer with $ini"
  "$renderer" "$ini"
done
