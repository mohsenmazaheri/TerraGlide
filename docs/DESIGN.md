# TerraGlide — سند طراحی و تصمیم‌ها

> ماژول گرافیکی نقشه سه‌بعدی و دوبعدی آفلاین با شبیه‌ساز پیمایش پروازی
> Qt 6 / C++ — لینوکس و ویندوز — فقط ابزار و داده رایگان

وضعیت: **پیش‌نویس ۱** (۱۴۰۵-۰۹-۰۸ / 2026-11-29)

---

## ۱. هدف و محدوده

- بارگذاری **آفلاین** نقشه سه‌بعدی (ترِین + تصویر + نقشه شهری) و نقشه **دوبعدی** شهری، کنار هم.
- با دادن موقعیت GPS (عرض، طول، ارتفاع) دید سه‌بعدی از آن نقطه.
- چرخاندن زاویه دید و **پیمایش پروازی** با سرعت کم تا زیاد در همه جهت‌ها، با **ماوس و کیبورد**.
- رابط کاربری **دوزبانه فارسی/انگلیسی**؛ تغییر زبان در زمان اجرا، شامل نام‌ها و پارامترهای نقشه.
- تحویل به‌صورت **ماژول (کتابخانه + ویجت Qt)** و یک برنامه نمایشی.
- نقشه‌های **سنگین** با تایل‌بندی و LOD؛ فقط بخش در دید بارگذاری می‌شود.

**خارج از محدوده:** سخت‌افزار GPS، پورت سریال/فیزیکی، جوی‌استیک، دینامیک واقعی هواپیما (فعلاً).

---

## ۲. تصمیم‌های فنی

| بخش | انتخاب | توضیح |
|---|---|---|
| زبان و فریم‌ورک | **C++20 + Qt 6 (حداقل 6.8 LTS، Widgets)** | LGPL، لینک دینامیک |
| نقشه سه‌بعدی | **osgEarth 3.x** روی OpenSceneGraph 3.6 (OpenGL) | بالغ، ترِین/تصویر/لایه برداری؛ پشت `IMapRenderer` تا در آینده **Rocky** (Vulkan) قابل جایگزینی باشد |
| نقشه دوبعدی | **MapLibre Native Qt** (`QMapLibre`) | نقشه شهری برداری، سبک JSON محلی، کاملاً آفلاین |
| ارتفاع (DEM) | **Copernicus GLO-30** → COG با overview | دقت ۳۰ متر، مجوز رایگان (تجاری هم) با ذکر منبع؛ DEM دقیق‌تر کارفرما روی آن قرار می‌گیرد |
| تصویر | **Sentinel-2 L2A / Landsat** → GeoPackage یا MBTiles (JPEG/WebP) | رایگان حتی تجاری؛ داده کارفرما با همین مسیر |
| داده شهری | **OpenStreetMap** (`.osm.pbf` از Geofabrik) | `name`، `name:fa`، `name:en` |
| تایل برداری دوبعدی | **برش Protomaps Basemap** (ساخت روزانه OSM) → MBTiles (MVT) با `tools/basemap/pmtiles_extract.py` | فقط کاشی‌های محدوده خوانده می‌شود؛ شامل `name:fa`/`name:en`؛ سبک‌های MapLibre آن BSD. Planetiler برای ساخت از `.osm.pbf` خود کارفرما |
| عوارض/برچسب سه‌بعدی | **ogr2ogr** → GeoPackage (جاده‌ها، مکان‌ها) | خوانش مطمئن با OGR در osgEarth |
| آماده‌سازی | **GDAL 3.x، PROJ، QGIS**؛ محیط conda-forge با micromamba (`gdal`, `osmium-tool`, `pmtiles`) | اسکریپت‌های `tools/`؛ همان دستورها روی لینوکس |
| ژئودزی | **GeographicLib** | WGS84 ↔ ECEF ↔ ENU، ژئوئید EGM2008 |
| ساخت | **CMake (Presets) + Ninja**؛ vcpkg (manifest) از فاز ۳ برای osgEarth و MapLibre | MSVC 2022 / GCC 13+ / Clang؛ C++20؛ CI: Ubuntu GCC + Windows MSVC با Qt 6.8.3؛ محلی: Qt 6.12 MinGW 13.1 |
| ترجمه | **Qt Linguist** (`.ts` → `.qm`) | تعویض زبان در زمان اجرا |
| تست | **Qt Test** یا GoogleTest | برای geocore، sim، i18n، data |

**حذف‌شده:** gpsd، Qt Positioning، QSerialPort، SDL، JSBSim (در صورت نیاز بعداً به‌صورت اختیاری).

**ردشده:** Qt Location / Marble (فقط دوبعدی)، ترِین MapLibre Native (آزمایشی)، CesiumJS در QtWebEngine
(غیر native)، FlightGear (GPL و سنگین)، ذخیره آفلاین Google/Bing/Esri (مجاز نیست)، EOX Sentinel-2 cloudless
(فقط غیرتجاری).

---

## ۳. داده و تایل‌بندی

### ۳.۱ فرمت‌ها

| نوع | فرمت | آماده‌سازی |
|---|---|---|
| تصویر | GeoPackage / MBTiles (JPEG/WebP) یا COG | `gdalwarp` → `gdal_translate` → `gdaladdo` |
| ارتفاع | COG (Float32) با overview | `gdalwarp` → `gdaladdo` |
| شهری دوبعدی | MBTiles برداری (MVT، schema Protomaps) | برش Protomaps یا Planetiler |
| شهری سه‌بعدی | GeoPackage | `ogr2ogr` از `.osm.pbf` |

**قاعده:** هیچ فایل خام بزرگی بدون هرم/overview مستقیم استفاده نمی‌شود؛ همیشه از `tools/` عبور می‌کند.
ECW/MrSID تجاری‌اند و SDK جدا می‌خواهند؛ در صورت وجود ابتدا به COG تبدیل شوند.

### ۳.۲ نکته ارتفاع

- GLO-30 یعنی هر پیکسل ≈ ۳۰×۳۰ متر با یک مقدار ارتفاع؛ مدل **سطح (DSM)** است.
- ارتفاع آن نسبت به **ژئوئید EGM2008** است، ولی ارتفاع GPS نسبت به **بیضوی WGS84**؛ تبدیل در `geocore`
  الزامی است.

### ۳.۳ تایل‌بندی، کش و پیش‌بارگذاری

- هرم quadtree (سطح ۰ تا ~۱۸)؛ نزدیک دوربین جزئیات بیشتر، دورتر کمتر.
- بارگذاری در threadهای پس‌زمینه؛ کش حافظه LRU با سقف قابل تنظیم.
- مصرف RAM/GPU به اندازه **صفحه** وابسته است، نه حجم داده روی دیسک.
- **پرواز سریع:**
  1. prefetch در جهت بردار سرعت (`PrefetchPolicy`)؛
  2. LOD وابسته به سرعت؛
  3. سطوح پایه (۰ تا ~۸) همیشه در حافظه؛
  4. NVMe توصیه می‌شود.
- `DataCatalog` (`catalog.json`): فهرست فایل‌ها با نوع، محدوده و اولویت؛ چند فایل/منطقه پشتیبانی می‌شود.

### ۳.۴ ذکر منبع (در صفحه About)

- Copernicus DEM: متن دقیق از فایل مجوز COPDEM.
- OpenStreetMap: «© OpenStreetMap contributors» (ODbL).
- Sentinel-2: «Contains modified Copernicus Sentinel data [سال]».
- Landsat: USGS.

---

## ۴. ورودی موقعیت (بدون سخت‌افزار)

`IPositionSource`:
- `ManualSource`: وارد کردن عرض/طول/ارتفاع در GUI (درجه اعشاری یا DMS) و «برو به موقعیت».
- `ApiSource`: فراخوانی `setPosition()` از برنامه کارفرما.
- `TrackReplaySource` (اختیاری): پخش فایل GPX / CSV / NMEA ضبط‌شده.

---

## ۵. ناوبری و کنترل‌ها

حالت‌های دوربین (کلید `F` یا نوار ابزار): **Fly**، **Orbit**، **Top-down**.

### حالت Fly

| ورودی | عمل |
|---|---|
| `↑` / `↓` | جلو / عقب (افزایش/کاهش پیشرانه) |
| `←` / `→` | گردش چپ / راست (yaw) |
| `PageUp` / `PageDown` | اوج‌گیری / کاهش ارتفاع |
| کشیدن با دکمه چپ ماوس | چرخاندن دید (look-around) بدون تغییر مسیر |
| کشیدن با دکمه راست ماوس | تغییر سر (pitch / yaw) |
| چرخ ماوس، `+` / `-` | پله سرعت لگاریتمی: 5، 20، 100، 500، 2000 m/s |
| نگه‌داشتن `Shift` / `Ctrl` | سرعت ×10 / ×0.1 |
| `Space` | توقف / ادامه |
| `Home` | بازگشت به موقعیت GPS |
| دابل‌کلیک روی 3D، کلیک روی 2D | پرواز نرم به آن نقطه |

### حالت Orbit

- کشیدن چپ: چرخش دور نقطه.
- کشیدن راست: شیب دید.
- چرخ ماوس: زوم؛ سرعت متناسب با ارتفاع.

### نکات پیاده‌سازی

- مجموعه «کلیدهای فشرده» + اعمال در هر گام شبیه‌سازی ثابت (۶۰–۱۲۰ Hz)؛ autorepeat نادیده.
- شتاب و ترمز نرم (اینرسی)؛ quaternion برای جهت؛ حداقل ارتفاع از زمین (پرس‌وجوی ارتفاع).
- کلیدها قابل تنظیم در فایل تنظیمات.

---

## ۶. نمای دوبعدی همزمان

- آیکون هواپیما با جهت حرکت، مخروط دید دوربین، رد مسیر.
- کلیک روی نقشه دوبعدی، **فرمان** به شبیه‌ساز می‌فرستد (نه تغییر مستقیم دوربین).
- حالت North-up / Heading-up؛ زوم خودکار با سرعت.
- چیدمان: `QSplitter` (کنار هم یا بالا/پایین)، `QDockWidget` (قابل جداکردن، مانیتور دوم)، یا مینی‌مپ گوشه تصویر.
- نرخ به‌روزرسانی 2D: ۱۰–۳۰ Hz؛ 3D: نرخ کامل.
- `Qt::AA_ShareOpenGLContexts` برای اشتراک منابع GPU.

---

## ۷. دوزبانه (fa / en)

`LanguageManager` با سیگنال `languageChanged(QLocale)`:

| بخش | روش |
|---|---|
| متن GUI | `tr()` + `QTranslator`؛ `QEvent::LanguageChange` → `retranslateUi()` |
| جهت | `setLayoutDirection(Qt::RightToLeft)` برای فارسی |
| اعداد و واحدها | `QLocale` (ارقام فارسی/لاتین، جداکننده اعشار، m / متر، km/h / کیلومتر بر ساعت)، مقیاس و قطب‌نما |
| برچسب‌های 2D | تغییر `text-field` لایه‌های symbol در زمان اجرا: `["coalesce", ["get","name:fa"], ["get","name"]]` ↔ `name:en` |
| برچسب‌های 3D | از ستون‌های `name:fa` / `name:en` در GeoPackage؛ **رسم با `QPainter`** و نمایش به‌صورت بیلبورد (`osgText` حروف فارسی را درست نمی‌چسباند) |
| فونت | Vazirmatn (فارسی) و Inter/Noto (انگلیسی) داخل resource برنامه؛ glyphهای MapLibre هم آفلاین از همین فونت‌ها |
| ذخیره | `QSettings` |

---

## ۸. معماری

```
TerraGlide/
  CMakeLists.txt, vcpkg.json, CMakePresets.json
  libs/
    geocore/   ژئودزی (WGS84/ECEF/ENU، EGM2008)، واحدها، قالب مختصات
    sim/       SimulationState، FlightController، KinematicFlightModel، InputMapper، IPositionSource
    data/      DataCatalog، SourceFactory، PrefetchPolicy
    map3d/     IMapRenderer ← OsgEarthRenderer، LabelRenderer (QPainter)
    map2d/     IMap2DView ← MapLibreView، AircraftOverlay
    i18n/      LanguageManager، قالب‌بندی محلی
    ui/        MapSimWidget (3D + 2D + HUD + پنل کنترل)
  apps/demo/   برنامه نمایشی
  tools/       prepare-imagery، prepare-dem، build-vector-tiles
  translations/ terraglide_fa.ts، terraglide_en.ts
  resources/   فونت‌ها، آیکون‌ها، سبک نقشه، glyph، sprite
  tests/
  docs/
```

**جهت وابستگی:** `ui` → `map3d`، `map2d`، `i18n` → `sim`، `data` → `geocore`.
`map3d` و `map2d` همدیگر را نمی‌شناسند؛ هر دو مشترک `SimulationState` هستند.

**جریان داده:**
```
Input (ماوس/کیبورد) ─┐
PositionSource ──────┼─► FlightController ─► SimulationState ─┬─► OsgEarthRenderer (60 Hz)
2D click (فرمان) ────┘     (گام ثابت)                           ├─► MapLibreView (10–30 Hz)
                                                               └─► HUD / سیگنال API
```

**threadها:** رندر 3D، thread رابط کاربری، thread بارگذاری تایل (داخل osgEarth/MapLibre).

### API عمومی (پیش‌نویس)

```cpp
auto* view = new TerraGlide::MapSimWidget(parent);
view->loadCatalog("data/catalog.json");
view->setPosition({35.6892, 51.3890, 1500.0});      // lat, lon, alt (m, WGS84)
view->setCameraMode(TerraGlide::CameraMode::Fly);
view->setLanguage(QLocale::Persian);
QObject::connect(view, &TerraGlide::MapSimWidget::stateChanged,
                 [](const TerraGlide::SimState& s) { /* موقعیت، سرعت، جهت */ });
```

**قراردادها:** namespace `TerraGlide::`، پیشوند هدف CMake `tg_`، کد بدون مسیر ثابت (`std::filesystem`،
`QStandardPaths`)، کد مخصوص سیستم فقط پشت interface.

---

## ۹. الزامات

### سخت‌افزار

| | حداقل | پیشنهادی |
|---|---|---|
| GPU | Intel Iris Xe / AMD APU، OpenGL 4.x | NVIDIA GTX 1650 / RTX 3050+، ۴–۸ GB VRAM |
| CPU | ۴ هسته | ۶–۸ هسته |
| RAM | ۸ GB | ۱۶ GB |
| دیسک | SSD | NVMe |

### حجم داده (تخمینی)

| داده | حجم |
|---|---|
| ۱۰۰×۱۰۰ km، تصویر ۱۰ m | ~۱۰۰ MB |
| ۱۰۰×۱۰۰ km، تصویر ۰٫۵ m | ۲۰–۴۰ GB |
| DEM ۳۰ m همان منطقه | ~۵۰ MB |
| کل ایران، تصویر ۱۰ m | ۵–۱۵ GB |

### نرم‌افزار

- Ubuntu 24.04 LTS+ / Windows 10–11.
- Qt 6.8 LTS، CMake 3.28+، vcpkg، GCC 13+ / MSVC 2022.
- OpenSceneGraph 3.6.5، osgEarth 3.x، MapLibre Native Qt، GDAL 3.x، PROJ، GeographicLib.
- درایور NVIDIA یا Mesa؛ روی ویندوز `Qt::AA_UseDesktopOpenGL`.

### بسته‌بندی

- ویندوز: `windeployqt` + Inno Setup یا Qt Installer Framework.
- لینوکس: AppImage (`linuxdeploy`) یا `.deb`.
- `GDAL_DATA`، `PROJ_DATA` و پلاگین‌های osgEarth کنار برنامه، با تنظیم مسیر در زمان اجرا.

---

## ۱۰. ریسک‌ها

| ریسک | اقدام |
|---|---|
| شکل‌دهی فارسی (RTL، حروف چسبان) در MapLibre Native Qt | تست در هفته اول با نمونه کوچک |
| دسترسی به مخازن داده (AWS / Copernicus) از داخل ایران | دانلود آزمایشی زودهنگام؛ مسیر جایگزین OpenTopography |
| کیفیت درایور OpenGL اینتل روی ویندوز | تست روی سخت‌افزار مقصد |
| تأخیر تایل در سرعت بالا | prefetch + LOD وابسته به سرعت + سطوح پایه در حافظه |
| ساخت osgEarth و MapLibre Qt با vcpkg روی هر دو سیستم | ابتدا CI با matrix لینوکس/ویندوز |

---

## ۱۱. مراحل پیشنهادی

| فاز | کار | وضعیت |
|---|---|---|
| 0 | سند طراحی | ✅ |
| 1 | اسکلت پروژه: CMake، ماژول‌ها، demo، تست، CI — vcpkg همراه osgEarth/MapLibre در فاز ۳ اضافه می‌شود | ✅ |
| 2 | PoC داده: آماده‌سازی تایل یک شهر نمونه (DEM + تصویر + OSM) — تهران در `data/demo-tehran` (`data/README.md`) | ✅ |
| 3 | نمای سه‌بعدی osgEarth در Qt + حالت Orbit | ⏳ |
| 4 | شبیه‌ساز: SimulationState، FlightController، کنترل‌های Fly | ⏳ |
| 5 | نمای دوبعدی MapLibre + همگام‌سازی با شبیه‌ساز | ⏳ |
| 6 | دوزبانه: GUI، برچسب‌های 2D و 3D، قالب‌بندی اعداد | ⏳ |
| 7 | prefetch و بهینه‌سازی برای داده سنگین | ⏳ |
| 8 | API عمومی، مستندات، بسته‌بندی لینوکس/ویندوز | ⏳ |

---

## ۱۲. سؤال‌های باز

1. داده کارفرما چه فرمت، حجم و محدوده‌ای دارد؟
2. شهر نمونه برای PoC؟
3. نام‌ها فقط فارسی، یا دوزبانه روی نقشه هم؟
4. سخت‌افزار مقصد نهایی کارفرما؟
5. نیاز به ساختمان سه‌بعدی یا مدل سه‌بعدی هواپیما؟

---

## منابع

- osgEarth: https://osgearth.readthedocs.io/en/latest/releasenotes.html
- Rocky: https://github.com/pelicanmapping/rocky
- cesium-native: https://github.com/CesiumGS/cesium-native
- MapLibre Native Qt: https://github.com/maplibre/maplibre-native-qt
- Copernicus DEM: https://dataspace.copernicus.eu/explore-data/data-collections/copernicus-contributing-missions/collections-description/COP-DEM
- Copernicus DEM روی AWS: https://registry.opendata.aws/copernicus-dem/
- مجوز COPDEM-30: https://documentation.dataspace.copernicus.eu/APIs/SentinelHub/Data/DEM/resources/license/License-COPDEM-30.pdf
- EOX cloudless (غیرتجاری): https://cloudless.eox.at/products/exploitation
- مجوز Qt: https://doc.qt.io/QT-6/gpl.html
