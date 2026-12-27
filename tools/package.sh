#!/usr/bin/env bash
# Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
# SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#
# Windows: collects the program, its libraries and the map of Yerevan in dist/ParagliderSimulator/, a folder that
# runs with a double-click on ParagliderSimulator.exe and can be copied to another computer. --zip also packs it
# into dist/ParagliderSimulator-<version>-windows-x64.zip for a release.
#
#   [TG_DEV_ENV=<env>] bash tools/package.sh [--zip]
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
ENV_DIR="$(cd "${TG_DEV_ENV:-$ROOT/../tools/envs/terraglide-dev}" && pwd)"
LIB="$ENV_DIR/Library"
[[ -d "$LIB/bin" ]] || { echo "package.sh works on Windows only" >&2; exit 2; }
OUT="$ROOT/dist/ParagliderSimulator"
native() { cygpath -m "$1"; }

bash "$ROOT/tools/dev.sh" cmake --build --preset dev --target terraglide_demo tg_no_spatialite
rm -rf "$OUT"
mkdir -p "$OUT/plugins/platforms" "$OUT/plugins/sqldrivers" "$OUT/plugins/tls" "$OUT/osgPlugins-3.6.5" "$OUT/share" "$OUT/data" "$OUT/licenses"

cp "$ROOT/build/dev/ParagliderSimulator.exe" "$OUT/"
cp "$LIB/lib/qt6/plugins/platforms/qwindows.dll" "$OUT/plugins/platforms/"
cp "$LIB/lib/qt6/plugins/sqldrivers/qsqlite.dll" "$OUT/plugins/sqldrivers/"
cp "$LIB/lib/qt6/plugins/tls/qschannelbackend.dll" "$OUT/plugins/tls/" # https with the certificates of Windows
cp "$ROOT/build/dev/packaging/spatialite.dll" "$OUT/"
printf '[Paths]\nPrefix = .\nPlugins = plugins\n' > "$OUT/qt.conf"
cp "$LIB"/bin/osgPlugins-3.6.5/osgdb_{earth,stbdxt,osgearth_engine_rex,osgearth_vdatum_egm96,osgearth_vdatum_egm2008}.dll \
   "$OUT/osgPlugins-3.6.5/"
cp -r "$LIB/share/proj" "$LIB/share/gdal" "$OUT/share/"

"$LIB/bin/cmake.exe" -DOUT="$(native "$OUT")" "-DSEARCH=$(native "$LIB/bin");$(native "$ENV_DIR")" \
  -P "$(native "$ROOT/cmake/CopyRuntimeDependencies.cmake")"

# Only Yerevan, to keep the download small; people add other cities in the program.
[[ -s "$ROOT/data/demo-yerevan/basemap.mbtiles" ]] || { echo "no map of Yerevan: run tools/fetch-demo-data.sh" >&2; exit 2; }
cp -r "$ROOT/data/demo-yerevan" "$OUT/data/"
cp "$ROOT/LICENSE" "$ROOT/THIRD_PARTY_NOTICES.md" "$ROOT"/resources/fonts/OFL-*.txt "$ROOT/packaging/GPL-3.0.txt" \
   "$OUT/licenses/"
mkdir -p "$OUT/licenses/osgearth"
cp "$ENV_DIR"/../../src/osgearth-*/LICENSE.txt "$OUT/licenses/osgearth/"
"$LIB/bin/cmake.exe" -DOUT="$(native "$OUT")" -DENV="$(native "$ENV_DIR")" -P "$(native "$ROOT/cmake/CollectLicenses.cmake")"
du -sh "$OUT"

if [[ "${1:-}" == --zip ]]; then
  VERSION="$(sed -n 's/^    VERSION \([0-9.]*\)$/\1/p' "$ROOT/CMakeLists.txt")"
  ZIP="ParagliderSimulator-$VERSION-windows-x64.zip"
  cd "$ROOT/dist"
  rm -f "$ZIP"
  "$LIB/bin/cmake.exe" -E tar cf "$ZIP" --format=zip ParagliderSimulator
  sha256sum "$ZIP" | tee "$ZIP.sha256"
  du -sh "$ZIP"
fi
