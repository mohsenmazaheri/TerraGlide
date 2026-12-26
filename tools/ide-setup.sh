#!/usr/bin/env bash
# Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
# SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#
# Writes CMakeUserPresets.json (not in git) with the preset "Paraglider Simulator" for Qt Creator, Visual
# Studio and VS Code: the conda environment, its libraries on PATH and the map folder are set, so Build
# and Run work without tools/dev.sh.
#
#   [TG_DEV_ENV=<env>] bash tools/ide-setup.sh
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
ENV_DIR="$(cd "${TG_DEV_ENV:-$ROOT/../tools/envs/terraglide-dev}" && pwd)"
native() { if command -v cygpath >/dev/null; then cygpath -m "$1"; else echo "$1"; fi; }

if [[ -d "$ENV_DIR/Library/bin" ]]; then
  PREFIX="$(native "$ENV_DIR/Library")"
  PATHS="$(native "$ENV_DIR");$PREFIX/bin;\$penv{PATH}"
  # "external": the IDE loads the MSVC x64 environment itself.
  EXTRA='"architecture": { "value": "x64", "strategy": "external" },
      "toolset": { "value": "host=x64", "strategy": "external" },'
  COMPILER='"CMAKE_CXX_COMPILER": "cl.exe",'
  NINJA="$PREFIX/bin/ninja.exe"
  CMAKE="$PREFIX/bin/cmake.exe"
else
  PREFIX="$ENV_DIR"; PATHS="$PREFIX/bin:\$penv{PATH}"; EXTRA=""; COMPILER=""
  NINJA="$PREFIX/bin/ninja"; CMAKE="$PREFIX/bin/cmake"
fi

cat > "$ROOT/CMakeUserPresets.json" <<EOF
{
  "version": 6,
  "configurePresets": [
    {
      "name": "paraglider",
      "displayName": "Paraglider Simulator",
      "inherits": "dev",
      "binaryDir": "\${sourceDir}/build/ide",
      "cmakeExecutable": "$CMAKE",
      $EXTRA
      "environment": {
        "TG_DEV_PREFIX": "$PREFIX",
        "PATH": "$PATHS",
        "GDAL_DATA": "$PREFIX/share/gdal",
        "PROJ_DATA": "$PREFIX/share/proj",
        "TG_DATA_DIR": "$(native "$ROOT/data")"
      },
      "cacheVariables": {
        $COMPILER
        "CMAKE_MAKE_PROGRAM": "$NINJA"
      }
    }
  ],
  "buildPresets": [
    { "name": "paraglider", "displayName": "Paraglider Simulator", "configurePreset": "paraglider" }
  ],
  "testPresets": [
    { "name": "paraglider", "inherits": "base", "configurePreset": "paraglider" }
  ]
}
EOF
echo "wrote $ROOT/CMakeUserPresets.json; choose the preset \"Paraglider Simulator\" in the IDE"
