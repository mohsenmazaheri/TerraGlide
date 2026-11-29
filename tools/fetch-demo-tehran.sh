#!/usr/bin/env bash
# Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
# SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
#
# Builds the small offline Tehran demo data set in data/ (Linux, macOS, Git Bash on Windows).
#
# Needs on PATH: curl, gdalwarp, ogr2ogr (GDAL >= 3.6) and a python with the `pmtiles` package.
# Easiest: the conda-forge environment
#   micromamba create -p <env> -c conda-forge python=3.12 gdal osmium-tool pmtiles
# then run this script with that environment activated (or TG_ENV=<env>).
#
# Existing raw files and outputs are kept; pass --force to rebuild the outputs.
set -euo pipefail

FORCE=0; [[ "${1:-}" == "--force" ]] && FORCE=1
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
RAW="$ROOT/data/raw"; OUT="$ROOT/data/demo-tehran"
mkdir -p "$RAW/copernicus-dem" "$RAW/osm-bbbike" "$OUT"

if [[ -n "${TG_ENV:-}" ]]; then
  command -v cygpath >/dev/null && TG_ENV="$(cygpath -u "$TG_ENV")"   # D:/x -> /d/x in Git Bash
  if [[ -d "$TG_ENV/Library/bin" ]]; then                             # Windows conda env
    export PATH="$TG_ENV:$TG_ENV/Library/bin:$TG_ENV/Scripts:$PATH"
    export GDAL_DATA="$TG_ENV/Library/share/gdal" PROJ_DATA="$TG_ENV/Library/share/proj"
  else
    export PATH="$TG_ENV/bin:$PATH"
  fi
fi
export MSYS2_ARG_CONV_EXCL="/vsicurl/"   # keep Git Bash from rewriting GDAL virtual paths

# Demo area: Tehran city + Alborz foothills (lon/lat, EPSG:4326)
W=51.15; S=35.55; E=51.65; N=35.95
DEM_ID=Copernicus_DSM_COG_10_N35_00_E051_00_DEM
S2_TCI=https://sentinel-cogs.s3.us-west-2.amazonaws.com/sentinel-s2-l2a-cogs/39/S/WV/2026/9/S2C_39SWV_20260923_0_L2A/TCI.tif
PROTOMAPS_BUILD=https://build.protomaps.com/20261128.pmtiles

need() { [[ $FORCE == 1 || ! -s "$1" ]]; }

echo "== 1/5 Copernicus GLO-30 DEM tile"
if [[ ! -s "$RAW/copernicus-dem/$DEM_ID.tif" ]]; then
  curl -fSL --retry 3 -o "$RAW/copernicus-dem/$DEM_ID.tif" \
    "https://copernicus-dem-30m.s3.amazonaws.com/$DEM_ID/$DEM_ID.tif"
fi

echo "== 2/5 OpenStreetMap extract (BBBike Tehran)"
if [[ ! -s "$RAW/osm-bbbike/Tehran.osm.pbf" ]]; then
  curl -fSL --retry 3 -o "$RAW/osm-bbbike/Tehran.osm.pbf" "https://download.bbbike.org/osm/bbbike/Tehran/Tehran.osm.pbf"
  curl -fSL --retry 3 -o "$RAW/osm-bbbike/CHECKSUM.txt" "https://download.bbbike.org/osm/bbbike/Tehran/CHECKSUM.txt"
  (cd "$RAW/osm-bbbike" && grep "Tehran.osm.pbf" CHECKSUM.txt | head -1 | md5sum -c -)
fi

echo "== 3/5 Elevation and imagery cropped to the demo area"
if need "$OUT/dem_glo30.tif"; then
  gdalwarp -q -overwrite -te $W $S $E $N -of COG -co COMPRESS=DEFLATE -co PREDICTOR=FLOATING_POINT \
    -co OVERVIEWS=AUTO "$RAW/copernicus-dem/$DEM_ID.tif" "$OUT/dem_glo30.tif"
fi
if need "$OUT/imagery_s2_20260923.tif"; then
  # Reads only the needed part of the remote COG (~60 MB of the 357 MB file).
  gdalwarp -q -overwrite --config GDAL_DISABLE_READDIR_ON_OPEN EMPTY_DIR --config GDAL_HTTP_MAX_RETRY 5 \
    --config GDAL_HTTP_MULTIRANGE YES -te $W $S $E $N -te_srs EPSG:4326 -r cubic \
    -of COG -co COMPRESS=JPEG -co QUALITY=88 -co OVERVIEWS=AUTO -co BLOCKSIZE=512 \
    "/vsicurl/$S2_TCI" "$OUT/imagery_s2_20260923.tif"
fi

echo "== 4/5 OSM places and roads for 3D labels (GeoPackage)"
if need "$OUT/osm_tehran.gpkg"; then
  rm -f "$OUT/osm_tehran.gpkg"
  CFG=(--config OSM_CONFIG_FILE "$ROOT/tools/osm/osmconf.ini")
  ogr2ogr -f GPKG "$OUT/osm_tehran.gpkg" "$RAW/osm-bbbike/Tehran.osm.pbf" "${CFG[@]}" -dialect SQLite \
    -nln places -nlt POINT -sql "SELECT osm_id, name, name_fa, name_en, COALESCE(place, natural) AS kind,
      CAST(population AS INTEGER) AS population, CAST(ele AS REAL) AS ele, geometry FROM points
      WHERE place IN ('city','town','suburb','quarter','neighbourhood','village','hamlet','locality','square')
         OR natural IN ('peak','hill')"
  ogr2ogr -f GPKG -update "$OUT/osm_tehran.gpkg" "$RAW/osm-bbbike/Tehran.osm.pbf" "${CFG[@]}" -dialect SQLite \
    -nln roads -nlt LINESTRING -sql "SELECT osm_id, name, name_fa, name_en, highway AS kind, ref,
      bridge='yes' AS bridge, tunnel='yes' AS tunnel, oneway='yes' AS oneway, CAST(layer AS INTEGER) AS layer,
      geometry FROM lines WHERE highway IN ('motorway','motorway_link','trunk','trunk_link','primary',
      'primary_link','secondary','secondary_link','tertiary','tertiary_link','residential','unclassified',
      'living_street')"
fi

echo "== 5/5 2D vector basemap (Protomaps extract -> MBTiles)"
if need "$OUT/basemap_protomaps.mbtiles"; then
  python -I "$ROOT/tools/basemap/pmtiles_extract.py" "$PROTOMAPS_BUILD" "$OUT/basemap_protomaps.mbtiles" \
    --bbox "$W,$S,$E,$N" --maxzoom 15
fi

echo "Done: $OUT"
ls -la "$OUT"
