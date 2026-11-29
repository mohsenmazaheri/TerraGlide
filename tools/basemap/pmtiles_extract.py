#!/usr/bin/env python3
# Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
# SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
"""Extract a bounding box from a remote (or local) PMTiles v3 archive into an MBTiles file.

Only the directories and the tiles inside the box are read (HTTP range requests), so a small
area can be taken from a planet-sized build without downloading it.

    python pmtiles_extract.py SOURCE OUT.mbtiles --bbox W,S,E,N [--minzoom 0] [--maxzoom 15] [--dry-run]

SOURCE is an https:// URL or a local .pmtiles path. Requires the `pmtiles` package (conda-forge).
"""

from __future__ import annotations

import argparse
import gzip
import json
import math
import sqlite3
import sys
import threading
import time
import urllib.request
from concurrent.futures import ThreadPoolExecutor

from pmtiles.tile import Compression, TileType, deserialize_directory, deserialize_header, find_tile, zxy_to_tileid

USER_AGENT = "terraglide-pmtiles-extract/1.0"


def make_source(src: str):
    """Returns get_bytes(offset, length) for a URL or a local file."""
    if src.startswith(("http://", "https://")):
        def get_bytes(offset: int, length: int) -> bytes:
            req = urllib.request.Request(src, headers={
                "Range": f"bytes={offset}-{offset + length - 1}", "User-Agent": USER_AGENT})
            for attempt in range(5):
                try:
                    with urllib.request.urlopen(req, timeout=60) as resp:
                        data = resp.read()
                    if len(data) != length:
                        raise IOError(f"short read {len(data)} != {length}")
                    return data
                except Exception:  # noqa: BLE001 - retry any network error
                    if attempt == 4:
                        raise
                    time.sleep(1.5 * (attempt + 1))
            raise AssertionError("unreachable")
        return get_bytes

    fh = open(src, "rb")  # noqa: SIM115 - kept open for the run
    lock = threading.Lock()

    def get_local(offset: int, length: int) -> bytes:
        with lock:
            fh.seek(offset)
            return fh.read(length)
    return get_local


def lon_to_x(lon: float, z: int) -> int:
    return min((1 << z) - 1, max(0, int((lon + 180.0) / 360.0 * (1 << z))))


def lat_to_y(lat: float, z: int) -> int:
    lat = max(-85.05112878, min(85.05112878, lat))
    r = math.radians(lat)
    y = (1.0 - math.asinh(math.tan(r)) / math.pi) / 2.0 * (1 << z)
    return min((1 << z) - 1, max(0, int(y)))


def tiles_in_bbox(w: float, s: float, e: float, n: float, minzoom: int, maxzoom: int):
    for z in range(minzoom, maxzoom + 1):
        for x in range(lon_to_x(w, z), lon_to_x(e, z) + 1):
            for y in range(lat_to_y(n, z), lat_to_y(s, z) + 1):
                yield z, x, y


class Archive:
    def __init__(self, get_bytes):
        self.get_bytes = get_bytes
        self.header = deserialize_header(get_bytes(0, 127))
        self._dirs: dict[tuple[int, int], list] = {}
        self._lock = threading.Lock()

    def _directory(self, offset: int, length: int):
        key = (offset, length)
        with self._lock:
            cached = self._dirs.get(key)
        if cached is None:
            cached = deserialize_directory(self.get_bytes(offset, length))
            with self._lock:
                self._dirs[key] = cached
        return cached

    def locate(self, z: int, x: int, y: int):
        """(absolute offset, length) of a tile, or None when the archive has no such tile."""
        h = self.header
        tile_id = zxy_to_tileid(z, x, y)
        offset, length = h["root_offset"], h["root_length"]
        for _ in range(4):
            entry = find_tile(self._directory(offset, length), tile_id)
            if entry is None:
                return None
            if entry.run_length == 0:
                offset, length = h["leaf_directory_offset"] + entry.offset, entry.length
            else:
                return h["tile_data_offset"] + entry.offset, entry.length
        return None

    def metadata(self) -> dict:
        h = self.header
        raw = self.get_bytes(h["metadata_offset"], h["metadata_length"])
        if h["internal_compression"] == Compression.GZIP:
            raw = gzip.decompress(raw)
        return json.loads(raw)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("source")
    ap.add_argument("out")
    ap.add_argument("--bbox", required=True, help="W,S,E,N in degrees")
    ap.add_argument("--minzoom", type=int, default=0)
    ap.add_argument("--maxzoom", type=int, default=15)
    ap.add_argument("--threads", type=int, default=16)
    ap.add_argument("--dry-run", action="store_true", help="only report tile count and size")
    args = ap.parse_args()

    w, s, e, n = (float(v) for v in args.bbox.split(","))
    archive = Archive(make_source(args.source))
    h = archive.header
    if h["tile_type"] != TileType.MVT:
        print(f"unsupported tile type {h['tile_type']}", file=sys.stderr)
        return 2
    maxzoom = min(args.maxzoom, h["max_zoom"])
    coords = list(tiles_in_bbox(w, s, e, n, max(args.minzoom, h["min_zoom"]), maxzoom))

    with ThreadPoolExecutor(args.threads) as pool:
        located = list(pool.map(lambda c: (c, archive.locate(*c)), coords))
    present = [(c, loc) for c, loc in located if loc is not None]
    total = sum(loc[1] for _, loc in present)
    print(f"tiles: {len(present)} of {len(coords)} addressed, z{args.minzoom}-{maxzoom}, "
          f"tile data {total / 1e6:.1f} MB")
    if args.dry_run:
        return 0

    db = sqlite3.connect(args.out)
    db.executescript("""
        DROP TABLE IF EXISTS metadata; DROP TABLE IF EXISTS tiles;
        CREATE TABLE metadata (name TEXT PRIMARY KEY, value TEXT);
        CREATE TABLE tiles (zoom_level INTEGER, tile_column INTEGER, tile_row INTEGER, tile_data BLOB);
        CREATE UNIQUE INDEX tile_index ON tiles (zoom_level, tile_column, tile_row);
    """)
    meta = archive.metadata()
    gzipped = h["tile_compression"] == Compression.GZIP
    rows = {
        "name": meta.get("name", "basemap"),
        "format": "pbf",
        "type": "baselayer",
        "version": str(meta.get("version", "")),
        "description": meta.get("description", ""),
        "attribution": meta.get("attribution", "© OpenStreetMap contributors"),
        "bounds": f"{w},{s},{e},{n}",
        "center": f"{(w + e) / 2},{(s + n) / 2},{min(12, maxzoom)}",
        "minzoom": str(args.minzoom),
        "maxzoom": str(maxzoom),
        "json": json.dumps({"vector_layers": meta.get("vector_layers", [])}, ensure_ascii=False),
    }
    db.executemany("INSERT INTO metadata VALUES (?, ?)", rows.items())

    done = 0

    def fetch(item):
        (z, x, y), (offset, length) = item
        data = archive.get_bytes(offset, length)
        if not gzipped and h["tile_compression"] == Compression.NONE:
            data = gzip.compress(data)  # MBTiles vector tiles are gzip-compressed by convention
        return z, x, (1 << z) - 1 - y, data  # MBTiles rows are TMS (y flipped)

    with ThreadPoolExecutor(args.threads) as pool:
        for z, x, row, data in pool.map(fetch, present):
            db.execute("INSERT INTO tiles VALUES (?, ?, ?, ?)", (z, x, row, data))
            done += 1
            if done % 500 == 0:
                print(f"  {done}/{len(present)}")
    db.commit()
    db.execute("VACUUM")
    db.close()
    print(f"wrote {args.out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
