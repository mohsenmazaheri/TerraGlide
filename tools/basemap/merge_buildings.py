# Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
# SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
"""Joins the buildings of a basemap with Microsoft Building Footprints into one MBTiles file for the 3D view.

  python -I merge_buildings.py basemap.mbtiles buildings.mbtiles --bbox W,S,E,N footprints.csv.gz...

OpenStreetMap buildings win (they carry heights); a footprint is only added where OpenStreetMap has none.
Every building goes, uncut, into the zoom 15 tile that holds its middle, in a vector tile layer "buildings"
with the optional attribute "height". Both sources: Open Database License (ODbL).
Needs only the standard library.
"""
import argparse
import gzip
import json
import math
import sqlite3
import struct
from collections import defaultdict
from pathlib import Path

ZOOM = 15
EXTENT = 4096
SMALLEST_M2 = 14.0
CELL = 1.0 / 32  # of a tile, about 30 m: the search grid for overlaps


def varint(data, at):
    result = shift = 0
    while True:
        byte = data[at]
        at += 1
        result |= (byte & 127) << shift
        if byte < 128:
            return result, at
        shift += 7


def fields(data):
    at = 0
    while at < len(data):
        key, at = varint(data, at)
        number, wire = key >> 3, key & 7
        if wire == 0:
            value, at = varint(data, at)
        elif wire == 2:
            size, at = varint(data, at)
            value, at = data[at:at + size], at + size
        elif wire in (1, 5):
            size = 8 if wire == 1 else 4
            value, at = data[at:at + size], at + size
        else:
            raise ValueError(f"wire type {wire}")
        yield number, value


def packed(data):
    at = 0
    while at < len(data):
        value, at = varint(data, at)
        yield value


def number(data):
    for field, value in fields(data):
        if field == 2:
            return struct.unpack("<f", value)[0]
        if field == 3:
            return struct.unpack("<d", value)[0]
        if field in (4, 5):
            return value
        if field == 6:
            return (value >> 1) ^ -(value & 1)
    return None


def rings_of(data, scale):
    rings, x, y, commands = [], 0, 0, packed(data)
    for command in commands:
        kind, count = command & 7, command >> 3
        if kind == 7:
            continue
        for _ in range(count):
            dx, dy = next(commands), next(commands)
            x += (dx >> 1) ^ -(dx & 1)
            y += (dy >> 1) ^ -(dy & 1)
            if kind == 1:
                rings.append([])
            rings[-1].append((x * scale, y * scale))
    return rings


def osm_buildings(data):
    """(rings in [0, 1] across the tile, height or None) of every building polygon."""
    for field, layer in fields(gzip.decompress(data)):
        if field != 3:
            continue
        name, keys, values, features, extent = "", [], [], [], 4096
        for number_, value in fields(layer):
            if number_ == 1:
                name = value.decode()
            elif number_ == 2:
                features.append(value)
            elif number_ == 3:
                keys.append(value.decode())
            elif number_ == 4:
                values.append(value)
            elif number_ == 5:
                extent = value
        if name != "buildings":
            continue
        for feature in features:
            parts = dict(fields(feature))
            if parts.get(3) != 3:
                continue
            tags = list(packed(parts.get(2, b"")))
            height = kind = None
            for key, value in zip(tags[::2], tags[1::2]):
                if keys[key] == "height":
                    height = number(values[value])
                elif keys[key] == "kind":
                    kind = dict(fields(values[value])).get(1)
            if kind == b"building_part":  # the program reads these from the basemap itself
                continue
            yield rings_of(parts[4], 1.0 / extent), height


def area(ring):
    return sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(ring, ring[1:] + ring[:1])) / 2


def middle(ring):
    xs, ys = [p[0] for p in ring], [p[1] for p in ring]
    return (min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2


def inside(point, ring):
    x, y = point
    result = False
    for (ax, ay), (bx, by) in zip(ring, ring[1:] + ring[:1]):
        if (ay > y) != (by > y) and x < (bx - ax) * (y - ay) / (by - ay) + ax:
            result = not result
    return result


class Tile:
    """The buildings of one tile and a grid that finds those around a point."""

    def __init__(self):
        self.buildings = []
        self.grid = defaultdict(list)

    def add(self, rings, height):
        self.buildings.append((rings, height))
        xs, ys = [p[0] for p in rings[0]], [p[1] for p in rings[0]]
        for column in range(int(min(xs) // CELL), int(max(xs) // CELL) + 1):
            for row in range(int(min(ys) // CELL), int(max(ys) // CELL) + 1):
                self.grid[column, row].append(rings[0])

    def covers(self, ring):
        """Whether an earlier building already stands where `ring` would go."""
        points = [middle(ring)] + ring[:8]
        for x, y in points:
            for other in self.grid.get((int(x // CELL), int(y // CELL)), ()):
                if inside((x, y), other):
                    return True
        xs, ys = [p[0] for p in ring], [p[1] for p in ring]
        for column in range(int(min(xs) // CELL), int(max(xs) // CELL) + 1):
            for row in range(int(min(ys) // CELL), int(max(ys) // CELL) + 1):
                if any(inside(middle(other), ring) for other in self.grid.get((column, row), ())):
                    return True
        return False


def put(value):
    out = bytearray()
    while value > 127:
        out.append(value & 127 | 128)
        value >>= 7
    out.append(value)
    return bytes(out)


def message(field, data):
    return put(field << 3 | 2) + put(len(data)) + data


def encode(buildings):
    heights = sorted({round(h, 1) for _, h in buildings if h})
    index = {h: i for i, h in enumerate(heights)}
    layer = [put(15 << 3) + put(2), message(1, b"buildings"), message(3, b"height"), put(5 << 3) + put(EXTENT)]
    layer += [message(4, put(3 << 3 | 1) + struct.pack("<d", h)) for h in heights]
    for rings, height in buildings:
        numbers, x, y = [], 0, 0
        for i, ring in enumerate(rings):
            points = []
            for px, py in ring:
                point = round(px * EXTENT), round(py * EXTENT)
                if not points or point != points[-1]:
                    points.append(point)
            if len(points) > 1 and points[0] == points[-1]:
                points.pop()
            if len(points) < 3:
                if i == 0:
                    break
                continue
            if (area(points) > 0) != (i == 0):  # outer rings clockwise on screen, holes the other way
                points.reverse()
            for j, (px, py) in enumerate(points):
                if j == 0:
                    numbers.append(1 << 3 | 1)
                elif j == 1:
                    numbers.append((len(points) - 1) << 3 | 2)
                for delta in (px - x, py - y):
                    numbers.append(delta << 1 if delta >= 0 else (-delta << 1) - 1)
                x, y = px, py
            numbers.append(1 << 3 | 7)
        if not numbers:
            continue
        tags = message(2, put(0) + put(index[round(height, 1)])) if height else b""
        layer.append(message(2, tags + put(3 << 3) + put(3) + message(4, b"".join(map(put, numbers)))))
    return gzip.compress(message(3, b"".join(layer)), 9, mtime=0)  # the same input gives the same file


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("basemap", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("footprints", type=Path, nargs="+")
    parser.add_argument("--bbox", required=True)
    args = parser.parse_args()
    west, south, east, north = map(float, args.bbox.split(","))
    count = 2 ** ZOOM

    def world(lon, lat):
        sine = math.sin(math.radians(lat))
        return (lon + 180) / 360 * count, (0.5 - math.log((1 + sine) / (1 - sine)) / (4 * math.pi)) * count

    tile_m = 40075016.686 * math.cos(math.radians((south + north) / 2)) / count
    tiles = defaultdict(Tile)
    from_osm = added = 0
    basemap = sqlite3.connect(args.basemap)
    for x, row, data in basemap.execute(
            "SELECT tile_column, tile_row, tile_data FROM tiles WHERE zoom_level = ?", (ZOOM,)):
        for rings, height in osm_buildings(data):
            mx, my = middle(rings[0]) if rings else (-1, -1)
            if 0 <= mx < 1 and 0 <= my < 1:  # the neighbours repeat buildings on the edge
                tiles[x, count - 1 - row].add(rings, height)
                from_osm += 1

    for file in args.footprints:
        with gzip.open(file, "rt", encoding="utf-8") as lines:
            for line in lines:
                feature = json.loads(line)
                geometry = feature["geometry"]
                lon, lat = geometry["coordinates"][0][0]
                if geometry["type"] != "Polygon" or not (west <= lon <= east and south <= lat <= north):
                    continue
                rings = [[world(*point) for point in ring[:-1]] for ring in geometry["coordinates"]]
                if len(rings[0]) < 3 or abs(area(rings[0])) * tile_m ** 2 < SMALLEST_M2:
                    continue
                mx, my = middle(rings[0])
                x, y = int(mx), int(my)
                rings = [[(px - x, py - y) for px, py in ring] for ring in rings]
                if tiles[x, y].covers(rings[0]):
                    continue
                height = feature["properties"].get("height", -1)
                tiles[x, y].add(rings, height if height > 0 else None)
                added += 1

    args.output.unlink(missing_ok=True)
    result = sqlite3.connect(args.output)
    result.execute("CREATE TABLE metadata (name TEXT, value TEXT)")
    result.execute("CREATE TABLE tiles (zoom_level INTEGER, tile_column INTEGER, tile_row INTEGER, tile_data BLOB)")
    result.executemany("INSERT INTO metadata VALUES (?, ?)", {
        "name": "Buildings", "format": "pbf", "type": "overlay", "minzoom": str(ZOOM), "maxzoom": str(ZOOM),
        "bounds": args.bbox, "attribution": "© OpenStreetMap contributors, Microsoft Building Footprints (ODbL)",
        "json": json.dumps({"vector_layers": [{"id": "buildings", "fields": {"height": "Number"}}]}),
    }.items())
    result.executemany("INSERT INTO tiles VALUES (?, ?, ?, ?)", (
        (ZOOM, x, count - 1 - y, encode(tile.buildings)) for (x, y), tile in sorted(tiles.items()) if tile.buildings))
    result.execute("CREATE UNIQUE INDEX tile_index ON tiles (zoom_level, tile_column, tile_row)")
    result.commit()
    result.close()
    print(f"{args.output.name}: {from_osm} OpenStreetMap buildings + {added} footprints in {len(tiles)} tiles")


if __name__ == "__main__":
    main()
