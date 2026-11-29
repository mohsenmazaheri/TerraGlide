# Third-party notices

TerraGlide is proprietary (see [LICENSE](LICENSE)). It uses the third-party software and data below under their
own licenses. Releases ship the full license texts of every component they contain in a `licenses/` folder.
LGPL libraries are linked dynamically and can be replaced by the user.

Status: **planned** = chosen in [docs/DESIGN.md](docs/DESIGN.md), not yet in the code; **used** = used now.

## Software

| Component | License | Status | Notes |
|---|---|---|---|
| Qt 6 | LGPL-3.0 | planned | dynamic linking |
| OpenSceneGraph | OSGPL (LGPL-2.1 with exceptions) | planned | dynamic linking |
| osgEarth | LGPL (see upstream LICENSE) | planned | dynamic linking |
| MapLibre Native / MapLibre Native Qt | BSD-2-Clause | planned | |
| GDAL | MIT | used (data tools), planned (runtime) | `tools/osm/osmconf.ini` is derived from GDAL's `osmconf.ini` (MIT) |
| PROJ | MIT | planned | |
| GeographicLib | MIT | planned | |
| Vazirmatn font | SIL OFL 1.1 | planned | embedded UI and map-label font |
| pmtiles (Python) | BSD-3-Clause | used (data tools only) | not shipped |
| osmium-tool | GPL-3.0 | data tools only | run as a separate program, not shipped or linked |

## Data

| Data | License / terms | Attribution to show in the app |
|---|---|---|
| Copernicus DEM GLO-30 | Copernicus DEM licence (free, commercial use allowed) | © DLR e.V. 2010-2014 and © Airbus Defence and Space GmbH 2014-2018 provided under COPERNICUS by the European Union and ESA; all rights reserved |
| Sentinel-2 L2A imagery | Copernicus open data (free, commercial use allowed) | Contains modified Copernicus Sentinel data 2026 |
| OpenStreetMap | ODbL 1.0 | © OpenStreetMap contributors |
| Protomaps Basemap | data ODbL 1.0 (OpenStreetMap); styles BSD-3-Clause | © OpenStreetMap contributors, Protomaps |

Details of the demo data set: [data/README.md](data/README.md).
