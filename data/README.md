# داده‌های آفلاین — دمو تهران

این پوشه در git نیست (`.gitignore`). برای ساخت دوباره:
`TG_ENV=<conda env> bash tools/fetch-demo-tehran.sh`

**محدوده دمو:** طول 51.15 تا 51.65، عرض 35.55 تا 35.95 (EPSG:4326)، حدود 45×44 km: شهر تهران و دامنه البرز.

## `demo-tehran/` — داده آماده برای برنامه

| فایل | حجم | محتوا | استفاده |
|---|---|---|---|
| `dem_glo30.tif` | 7.8 MB | ارتفاع Copernicus GLO-30، 1800×1440، Float32، COG (DEFLATE + overview)، EPSG:4326، بازه ~998 تا ~3955 m | ترِین سه‌بعدی |
| `imagery_s2_20260923.tif` | 11.7 MB | Sentinel-2 L2A رنگ طبیعی (TCI)، 2026-09-23، ابر ~0٪، 10 m، 4539×4455، COG (JPEG q88 + overview)، UTM 39N | تصویر روی ترِین |
| `osm_tehran.gpkg` | 17.6 MB | لایه `places` (638 نقطه: محله، منطقه، میدان، قله) و `roads` (71,604 خط)، ستون‌های `name`، `name_fa`، `name_en`، `kind` | برچسب و جاده در سه‌بعدی |
| `basemap_protomaps.mbtiles` | 22.6 MB | Protomaps Basemap v4.15.2 (کاشی برداری MVT، z0–z15، 2967 کاشی)؛ لایه‌ها: boundaries, buildings, earth, landcover, landuse, places, pois, roads, water؛ شامل `name:fa` و `name:en` | نقشه شهری دوبعدی MapLibre |

### نکته‌ها

- **ارتفاع:** مدل سطح (DSM) است و ارتفاع آن نسبت به ژئوئید **EGM2008** است، نه بیضوی WGS84. تبدیل در `geocore`.
- **تصویر** در UTM 39N (EPSG:32639) مانده تا بدون نمونه‌برداری مجدد باشد؛ osgEarth خودش تبدیل می‌کند.
- **نام‌ها در OSM ایران:**
  - ستون `name` تقریباً همیشه فارسی است و `name:fa` به‌ندرت پر شده.
  - قاعده نمایش فارسی: `name_fa`، وگرنه `name`.
  - قاعده نمایش انگلیسی: `name_en`، وگرنه `name`.
  - پوشش انگلیسی: places حدود 61٪، roads حدود 22٪.
- **محدوده OSM:** فایل BBBike فقط خود شهر را دارد (51.27–51.55 / 35.60–35.81)؛ برچسب‌های سه‌بعدی بیرون از آن نیستند.
  نقشه دوبعدی Protomaps کل محدوده دمو را دارد.

## `raw/` — فایل‌های دانلودی اصلی

| فایل | منبع | تاریخ | وارسی |
|---|---|---|---|
| `copernicus-dem/Copernicus_DSM_COG_10_N35_00_E051_00_DEM.tif` (38.8 MB) | `https://copernicus-dem-30m.s3.amazonaws.com/` | انتشار 2024_1 | — |
| `osm-bbbike/Tehran.osm.pbf` (13.9 MB) | `https://download.bbbike.org/osm/bbbike/Tehran/` | 2026-11-21 | MD5 با `CHECKSUM.txt` یکسان است |

- تصویر Sentinel-2 و نقشه Protomaps دانلود کامل نشدند؛ فقط بخش محدوده دمو مستقیم از منبع خوانده شد.
- **منبع تصویر:** `sentinel-cogs` روی AWS / Earth Search، صحنه `S2C_39SWV_20260923_0_L2A`.
- **منبع نقشه دوبعدی:** `https://build.protomaps.com/20261128.pmtiles`.

## ذکر منبع (Attribution) — باید در صفحه About برنامه بیاید

- **ارتفاع:** © DLR e.V. 2010-2014 and © Airbus Defence and Space GmbH 2014-2018 provided under COPERNICUS by the
  European Union and ESA; all rights reserved. (Copernicus DEM GLO-30؛ متن نهایی را با فایل مجوز COPDEM تطبیق دهید)
- **تصویر:** Contains modified Copernicus Sentinel data 2026.
- **نقشه و نام‌ها:** © OpenStreetMap contributors (ODbL 1.0)؛ Protomaps Basemap (داده ODbL؛ سبک‌ها BSD-3).
