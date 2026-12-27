#!/usr/bin/env bash
# Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
# SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#
# Builds the offline demo maps in data/ (Linux, macOS, Git Bash on Windows):
#   data/demo-yerevan/  and, if you ask for it,  data/demo-tehran/, each with
#     dem.tif              elevation of the city area, 30 m
#     dem_context.tif      elevation of the wider region, ~90 m (the mountains on the horizon)
#     imagery.tif          Sentinel-2 true colour of the city area, 10 m
#     imagery_context.tif  the same for the wider region, 60 m
#     basemap.mbtiles      OpenStreetMap vector tiles for the 2D map, the place names and the 3D city
#     buildings.mbtiles    only Tehran: OpenStreetMap buildings completed with Microsoft Building Footprints
#
# Needs curl, gdalwarp (GDAL >= 3.6) and a python with the `pmtiles` package on PATH. Easiest:
#   micromamba create -p <env> -c conda-forge python=3.12 gdal pmtiles
#   TG_ENV=<env> bash tools/fetch-demo-data.sh [yerevan] [tehran] [--force]     # Yerevan without a name
#
# Roughly 100 to 150 MB are downloaded per city, 125 MB more for the buildings of Tehran; finished files are kept unless --force is given.
set -euo pipefail

FORCE=0; CITIES=()
for arg in "$@"; do
  case "$arg" in
    --force) FORCE=1 ;;
    tehran|yerevan) CITIES+=("$arg") ;;
    *) echo "usage: fetch-demo-data.sh [tehran] [yerevan] [--force]" >&2; exit 2 ;;
  esac
done
[[ ${#CITIES[@]} -gt 0 ]] || CITIES=(yerevan)

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
RAW="$ROOT/data/raw"

if [[ -n "${TG_ENV:-}" ]]; then
  command -v cygpath >/dev/null && TG_ENV="$(cygpath -u "$TG_ENV")"
  if [[ -d "$TG_ENV/Library/bin" ]]; then
    export PATH="$TG_ENV:$TG_ENV/Library/bin:$TG_ENV/Scripts:$PATH"
    export GDAL_DATA="$TG_ENV/Library/share/gdal" PROJ_DATA="$TG_ENV/Library/share/proj"
  else
    export PATH="$TG_ENV/bin:$PATH"
  fi
fi
export MSYS2_ARG_CONV_EXCL="/vsicurl/"   # keep Git Bash from rewriting GDAL virtual paths
export GDAL_DISABLE_READDIR_ON_OPEN=EMPTY_DIR GDAL_HTTP_MAX_RETRY=8 GDAL_HTTP_RETRY_DELAY=3 GDAL_HTTP_MULTIRANGE=YES

S2=/vsicurl/https://sentinel-cogs.s3.us-west-2.amazonaws.com/sentinel-s2-l2a-cogs
MS_BUILDINGS=https://minedbuildings.z5.web.core.windows.net/global-buildings/2026-02-03/global-buildings.geojsonl/RegionName=Iran
PROTOMAPS=${TG_PROTOMAPS_BUILD:-https://build.protomaps.com/20261226.pmtiles}

native() { if command -v cygpath >/dev/null; then cygpath -m "$1"; else echo "$1"; fi; }
need() { [[ $FORCE == 1 || ! -s "$1" ]]; }
fetch() { [[ -s "$2" ]] || { mkdir -p "$(dirname "$2")"; curl -fSL --retry 5 -o "$2.part" "$1"; mv "$2.part" "$2"; }; }

# warp OUT "W S E N" kind(dem|img) resolution-in-degrees-or-empty sources...
warp() {
  local out="$1" box="$2" kind="$3" res="$4"; shift 4
  need "$out" || return 0
  local opts=(-q -overwrite -te $box -te_srs EPSG:4326 -t_srs EPSG:4326 -of COG -co OVERVIEWS=AUTO)
  [[ -n "$res" ]] && opts+=(-tr "$res" "$res")
  if [[ $kind == dem ]]; then opts+=(-r bilinear -ot Float32 -co COMPRESS=DEFLATE -co PREDICTOR=FLOATING_POINT)
  else opts+=(-r cubic -co COMPRESS=JPEG -co QUALITY=88 -co BLOCKSIZE=512); fi
  gdalwarp "${opts[@]}" "$@" "$(native "$out").tmp.tif"
  mv "$out.tmp.tif" "$out"
}

build_city() {
  local city="$1" out="$ROOT/data/demo-$1" box region; local dem=() scenes=()
  mkdir -p "$out"
  case "$city" in
    tehran)   # the city and the southern slope of the Alborz
      box="51.15 35.55 51.65 35.95"; region="51.0 35.15 52.0 36.0"
      # Copernicus GLO-30 (EGM2008 heights)
      local id=Copernicus_DSM_COG_10_N35_00_E051_00_DEM
      fetch "https://copernicus-dem-30m.s3.amazonaws.com/$id/$id.tif" "$RAW/copernicus-dem/$id.tif"
      dem=("$(native "$RAW/copernicus-dem/$id.tif")")
      scenes=("$S2/39/S/WV/2026/9/S2C_39SWV_20260923_0_L2A/TCI.tif") ;;
    yerevan)  # the city, Ejmiatsin and the Ararat plain; the region reaches Mount Ararat
      box="44.28 40.02 44.76 40.36"; region="44.0 39.5 45.0 40.7"
      # Copernicus GLO-30 is not public for Armenia: SRTM from Terrain Tiles (EGM96 heights)
      local tile
      for tile in N39E044 N40E044; do
        if [[ ! -s "$RAW/terrain-tiles/$tile.hgt" ]]; then
          fetch "https://s3.amazonaws.com/elevation-tiles-prod/skadi/${tile:0:3}/$tile.hgt.gz" "$RAW/terrain-tiles/$tile.hgt.gz"
          gzip -d "$RAW/terrain-tiles/$tile.hgt.gz"
        fi
        dem+=("$(native "$RAW/terrain-tiles/$tile.hgt")")
      done
      scenes=("$S2/38/T/NK/2026/8/S2C_38TNK_20260823_0_L2A/TCI.tif" "$S2/38/S/NJ/2026/8/S2C_38SNJ_20260823_0_L2A/TCI.tif"
              "$S2/38/S/MJ/2026/8/S2C_38SMJ_20260823_0_L2A/TCI.tif" "$S2/38/T/MK/2026/8/S2C_38TMK_20260823_0_L2A/TCI.tif") ;;
  esac

  echo "== $city: elevation"
  warp "$out/dem.tif" "$box" dem "" "${dem[@]}"
  warp "$out/dem_context.tif" "$region" dem 0.000833333 "${dem[@]}"
  echo "== $city: imagery (reads only the needed part of the remote scenes)"
  warp "$out/imagery_context.tif" "$region" img 0.0006 -srcnodata 0 "${scenes[@]}"
  warp "$out/imagery.tif" "$box" img 0.0001 -srcnodata 0 "${scenes[@]}"
  echo "== $city: 2D basemap"
  if need "$out/basemap.mbtiles"; then
    python -I "$(native "$ROOT/tools/basemap/pmtiles_extract.py")" "$PROTOMAPS" "$(native "$out/basemap.mbtiles").part" \
      --bbox "${box// /,}" --maxzoom 15
    mv "$out/basemap.mbtiles.part" "$out/basemap.mbtiles"
  fi
  if [[ $city == tehran ]] && need "$out/buildings.mbtiles"; then
    echo "== $city: buildings (OpenStreetMap has only some of them)"
    local part name=4feead82-d499-422b-94cb-c036c212127a.c000.csv.gz footprints=()
    for part in 123003002/part-00025 123003003/part-00021; do
      fetch "$MS_BUILDINGS/quadkey=$part-$name" "$RAW/ms-buildings/iran-${part%%/*}.csv.gz"
      footprints+=("$(native "$RAW/ms-buildings/iran-${part%%/*}.csv.gz")")
    done
    python -I "$(native "$ROOT/tools/basemap/merge_buildings.py")" "$(native "$out/basemap.mbtiles")" \
      "$(native "$out/buildings.mbtiles").part" "${footprints[@]}" --bbox "${box// /,}"
    mv "$out/buildings.mbtiles.part" "$out/buildings.mbtiles"
  fi
  ls -la "$out"
}

for city in "${CITIES[@]}"; do build_city "$city"; done
