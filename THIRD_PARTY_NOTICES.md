# Third-party notices

Paraglider Simulator is proprietary (see [LICENSE](LICENSE)). It uses the software, fonts and data below under
their own licenses. LGPL libraries are linked dynamically and can be replaced.

The Windows package holds all license texts in `licenses/`, one folder per library, and `licenses/PACKAGES.txt` with
the exact versions. The libraries are unmodified conda-forge builds; each conda-forge recipe names the source code.
The package has no SpatiaLite: an empty `spatialite.dll` takes its place because the original contains GPL code.

## Software

| Component | License | Use |
|---|---|---|
| Qt 6 | LGPL-3.0 | windows, 2D drawing, SQLite access, downloads; dynamic linking |
| OpenSceneGraph 3.6.5 | OSGPL (LGPL-2.1 with exceptions) | 3D scene graph; dynamic linking |
| osgEarth 3.8.1 | MIT | terrain and satellite images; built from unmodified source |
| GDAL, PROJ | MIT | reading maps and elevation |
| zlib | zlib license | unpacking vector tiles |
| CURL, SQLite, GEOS, spdlog | curl license, public domain, LGPL-2.1, MIT | needed by osgEarth |
| more libraries that GDAL and Qt need | MIT, BSD, Apache-2.0, LGPL and similar; listed in `PACKAGES.txt` | Windows package |
| Microsoft Visual C++ runtime | Microsoft redistributable | Windows package |
| pmtiles (Python) | BSD-3-Clause | data tools only, not shipped |

### Downloaded only when the user asks for the AI helper (not shipped)

| Component | License | Use |
|---|---|---|
| [Qwen3.5 2B](https://huggingface.co/Qwen/Qwen3.5-2B), as [GGUF by Unsloth](https://huggingface.co/unsloth/Qwen3.5-2B-GGUF) | Apache-2.0 | language model that understands descriptions of places |
| [llama.cpp](https://github.com/ggml-org/llama.cpp) b13728 | MIT | runs the model on the user's computer |

## Services (used only when the user adds a map)

| Service | Use |
|---|---|
| [Photon](https://photon.komoot.io) by komoot, [Nominatim](https://nominatim.org) by the OpenStreetMap Foundation | finding places by name; the search text is sent to them |
| [Protomaps](https://protomaps.com) builds, [Earth Search](https://earth-search.aws.element84.com/v1) by Element 84, AWS Open Data, Microsoft | map data, satellite images, elevation, buildings |

## Fonts (in `resources/fonts/`, embedded in the program)

| Font | License |
|---|---|
| Vazirmatn 33.003 | SIL Open Font License 1.1 ([text](resources/fonts/OFL-Vazirmatn.txt)) |
| Noto Sans Armenian | SIL Open Font License 1.1 ([text](resources/fonts/OFL-NotoSansArmenian.txt)) |

## Map data (not in this repository, but in the Windows package; built by `tools/fetch-demo-data.sh`)

Maps that the user adds come from the same sources; the program keeps their notices with each map.

The program shows these notices under Help > About. The map files made from OpenStreetMap, Protomaps and Microsoft data
are available under the [Open Database License 1.0](https://opendatacommons.org/licenses/odbl/1-0/).

| Data | Terms | Attribution |
|---|---|---|
| OpenStreetMap (2D map, place names, streets and buildings) | ODbL 1.0 | © OpenStreetMap contributors |
| Protomaps Basemap tiles | data ODbL 1.0 | Protomaps |
| Microsoft Building Footprints (more buildings of added maps) | ODbL 1.0 | Microsoft Building Footprints |
| Sentinel-2 satellite images | free Copernicus data | Contains modified Copernicus Sentinel data 2026 |
| Copernicus DEM GLO-30 (elevation of most added maps) | free Copernicus DEM licence | © DLR e.V. 2010-2014 and © Airbus Defence and Space GmbH 2014-2018 provided under COPERNICUS by the European Union and ESA; all rights reserved |
| Terrain Tiles / SRTM (elevation of Yerevan and of maps without Copernicus data) | open data on AWS | Terrain Tiles (Mapzen, hosted on AWS): SRTM data courtesy of the U.S. Geological Survey |

The screenshots in `docs/images/` show the data listed above.
