# Offline map data

The map files are not in git. Build them once (roughly 100 to 150 MB of downloads per city and 125 MB more for
the buildings of Tehran, about ten minutes):

```bash
micromamba create -p ../tools/envs/terraglide-tools -c conda-forge python=3.12 gdal pmtiles
TG_ENV=../tools/envs/terraglide-tools bash tools/fetch-demo-data.sh            # Yerevan, as published
TG_ENV=../tools/envs/terraglide-tools bash tools/fetch-demo-data.sh tehran     # one more city for the tests
```

After that the simulator needs no internet connection. Each city folder (`demo-yerevan/`, `demo-tehran/`) holds:

| File | Contents | Yerevan | Tehran |
|---|---|---|---|
| `dem.tif` | elevation of the city area, 30 m | 3.4 MB | 7.8 MB |
| `dem_context.tif` | elevation of the wider region, 90 m | 5.6 MB | 3.9 MB |
| `imagery.tif` | Sentinel-2 true colour, 10 m | 8.5 MB | 11.2 MB |
| `imagery_context.tif` | the same for the wider region, 60 m | 1.7 MB | 1.5 MB |
| `basemap.mbtiles` | OpenStreetMap vector tiles, zoom 0 to 15 | 17.8 MB | 22.6 MB |
| `buildings.mbtiles` | OpenStreetMap buildings completed with Microsoft Building Footprints | not needed | 9.1 MB |

| | Yerevan | Tehran |
|---|---|---|
| Area you can fly in (west, south, east, north) | 44.28, 40.02, 44.76, 40.36 | 51.15, 35.55, 51.65, 35.95 |
| Wider region (mountains on the horizon) | 44.0, 39.5, 45.0, 40.7 (with Mount Ararat) | 51.0, 35.15, 52.0, 36.0 (Alborz) |
| Elevation source | SRTM from Terrain Tiles; heights above EGM96 | Copernicus GLO-30; heights above EGM2008 |
| Satellite scenes | Sentinel-2C, 23 August 2026 | Sentinel-2C, 23 September 2026 |

Notes:

- Copernicus GLO-30 is not published for Armenia on AWS, so Yerevan uses SRTM.
- Elevation files hold heights above sea level. The simulator converts them to GPS heights (WGS84 ellipsoid)
  with the geoid named in the catalog.
- The 3D city comes from the vector tiles. OpenStreetMap has nearly every building of Yerevan but only some of
  Tehran, hence the second file there. Few buildings carry a height; the simulator guesses the others from their
  size and the `city` section of the catalog (usual number of floors, roofs, wall colours).
- `resources/catalogs/*.json` describe these two maps. Only Yerevan is in the published
  program; Tehran is in the list when its files are here. Users add other cities in the program (`libs/maps`); those
  maps live in the user's profile (`%LOCALAPPDATA%\TerraGlide\Paraglider Simulator\maps` on Windows,
  `~/.local/share/TerraGlide/Paraglider Simulator/maps` on Linux) or in `TG_MAPS_DIR`.
- Sources and licenses: [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md).
