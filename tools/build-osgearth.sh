#!/usr/bin/env bash
# Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
# SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#
# Builds osgEarth from source against a conda-forge environment (OpenSceneGraph, GDAL, CURL, SQLite,
# GEOS, spdlog) and installs it into that environment. Linux and Windows (Git Bash + MSVC).
#
#   TG_DEV_ENV=<conda env> bash tools/build-osgearth.sh [--src <dir>] [--version 3.8.1] [--clean] [--if-missing]
#                                                     [--archive <file.tar.gz>]
#
# Without --src the source is cloned (shallow, without the 200 MB data/ and docs/ folders) next to the
# environment (<env>/../../src/osgearth-<ver>). --if-missing does nothing when osgEarth is installed.
# --archive unpacks a finished build from that file, or writes the file after building (used by CI).
set -euo pipefail

VERSION=3.8.1
SRC=""
CLEAN=0
IF_MISSING=0
ARCHIVE=""
while [[ $# -gt 0 ]]; do
  case "$1" in
    --src) SRC="$2"; shift 2 ;;
    --version) VERSION="$2"; shift 2 ;;
    --clean) CLEAN=1; shift ;;
    --if-missing) IF_MISSING=1; shift ;;
    --archive) ARCHIVE="$2"; shift 2 ;;
    *) echo "unknown option $1" >&2; exit 2 ;;
  esac
done

[[ -n "${TG_DEV_ENV:-}" ]] || { echo "set TG_DEV_ENV to the conda environment" >&2; exit 2; }
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
command -v cygpath >/dev/null && TG_DEV_ENV="$(cygpath -u "$TG_DEV_ENV")"

if [[ -d "$TG_DEV_ENV/Library/bin" ]]; then          # Windows conda layout
  PREFIX="$TG_DEV_ENV/Library"
  export PATH="$TG_DEV_ENV:$PREFIX/bin:$TG_DEV_ENV/Scripts:$PATH"
  # shellcheck source=env/msvc-env.sh
  source "$ROOT/tools/env/msvc-env.sh"
  export CC=cl CXX=cl
else
  PREFIX="$TG_DEV_ENV"
  export PATH="$PREFIX/bin:$PATH"
fi

if [[ $IF_MISSING == 1 ]] && compgen -G "$PREFIX/lib/cmake/osgearth/*onfig.cmake" >/dev/null; then
  echo "osgEarth already installed in $PREFIX"
  exit 0
fi

if [[ -n "$ARCHIVE" && -s "$ARCHIVE" ]]; then
  tar -xzf "$ARCHIVE" -C "$PREFIX"
  echo "osgEarth $VERSION unpacked into $PREFIX"
  exit 0
fi

SRC="${SRC:-$TG_DEV_ENV/../../src/osgearth-$VERSION}"
if [[ ! -f "$SRC/CMakeLists.txt" ]]; then
  rm -rf "$SRC"
  git clone --depth 1 --filter=blob:none --no-checkout --branch "osgearth-$VERSION" \
    https://github.com/pelicanmapping/osgearth.git "$SRC"
  git -C "$SRC" sparse-checkout set --no-cone '/*' '!/data/' '!/docs/' '!/src/osgEarthImGui/'
  git -C "$SRC" checkout "osgearth-$VERSION"
fi
BUILD="$SRC/../build-osgearth-$VERSION"
[[ $CLEAN == 1 ]] && rm -rf "$BUILD"

to_native() { if command -v cygpath >/dev/null; then cygpath -m "$1"; else echo "$1"; fi; }

cmake -S "$(to_native "$SRC")" -B "$(to_native "$BUILD")" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="$(to_native "$PREFIX")" \
  -DCMAKE_PREFIX_PATH="$(to_native "$PREFIX")" \
  -DOSGEARTH_BUILD_SHARED_LIBS=ON \
  -DOSGEARTH_BUILD_TOOLS=ON \
  -DOSGEARTH_BUILD_EXAMPLES=OFF \
  -DOSGEARTH_BUILD_TESTS=OFF \
  -DOSGEARTH_BUILD_DOCS=OFF \
  -DOSGEARTH_BUILD_IMGUI_NODEKIT=OFF \
  -DOSGEARTH_BUILD_ZIP_PLUGIN=OFF \
  -DOSGEARTH_ENABLE_S3=OFF \
  -DOSGEARTH_INSTALL_SHADERS=OFF \
  -DCMAKE_DISABLE_FIND_PACKAGE_Protobuf=ON
# Protobuf is off: osgEarth links it without the abseil libraries recent protobuf needs (LNK2019 on
# absl::log_internal). It only adds Mapbox vector tiles in 3D, which TerraGlide does not use.

cmake --build "$(to_native "$BUILD")" --parallel
cmake --install "$(to_native "$BUILD")"
echo "osgEarth $VERSION installed into $PREFIX"
if [[ -n "$ARCHIVE" ]]; then
  # The manifest lists absolute paths below the prefix.
  tr -d '\r' < "$BUILD/install_manifest.txt" | sed "s|^$(to_native "$PREFIX")/||" > "$BUILD/installed.txt"
  tar -czf "$ARCHIVE" -C "$PREFIX" -T "$BUILD/installed.txt"
  ls -la "$ARCHIVE"
fi
