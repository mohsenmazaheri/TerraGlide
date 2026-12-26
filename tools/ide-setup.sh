#!/usr/bin/env bash
# Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
# SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#
# Writes CMakeUserPresets.json (not in git) with the preset "Paraglider Simulator" for Qt Creator, Visual
# Studio and VS Code: the conda environment, its libraries on PATH and the map folder are set, so Build
# and Run work without tools/dev.sh.
#
#   [TG_DEV_ENV=<env>] bash tools/ide-setup.sh
#
# Windows: compiler, headers and libraries of one Visual Studio are written into the preset. IDEs load the
# environment of the newest Visual Studio they find, and headers of one version do not work with the
# compiler of another (error STL1001).
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
ENV_DIR="$(cd "${TG_DEV_ENV:-$ROOT/../tools/envs/terraglide-dev}" && pwd)"
native() { if command -v cygpath >/dev/null; then cygpath -m "$1"; else echo "$1"; fi; }

# "C:\a;C:\b" and a compiler option -> option"C:/a" option"C:/b", quotes escaped for JSON
options() {
  local list="${1//\\//}" option="$2" out="" folder
  local IFS=';'
  for folder in $list; do [[ -n "$folder" ]] && out+=" $option\\\"$folder\\\""; done
  echo "$out"
}

TOOLCHAIN=""
if [[ -d "$ENV_DIR/Library/bin" ]]; then
  # shellcheck source=env/msvc-env.sh
  source "$ROOT/tools/env/msvc-env.sh"
  VC="$(native "$(dirname "$(command -v cl)")")"
  SDK="$(native "$(dirname "$(command -v rc)")")"
  LINK="/machine:x64$(options "$LIB" /LIBPATH:)"
  PREFIX="$(native "$ENV_DIR/Library")"
  PATHS="$(native "$ENV_DIR");$PREFIX/bin;$VC;$SDK;\$penv{PATH}"
  # /X: ignore the INCLUDE variable of whatever environment the IDE has loaded
  TOOLCHAIN="\"CMAKE_CXX_COMPILER\": \"$VC/cl.exe\",
        \"CMAKE_LINKER\": \"$VC/link.exe\",
        \"CMAKE_AR\": \"$VC/lib.exe\",
        \"CMAKE_RC_COMPILER\": \"$SDK/rc.exe\",
        \"CMAKE_MT\": \"$SDK/mt.exe\",
        \"CMAKE_CXX_FLAGS\": \"/DWIN32 /D_WINDOWS /EHsc /X /external:W0$(options "$INCLUDE" /external:I)\",
        \"CMAKE_EXE_LINKER_FLAGS\": \"$LINK\",
        \"CMAKE_SHARED_LINKER_FLAGS\": \"$LINK\",
        \"CMAKE_MODULE_LINKER_FLAGS\": \"$LINK\","
  NINJA="$PREFIX/bin/ninja.exe"
  CMAKE="$PREFIX/bin/cmake.exe"
else
  PREFIX="$ENV_DIR"; PATHS="$PREFIX/bin:\$penv{PATH}"
  NINJA="$PREFIX/bin/ninja"; CMAKE="$PREFIX/bin/cmake"
fi

PRESETS="$ROOT/CMakeUserPresets.json"
cat > "$PRESETS.new" <<EOF
{
  "version": 6,
  "configurePresets": [
    {
      "name": "paraglider",
      "displayName": "Paraglider Simulator",
      "inherits": "dev",
      "binaryDir": "\${sourceDir}/build/ide",
      "cmakeExecutable": "$CMAKE",
      "environment": {
        "TG_DEV_PREFIX": "$PREFIX",
        "PATH": "$PATHS",
        "GDAL_DATA": "$PREFIX/share/gdal",
        "PROJ_DATA": "$PREFIX/share/proj",
        "TG_DATA_DIR": "$(native "$ROOT/data")"
      },
      "cacheVariables": {
        $TOOLCHAIN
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
# Qt Creator offers to reload (and then to configure again) whenever the file is written, even unchanged.
if cmp -s "$PRESETS.new" "$PRESETS"; then
  rm "$PRESETS.new"
  echo "$PRESETS is up to date"
  exit 0
fi
mv "$PRESETS.new" "$PRESETS"
echo "wrote $PRESETS; choose the preset \"Paraglider Simulator\" in the IDE"
echo "Qt Creator with the project already open: Build > Reload CMake Presets, then on the page Configure Project"
echo "tick only \"TerraGlide: Paraglider Simulator\" and press Configure Project"
