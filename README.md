# مجموعه بازی‌های ری‌لیب (فارسی، اندروید)

یک اپلیکیشن اندروید به زبان C که هفت بازی از مخزن [raysan5/raylib-games](https://github.com/raysan5/raylib-games) را در یک مجموعه جمع کرده است. همه‌ی منوها، راهنماها و متن‌های داخل بازی فارسی هستند.

## بازی‌ها

| بازی | رویداد |
|---|---|
| دکتر لاک‌پشت و آقای گامرا (Dr. Turtle & Mr. Gamera) | CEV 2014 |
| فقط انجام بده (Just Do) | GGJ 2015 |
| فرار اسکلتی (Skully Escape) | King Game Jam 2015 |
| فصل‌های کوآلا (Koala Seasons) | emegeme 2015 |
| جمع‌کننده‌ی موج (Wave Collector) | GGJ 2017 |
| گربه در برابر رومبا (Cat vs Roomba) | GGJ 2019 |
| هزارتوی رترو سه‌بعدی (Retro Maze 3D) | GGJ 2021 |

## ویژگی‌ها

- منوی اصلی با تصویر هر بازی
- صفحه‌ی راهنمای فارسی قبل از هر بازی: توضیح بازی و کار هر دکمه
- دکمه‌های لمسی روی صفحه برای بازی‌هایی که کیبورد لازم دارند
- برگشت به منو با دکمه‌ی ضربدر بالای صفحه یا دکمه‌ی برگشت گوشی
- فونت وزیرمتن و چیدمان راست‌به‌چپ

## نصب

فایل APK را از بخش [Releases](../../releases) دانلود و نصب کنید (اندروید ۷ به بالا، arm64 و armv7).

## ساختار

- `src/host.c` : لانچر (NativeActivity)، صفحه‌ی راهنما، دکمه‌های لمسی، بارگذاری هر بازی با `dlopen`
- `src/shim.h` : جایگزینی توابع پنجره، ورودی و متن raylib برای اجرای بازی‌ها روی موبایل
- `fa/` : ترجمه‌ها، متن راهنماها و اسکریپت `gen.py` که متن فارسی را در زمان ساخت شکل‌دهی و راست‌به‌چپ می‌کند
- `games/` : کد و منابع اصلی هفت بازی
- `build.sh` : ساخت کامل APK

## ساخت

نیازمندی‌ها: Android NDK r27، Android SDK (android-34)، کد منبع raylib 5.5، `aapt2`، `zipalign`، `apksigner`، پایتون ۳ با `arabic-reshaper` و `python-bidi`.

```bash
pip install arabic-reshaper python-bidi
SDK=/path/to/sdk RAYLIB=/path/to/raylib/src ./build.sh
```

اگر `release.keystore` وجود نداشته باشد، اسکریپت یک کلید جدید می‌سازد.

## مجوز

کد بازی‌ها و raylib تحت مجوز zlib/libpng متعلق به Ramon Santamaria (@raysan5) و همکاران است (فایل `LICENSE` و `games/*/LICENSE`). فونت وزیرمتن تحت مجوز SIL OFL است (`fa/font/OFL.txt`).
