# TerraGlide

Offline 3D + 2D map module with a flight-navigation simulator, built with Qt 6 / C++ for Linux and Windows,
using only free tools and data.

ماژول گرافیکی نقشه سه‌بعدی و دوبعدی آفلاین با شبیه‌ساز پیمایش پروازی، با Qt 6 / C++ برای لینوکس و ویندوز،
فقط با ابزار و داده رایگان.

- 3D: osgEarth (OpenSceneGraph) · 2D: MapLibre Native Qt
- Data: Copernicus GLO-30 DEM, Sentinel-2 / Landsat imagery, OpenStreetMap
- Mouse + keyboard flight navigation (Fly / Orbit / Top-down)
- English / فارسی UI with runtime language switching (map labels included)

**Design and decisions:** [docs/DESIGN.md](docs/DESIGN.md) (Persian)

## Status

Phases 0 (design), 1 (project skeleton) and 2 (Tehran demo data, [data/README.md](data/README.md)) done.
The 3D and 2D views are placeholders until phases 3 (osgEarth) and 5 (MapLibre).
Next: phase 3, the osgEarth 3D view.

## Layout

```
libs/geocore   WGS84 <-> ECEF <-> ENU, angles (plain C++)
libs/sim       SimulationState, fixed-step SimulationClock, position sources
libs/data      DataCatalog (resources/catalogs/*.json -> files under a data root)
libs/i18n      LanguageManager (en/fa at runtime, RTL), LocalFormat (digits, units)
libs/map3d     IMapRenderer (placeholder; osgEarth in phase 3)
libs/map2d     IMap2DView (placeholder; MapLibre in phase 5)
libs/ui        MapSimWidget: the widget host applications embed
apps/demo      TerraGlideDemo: menus, language switch, "go to" position bar
tests/         Qt Test suites, one per module
translations/  terraglide_fa.ts (English is the source language)
```

## Build

Requirements: CMake 3.25+, Ninja, a C++20 compiler and Qt 6.8 or newer (Core, Gui, Widgets, Test, Linguist).

```bash
# Any platform: point QT_ROOT_DIR at the Qt kit, e.g. ~/Qt/6.8.3/gcc_64 or C:/Qt/6.8.3/msvc2022_64
cmake --preset debug && cmake --build --preset debug && ctest --preset debug
```

This Windows machine: `CMakeUserPresets.json` (not in git) has a `mingw-debug` preset for Qt 6.12 MinGW 13.1
(`C:\Qt`); use Qt's CMake (`C:\Qt\Tools\CMake_64\bin`). Binaries land in `build/<preset>/`.

```bash
cmake --preset mingw-debug && cmake --build --preset mingw-debug && ctest --preset mingw-debug
```

Run the demo with the offline data: `TerraGlideDemo --data <repo>/data [--lang fa]`.
After changing UI strings: `cmake --build --preset <preset> --target update_translations`, then translate the new
entries in `translations/terraglide_fa.ts`.

CI (`.github/workflows/ci.yml`) builds and tests on Ubuntu 24.04 (GCC) and Windows (MSVC) with Qt 6.8.3 and
warnings as errors.

## License

Copyright (c) 2026 Mohsen Mazaheri. All rights reserved. Proprietary; see [LICENSE](LICENSE).
Third-party software and data: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## Contributing workflow

Work on a branch (`phase-N/topic`), open a pull request, squash-merge into `main`. A local `pre-push` hook
(`tools/git-hooks/`, enabled with `git config core.hooksPath tools/git-hooks`) refuses direct and force pushes to
an existing `main`.
