# Paraglider Simulator

**English** · [Հայերեն](README.hy.md) · [فارسی](README.fa.md)

Fly a paraglider over real 3D maps of Yerevan and any other city you add. The maps are stored on your computer,
so you fly without an internet connection. The program speaks English, Armenian and Persian and runs on Windows and Linux.

![Paraglider over Yerevan near the Cascade, English interface](docs/images/yerevan-en.jpg)

![Paraglider over Gyumri, a city added in the program, English interface](docs/images/gyumri-en.jpg)

![Searching for Republic Square in Yerevan; a pin marks it in the 3D view, English interface](docs/images/search-en.jpg)

## What it does

- Fly between the buildings: real footprints from OpenStreetMap and Microsoft, streets with lanes and cars, parks,
  trees and shadows. Where the map does not know the height of a building, the simulator guesses it.
- Real terrain and satellite images: Mount Ararat stands on the horizon of Yerevan.
- An on-screen joystick and sliders steer the glider in every direction and make it faster or slower, higher or lower.
- The paraglider banks in turns, drifts with the wind, holds its height and climbs over roofs in its way.
- Search the map: type the name of a place, street or shop in English, Armenian or Persian, press Enter and you are
  flying towards it. A pin marks it on both maps. Sights and main streets come first.
- Add a city or region: type its name, see how large the free maps are, download them and fly there. Remove maps again
  when the disk gets full.
- Four cameras: behind the wing, the pilot's view, a free orbit and straight down.
- A city map with streets and districts follows the flight, draws its track and always shows latitude, longitude and
  altitude.
- Switch between English, Armenian and Persian at any time. Labels, numbers and place names change too, and Persian
  runs from right to left. Places that have no name in your language on OpenStreetMap appear in English or in the
  local script.

## Controls

| Joystick or keys | Effect |
|---|---|
| Joystick left, right or `←` `→` | turn |
| Joystick forward, back or `↑` `↓` | dive, climb |
| Hold **Up** or **Down**, `Page Up` `Page Down` or `W` `S` | climb, descend |
| **Height** slider | fly to a height of 20 to 3,000 m above the ground and stay there |
| **Speed** slider or `+` `-` | 22 to 90 km/h |
| **Wind**, **Wind from** sliders | wind speed and direction |
| **Time** slider | runs the flight up to 30 times faster |
| `Space`, `Home` | pause, back to the start |
| `F1` to `F4` | camera: behind, pilot, orbit, from above |
| Drag and wheel on the 3D view | look around, change the distance |
| Search field on the 2D map, `Ctrl+F` | find a place by name and fly there |
| Double-click on the 2D map, `Ctrl+G` | go to a place or a GPS position |
| **Add a map…**, `Ctrl+N` | add a city or region |

## Add a city

![The window that shows the size of a new map before the download, English interface](docs/images/add-map-en.jpg)

1. Press **Add a map…** and type the name of a city or region in any language. Small typing mistakes do not matter.
2. Choose the place and the size of the map: 16, 28 or 44 km wide.
3. The program shows the size of the download, the space the map needs and the free space on your disk. Nothing is
   downloaded before you agree. Isfahan at 44 km is about 120 MB to download and 35 MB on the disk.
4. After a minute or a few, the city is in the list of maps and you are flying over it. From then on it works offline.

**Maps > Manage maps…** shows the size of every downloaded map and removes those you tick.

The optional AI helper finds a place from a description too, such as "the city with the Eiffel Tower". It is a small free
model (Qwen3.5 2B) that runs on your own computer; you download it once (1.3 GB). It knows famous places well and small
or local ones badly, so check its suggestions.

Good to know:

- To find a place, the text you type goes to the search services [Photon](https://photon.komoot.io) and
  [Nominatim](https://nominatim.org) of OpenStreetMap. The program uses the internet for nothing else than adding maps.
- Some cities, Isfahan among them, have few houses on the free maps. The program then puts made-up houses along the real
  streets, so the city looks alive, but those houses are not the real ones.

## Download

Windows 10 or 11 (64-bit): get the zip file from the [latest release](https://github.com/mohsenmazaheri/TerraGlide/releases/latest), extract it and start
`ParagliderSimulator.exe`. Yerevan is inside; nothing is installed, and you need the internet only to add maps. You need a graphics
card with OpenGL 4. The program is not signed, so Windows may show a warning at the first start: choose
**More info > Run anyway**. On Linux, build it from source.

## Build and run

You need Git, a conda tool such as
[micromamba](https://mamba.readthedocs.io), a graphics card with OpenGL 4 and, on Windows, Visual Studio 2022 with C++.
Use Git Bash for the commands on Windows.

```bash
# 1. Libraries (Qt 6, OpenSceneGraph, GDAL) and osgEarth, once. osgEarth takes about 20 minutes to build.
micromamba create -p ../tools/envs/terraglide-dev -f environment.yml
TG_DEV_ENV=../tools/envs/terraglide-dev bash tools/build-osgearth.sh

# 2. The map of Yerevan, once (see data/README.md)
micromamba create -p ../tools/envs/terraglide-tools -c conda-forge python=3.12 gdal pmtiles
TG_ENV=../tools/envs/terraglide-tools bash tools/fetch-demo-data.sh

# 3. The simulator
bash tools/dev.sh build
bash tools/dev.sh run --map yerevan --lang en      # languages: en, hy, fa
```

On Windows, `bash tools/package.sh` puts everything into `dist/ParagliderSimulator/` (about 200 MB). Start
`ParagliderSimulator.exe` there with a double-click; the folder also runs on other computers. With `--zip` it also
makes the zip file for a release.

For Qt Creator, Visual Studio or VS Code run `bash tools/ide-setup.sh` once, open the folder and choose the preset
**Paraglider Simulator**. A plain Qt kit has no osgEarth and cannot build the 3D view. If Qt Creator already knows the
project, choose Build > Reload CMake Presets after running the script, tick only **TerraGlide: Paraglider Simulator**
on the page that opens and press **Configure Project**.

`bash tools/dev.sh test` runs the tests. `bash tools/dev.sh window-test` flies and searches in a real window (it needs the map of Tehran too:
`fetch-demo-data.sh tehran`).
`TG_ADD_MAP="Dilijan" TG_REMOVE=1 TG_MAPS_DIR=<empty folder> bash tools/dev.sh window-test addsAndRemovesAMap` downloads a small map and removes it again.
`TG_PICTURES=docs/images bash tools/dev.sh window-test takesPictures` takes the pictures of this page again.

## Use the widget in your own Qt program

`MapSimWidget` (3D view, instruments and 2D map), `JoystickWidget` and `FlightControlPanel` are ordinary Qt widgets:

```cpp
auto* simulator = new TerraGlide::MapSimWidget(parent);
simulator->setSidePanel(new TerraGlide::FlightControlPanel(simulator->controller()));
simulator->setCatalog(*TerraGlide::DataCatalog::load("yerevan.json", QDir("data")));
simulator->controller().start();
connect(simulator, &TerraGlide::MapSimWidget::stateChanged, this,
        [](const TerraGlide::SimulationState& state) { /* position, heading, speed */ });
```

How it is built and why: [docs/DESIGN.md](docs/DESIGN.md) (in Persian).

## License and sources

Copyright © 2026 Mohsen Mazaheri. All rights reserved; the code is public to read, not to reuse. The released program is free for
personal, non-commercial use ([LICENSE](LICENSE)).
Map data © OpenStreetMap contributors, Protomaps, Microsoft Building Footprints; contains modified Copernicus
Sentinel data 2026; elevation from Copernicus DEM and SRTM. All components: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
