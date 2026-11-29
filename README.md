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

Phases 0 (design) and 2 (Tehran demo data, [data/README.md](data/README.md)) done.
Next: phase 1, the project skeleton (CMake, vcpkg, modules, demo, tests, CI).

## License

Copyright (c) 2026 Mohsen Mazaheri. All rights reserved. Proprietary; see [LICENSE](LICENSE).
Third-party software and data: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## Contributing workflow

Work on a branch (`phase-N/topic`), open a pull request, squash-merge into `main`. A local `pre-push` hook
(`tools/git-hooks/`, enabled with `git config core.hooksPath tools/git-hooks`) refuses direct and force pushes to
an existing `main`.
