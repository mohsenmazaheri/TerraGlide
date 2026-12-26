<div dir="rtl">

# شبیه‌ساز پاراگلایدر

[English](README.md) · [Հայերեն](README.hy.md) · **فارسی**

با پاراگلایدر روی نقشه سه‌بعدی واقعی ایروان و تهران پرواز کنید. نقشه‌ها روی رایانه خودتان ذخیره می‌شوند و شبیه‌ساز
بدون اینترنت کار می‌کند. برنامه به فارسی، ارمنی و انگلیسی است و روی ویندوز و لینوکس اجرا می‌شود.

![پرواز در کنار برج میلاد تهران، رابط فارسی](docs/images/tehran-fa.jpg)

![پرواز در نزدیکی کاسکاد ایروان، رابط فارسی](docs/images/yerevan-fa.jpg)

![جستجوی میدان جمهوری ایروان و سنجاق آن در نمای سه‌بعدی، رابط فارسی](docs/images/search-fa.jpg)

## امکانات

- بین ساختمان‌ها پرواز کنید: ساختمان‌ها از داده واقعی OpenStreetMap و Microsoft ساخته می‌شوند، با خیابان‌های
  خط‌کشی‌شده و خودرو، پارک، درخت و سایه. اگر ارتفاع ساختمانی در نقشه نباشد، برنامه آن را حدس می‌زند.
- ناهمواری واقعی زمین و تصویر ماهواره‌ای: آرارات در افق ایروان و البرز پشت تهران دیده می‌شود.
- با جویستیک روی صفحه و اسلایدرها پاراگلایدر را به هر جهتی ببرید و سرعت و ارتفاعش را کم و زیاد کنید.
- پاراگلایدر در گردش کج می‌شود، باد آن را با خود می‌برد، ارتفاعش را نگه می‌دارد و از روی بام‌های سر راهش رد می‌شود.
- چهار دوربین: پشت بال، دید خلبان، چرخش آزاد و از بالا.
- جستجوی مکان: نام یک مکان، خیابان یا فروشگاه را به فارسی، ارمنی یا انگلیسی تایپ کنید و Enter بزنید تا به سوی آن پرواز
  کنید. یک سنجاق آن را روی هر دو نقشه نشان می‌دهد. دیدنی‌ها و خیابان‌های اصلی اول می‌آیند.
- نقشه دوبعدی با نام خیابان‌ها و محله‌ها پرواز را دنبال می‌کند، مسیر طی‌شده را می‌کشد و طول، عرض و ارتفاع را
  همیشه نشان می‌دهد.
- زبان را هر لحظه می‌توانید عوض کنید؛ نوشته‌ها، رقم‌ها و نام مکان‌ها هم عوض می‌شوند. اگر نام فارسی جایی در
  OpenStreetMap نباشد، نام انگلیسی یا محلی آن نشان داده می‌شود.

## کنترل‌ها

| جویستیک یا کلید | کار |
|---|---|
| جویستیک به چپ و راست، یا <code>←</code> <code>→</code> | گردش |
| جویستیک به جلو و عقب، یا <code>↑</code> <code>↓</code> | کاهش و افزایش ارتفاع |
| نگه داشتن دکمه **بالا** یا **پایین**، یا <code>Page Up</code> <code>Page Down</code>، یا <code>W</code> <code>S</code> | اوج گرفتن، کم کردن ارتفاع |
| اسلایدر **ارتفاع** | رفتن به ارتفاع ۲۰ تا ۳۰۰۰ متر از زمین و ماندن در آن |
| اسلایدر **سرعت**، یا <code>+</code> <code>-</code> | ۲۲ تا ۹۰ کیلومتر در ساعت |
| اسلایدرهای **سرعت باد** و **جهت باد** | شدت و جهت باد |
| اسلایدر **شتاب زمان** | پرواز تا ۳۰ برابر سریع‌تر |
| <code>Space</code> و <code>Home</code> | توقف، بازگشت به نقطه شروع |
| <code>F1</code> تا <code>F4</code> | دوربین: پشت سر، دید خلبان، چرخش آزاد، از بالا |
| کشیدن ماوس و چرخ آن روی نمای سه‌بعدی | نگاه به اطراف، تغییر فاصله |
| کادر جستجوی نقشه دوبعدی، یا <code>Ctrl+F</code> | پیدا کردن مکان با نام و پرواز به آنجا |
| دابل‌کلیک روی نقشه دوبعدی، یا <code>Ctrl+G</code> | رفتن به یک نقطه یا موقعیت GPS |

## دانلود

ویندوز ۱۰ یا ۱۱ (۶۴ بیتی): فایل zip را از [آخرین نسخه](https://github.com/mohsenmazaheri/TerraGlide/releases/latest) بگیرید، باز کنید و
<code>ParagliderSimulator.exe</code> را اجرا کنید. هر دو نقشه داخل آن است؛ چیزی نصب نمی‌شود و اینترنت لازم نیست. کارت گرافیک
باید OpenGL 4 داشته باشد. برنامه امضای دیجیتال ندارد و شاید ویندوز بار اول هشدار بدهد: **More info** و سپس
**Run anyway** را بزنید. در لینوکس برنامه را از سورس بسازید.

## ساخت و اجرا

به این‌ها نیاز دارید: Git، یک ابزار conda مثل
[micromamba](https://mamba.readthedocs.io)، کارت گرافیک با OpenGL 4 و در ویندوز Visual Studio 2022 با ++C.
در ویندوز دستورها را در Git Bash اجرا کنید.

</div>

```bash
# 1. libraries and osgEarth, once (osgEarth takes about 20 minutes)
micromamba create -p ../tools/envs/terraglide-dev -f environment.yml
TG_DEV_ENV=../tools/envs/terraglide-dev bash tools/build-osgearth.sh

# 2. the maps, once
micromamba create -p ../tools/envs/terraglide-tools -c conda-forge python=3.12 gdal pmtiles
TG_ENV=../tools/envs/terraglide-tools bash tools/fetch-demo-data.sh

# 3. the simulator
bash tools/dev.sh build
bash tools/dev.sh run --map tehran --lang fa
```

<div dir="rtl">

در ویندوز دستور <code>bash tools/package.sh</code> همه چیز را در پوشه <code>dist/ParagliderSimulator</code> جمع می‌کند (حدود
۲۶۰ مگابایت). آنجا روی <code>ParagliderSimulator.exe</code> دابل‌کلیک کنید؛ این پوشه روی رایانه‌های دیگر هم اجرا می‌شود.

برای Qt Creator، Visual Studio یا VS Code یک بار <code>bash tools/ide-setup.sh</code> را اجرا کنید، پوشه پروژه را باز کنید و
پیکربندی **Paraglider Simulator** را انتخاب کنید. کیت معمولی Qt موتور osgEarth را ندارد و نمای سه‌بعدی را نمی‌سازد.
اگر پروژه را قبلاً در Qt Creator باز کرده‌اید، بعد از این دستور گزینه Build > Reload CMake Presets را بزنید،
در صفحه‌ای که باز می‌شود فقط **TerraGlide: Paraglider Simulator** را تیک بزنید و دکمه **Configure Project** را بزنید.

## مالکیت و منابع

© ۲۰۲۶ Mohsen Mazaheri. همه حقوق محفوظ است؛ کد برای خواندن منتشر شده، نه برای استفاده دوباره. نسخه آماده برای کار شخصی و غیرتجاری رایگان است ([LICENSE](LICENSE)).
داده نقشه: © OpenStreetMap contributors، Protomaps و Microsoft Building Footprints، تصاویر Copernicus Sentinel 2026، ارتفاع از Copernicus DEM و SRTM.
فهرست کامل: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). توضیح طراحی: [docs/DESIGN.md](docs/DESIGN.md).

</div>
