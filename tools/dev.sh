#!/usr/bin/env bash
# Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
# SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#
# Build, test and run TerraGlide against the conda dev environment (Linux, or Git Bash + MSVC on Windows).
#
#   TG_DEV_ENV=<env> bash tools/dev.sh configure|build|test|window-test|run [args...]|shell
#   TG_DEV_ENV=<env> bash tools/dev.sh cmake|ctest <args...>   (any other preset, e.g. CI's `ci`)
#
# TG_DEV_ENV defaults to ../tools/envs/terraglide-dev next to the repository. The preset is `dev`
# (build/dev). `run` starts the demo with data/ as the data root; extra arguments go to the demo.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
ENV_DIR="${TG_DEV_ENV:-$ROOT/../tools/envs/terraglide-dev}"
command -v cygpath >/dev/null && ENV_DIR="$(cygpath -u "$ENV_DIR")"
[[ -d "$ENV_DIR" ]] || { echo "dev environment not found: $ENV_DIR (set TG_DEV_ENV)" >&2; exit 2; }

if [[ -d "$ENV_DIR/Library/bin" ]]; then   # Windows
  PREFIX="$ENV_DIR/Library"
  export PATH="$ENV_DIR:$PREFIX/bin:$ENV_DIR/Scripts:$PATH"
  source "$ROOT/tools/env/msvc-env.sh"
  export CC=cl CXX=cl
  EXE_SUFFIX=.exe
else
  PREFIX="$ENV_DIR"
  export PATH="$PREFIX/bin:$PATH"
  [[ -f "$PREFIX/etc/conda/activate.d/activate-gxx_linux-64.sh" ]] && \
    { set +u; CONDA_PREFIX="$PREFIX" source "$PREFIX/etc/conda/activate.d/activate-gxx_linux-64.sh"; set -u; }
  export LD_LIBRARY_PATH="$PREFIX/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
  EXE_SUFFIX=
fi
native() { if command -v cygpath >/dev/null; then cygpath -m "$1"; else echo "$1"; fi; }
export TG_DEV_PREFIX="$(native "$PREFIX")"
export GDAL_DATA="$(native "$PREFIX/share/gdal")" PROJ_DATA="$(native "$PREFIX/share/proj")"

cd "$ROOT"
case "${1:-}" in
  configure) cmake --preset dev ;;
  build) [[ -f build/dev/CMakeCache.txt ]] || cmake --preset dev; cmake --build --preset dev ;;
  test) ctest --preset dev ;;
  run) shift; "build/dev/ParagliderSimulator$EXE_SUFFIX" --data "$ROOT/data" "$@" ;;
  window-test) shift; QT_FORCE_STDERR_LOGGING=1 "build/dev/tst_window$EXE_SUFFIX" "$@" ;; # needs a screen and the maps
  shell) exec "${SHELL:-bash}" ;;
  cmake|ctest) tool="$1"; shift; "$tool" "$@" ;;
  *) echo "usage: tools/dev.sh configure|build|test|window-test|run [args]|shell|cmake <args>|ctest <args>" >&2; exit 2 ;;
esac
