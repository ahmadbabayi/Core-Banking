# Core Banking — Project History

> این سند برای ثبت شواهد تاریخی آزمون‌ها، نتایج اجرای دستورات، Migrationها، Commitها و اشکالات و رفع آن‌ها است.
>
> قواعد کسب‌وکار و تصمیم‌های معماری پایدار در `docs/PROJECT_CONTEXT.md` نگهداری می‌شوند.
>
> نتایج تاریخی، وضعیت فعلی برنامه یا دیتابیس را تضمین نمی‌کنند. قبل از استفاده از شناسه‌های آزمایشی یا نتیجه‌های قدیمی، وضعیت واقعی بررسی شود.
>
> مخزن رسمی: https://github.com/ahmadbabayi/Core-Banking

## 1. شیوه ثبت شواهد

برای هر آزمون مهم، تا حدی که اطلاعات موجود باشد، موارد زیر ثبت شوند:

- تاریخ و زمان اجرای آزمون.
- Commit یا نسخه کد.
- محیط و نام دیتابیس.
- درخواست یا دستور دقیق.
- کد وضعیت HTTP یا خروجی واقعی.
- نتیجه مورد انتظار.
- وضعیت نهایی مانده‌ها و ثبت‌های حسابداری.
- محدودیت‌ها و آزمون‌هایی که هنوز انجام نشده‌اند.

اگر خروجی کامل درخواست یا پاسخ تاریخی حفظ نشده است، نباید متن آن بازسازی یا جعل شود. نتیجه خلاصه را با برچسب «نتیجه ثبت‌شده» و نه «خروجی کامل» ثبت کنید.

## 2. محیط و دستورات ثبت‌شده

محیط توسعه ثبت‌شده:
- Debian 12
- Qt 5.15.8
- GCC 12.2
- CMake 3.25
- PostgreSQL 15.x
- مسیر پروژه: `/home/it4850/Projects/CoreBanking`
- مسیر Build: `/home/it4850/Projects/build-CoreBanking-Desktop-Debug`
- دیتابیس اصلی: `corebanking`
- پورت API: `8080`

اتصال به دیتابیس اصلی:

```bash
psql -U corebanking -h localhost -d corebanking -W
```

دستور Build:

```bash
cmake --build /home/it4850/Projects/build-CoreBanking-Desktop-Debug -j2
```

آزمون Health API:

```bash
curl -i http://localhost:8080/api/v1/health
```

این دستورات نمونه‌های ثبت‌شده هستند؛ به‌خودی‌خود به معنای اجرای دوباره آن‌ها در زمان حاضر نیستند.

## 3. تاریخچه Migrationها

فهرست Migrationهای تاریخی شناخته‌شده:

| شماره | فایل | موضوع کلی |
|---|---|---|
| 001 | `001_geography_currency.sql` | جغرافیا و ارز |
| 002 | `002_remove_legacy_tables.sql` | حذف جداول قدیمی |
| 003 | `003_customer.sql` | ساختار مشتری |
| 004 | `004_customer_number_and_indexes.sql` | شماره مشتری و شاخص‌ها |
| 005 | `005_account_product_ledger.sql` | حساب، محصول و دفتر کل |
| 006 | `006_account_relationships.sql` | روابط حساب |
| 007 | `007_balances.sql` | مانده‌ها |
| 008 | `008_transaction.sql` | تراکنش |
| 009 | `009_journal.sql` | Journal |
| 010 | `010_financial_consistency.sql` | کنترل‌های یکپارچگی مالی |
| 011 | `011_city_code_global_unique.sql` | یکتایی سراسری کد شهر |
| 012 | `012_product_ledger_mapping.sql` | نگاشت محصول به دفتر کل |
| 013 | `013_account_type_serial.sql` | سریال مستقل نوع حساب |
| 014 | `014_product_balance_rules.sql` | قواعد مانده محصول و Override حساب |
| 015 | `015_account_holds.sql` | مسدودی وجه و رویدادهای آزادسازی |
| 016 | `016_allow_overdraft_balances.sql` | تغییرات مانده قابل برداشت، اضافه‌برداشت و Idempotency طبق سابقه پروژه |

نام و موضوع جدول بالا از سابقه پروژه جمع‌بندی شده است. برای جزئیات قطعی هر فایل، خود Migration مرجع است.

### 3.1 Migration 014 — قواعد مانده محصول

ساختارهای مربوط به قواعد مانده محصول و Override حساب ایجاد شدند.

قواعد مهم ثبت‌شده:
- حداقل مانده و مجازبودن اضافه‌برداشت مستقل‌اند.
- قواعد دارای بازه اعتبار هستند.
- برای بازه‌های زمانی، محدودیت‌های عدم هم‌پوشانی تعریف شده‌اند.
- Extension موردنیاز `btree_gist` در Schema ثبت شده است.

Migration 014 طبق سابقه قبلی با موفقیت اعمال شده بود. قبل از استفاده مجدد، وضعیت دیتابیس واقعی بررسی شود.

### 3.2 Migration 015 — مسدودی وجه

تاریخ ثبت و اجرا: 2026-10-24.

Commitهای مرتبط:
- `3258fdd` — `Add initial account holds migration`
- `ec4706e` — `Add hold event idempotency validation`

در تاریخ ثبت‌شده، هر دو Commit به `origin/main` ارسال شدند.

نسخه پشتیبان قبل از اجرا:

`database/backups/corebanking_before_015_20261024.dump`

طبق گزارش، Migration روی دیتابیس اصلی محلی `corebanking` اجرا شد و با `COMMIT` پایان یافت. وجود موارد زیر در دیتابیس اصلی بررسی و تأیید شده بود:
- `account_hold`
- `account_hold_events`
- `account_hold_status`
- Triggerهای اعتبارسنجی و محافظت از داده‌ها

### 3.3 آزمون‌های SQL برای Migration 015

این آزمون‌ها روی دیتابیس آزمایشی اجرا شدند و با `ROLLBACK` پایان یافتند؛ بنابراین نباید با آزمون یکپارچه HTTP یا اجرای داده‌های واقعی در دیتابیس اصلی اشتباه گرفته شوند.

| مورد آزمون | نتیجه ثبت‌شده |
|---|---|
| آزادسازی جزئی و محاسبه مبلغ باقی‌مانده | موفق |
| جلوگیری از درج دوباره رویداد در تکرار درخواست یکسان | موفق |
| آزادسازی کامل مبلغ باقی‌مانده | موفق |
| رد آزادسازی بیش از مبلغ باقی‌مانده | موفق |
| جلوگیری از `UPDATE` رویداد آزادسازی | موفق |
| جلوگیری از `DELETE` رویداد آزادسازی | موفق |
| صفرشدن مبلغ مسدود در زمان انقضا بدون نیاز به رویداد انقضا | موفق |
| الزام به `EXPIRY_RELEASE` برای آزادسازی مسدودی منقضی‌شده | موفق |
| رد استفاده مجدد از کلید Idempotency با محتوای متفاوت | موفق |
| حفظ رویداد اصلی در صورت استفاده نادرست از کلید | موفق |

این نتایج، آزمون‌های SQL ثبت‌شده هستند؛ آزمون بار هم‌زمان و آزمون کامل HTTP API برای مسدودی و آزادسازی با این شواهد اثبات نشده‌اند.

### 3.4 Migration 016 — تغییرات مالی و Idempotency

در الحاقیه پروژه با تاریخ 2026-10-26، موارد زیر گزارش شده بود:

- فایل `database/schema/016_allow_overdraft_balances.sql` در مخزن ثبت شده است.
- Migration در دیتابیس اصلی محلی `corebanking` با موفقیت اجرا شده است.
- فیلدهای زیر برای Idempotency تراکنش ایجاد و بررسی شده‌اند:
  - `idempotency_key`
  - `request_fingerprint`
  - `result_code`
  - `result_message`
- شاخص یکتای `uq_transaction_api_idempotency` ایجاد و بررسی شده است.
- قید `ck_account_balance_available` حذف شده است.
- قید نامنفی‌بودن `ledger_balance` حفظ شده است.
- وضعیت `REJECTED` برای تراکنش مجاز شده است.

این قسمت بر اساس گزارش تاریخی است؛ برای ادامه کار باید فایل Migration و Schema جاری دوباره بررسی شوند.

## 4. آزمون Health API

مسیر:

`GET /api/v1/health`

نتیجه تاریخی ثبت‌شده:

- وضعیت HTTP: `200 OK`
- بدنه:

```json
{"status":"UP"}
```

این نتیجه متعلق به اجرای قبلی است، نه اثبات در دسترس‌بودن سرور در زمان حاضر.

## 5. آزمون Product Management API

Commit مرتبط:

`7ca1fd9` — `Implement product management API`

مسیرهای ثبت‌شده:
- `POST /api/v1/products`
- `GET /api/v1/products`
- `GET /api/v1/products/{id}`
- `PATCH /api/v1/products/{id}/status`

در محیط آزمون، نتایج زیر ثبت شده‌اند:

| آزمون | نتیجه ثبت‌شده |
|---|---|
| دریافت فهرست اولیه | `count: 0` |
| فیلترهای `status=ACTIVE`، `accountTypeId=1` و `currencyId=1` در شروع آزمون | `count: 0` |
| ایجاد محصول بدون `currencyId` | `400`, کد `PRODUCT_REQUIRED_FIELDS` |
| ایجاد محصول معتبر | `201 Created` |
| شناسه محصول ایجادشده | `1` |
| استفاده از `currencyId=999` | `400`, کد `PRODUCT_INVALID_ACCOUNT_TYPE_OR_CURRENCY` |
| دریافت فهرست و جزئیات محصول | موفق |
| ایجاد دوباره کد محصول | `409`, کد `PRODUCT_DUPLICATE_CODE` |
| تغییر وضعیت محصول به `INACTIVE` | `200 OK` |

داده ایجادشده:
- کد: `TEST-CURRENT-IRR`
- نام: `Test Current Account IRR`
- `accountTypeId`: `1`
- `currencyId`: `1`
- `effectiveFrom`: `2026-10-12`
- شناسه: `1`

آخرین وضعیت ثبت‌شده در پایان آزمون، `INACTIVE` بود. وضعیت جاری محصول باید از API واقعی دوباره بررسی شود.

## 6. آزمون نگاشت Product–Ledger

در تاریخچه، نگاشت فعالی با شناسه `3` برای محصول `1` ثبت شده بود:

- `productLedgerMappingId`: `3`
- `productId`: `1`
- `ledgerAccountId`: `1`
- شروع اعتبار: `2026-10-14`
- پایان اعتبار: خالی
- وضعیت: فعال

این نگاشت در آزمون افتتاح حساب استفاده شد. این رکورد تاریخی است و پیش از استفاده مجدد باید از دیتابیس بررسی شود.

## 7. آزمون Ledger Account API

Commit مرتبط:

`7ca1fd9` — `Implement product management API`

مسیرهای API دفتر کل:
- `POST /api/v1/ledger-accounts`
- `GET /api/v1/ledger-accounts`
- `GET /api/v1/ledger-accounts/{id}`
- `PATCH /api/v1/ledger-accounts/{id}/status`

نتایج HTTP ثبت‌شده:

| آزمون | نتیجه |
|---|---|
| دریافت فهرست | `200 OK` |
| دریافت سرفصل با شناسه 1 | `200 OK` |
| فیلتر `currencyId=1` | `200 OK` |
| فیلتر `currencyId=abc` | `400 Bad Request` |
| ایجاد سرفصل با کد `20100102` | `201 Created` |
| ایجاد مجدد همان کد | `409 Conflict` |
| دریافت سرفصل با شناسه 2 | `200 OK` |
| تغییر وضعیت به `INACTIVE` | `200 OK` |
| فیلتر بر اساس وضعیت | موفق |
| بازگرداندن وضعیت به `ACTIVE` | `200 OK` |
| کد نامعتبر `123` | `400 Bad Request` |
| دسته‌بندی نامعتبر `SAVINGS` | `400 Bad Request` |
| والد ناموجود با شناسه `999999` | `404 Not Found` |

پس از آزمون‌های منفی، تعداد سرفصل‌ها همچنان دو مورد گزارش شد؛ بنابراین آزمون‌های نامعتبر رکورد جدید ایجاد نکرده بودند.

### داده‌های آزمون ثبت‌شده

1. شناسه `1`، کد `20100101`، نام `Test Current Account IRR`، ارز `1`، وضعیت `ACTIVE`، بدون والد.
2. شناسه `2`، کد `20100102`، نام `Test Savings Account IRR`، ارز `1`، والد `1`، وضعیت `ACTIVE`.

این نام‌ها نشان‌دهنده داده‌های آزمون‌اند و نباید معادل داده تولیدی فرض شوند.

## 8. آزمون Account Opening API

مسیر:

`POST /api/v1/accounts`

فیلدهای درخواست ثبت‌شده:
- `productId`
- `openingBranchId`
- `ownerCustomerIds`

مقادیر موجود در محیط آزمون:
- مشتری فعال: شناسه `49`
- محصول فعال: شناسه `1`
- شعبه فعال: شناسه `4`
- نگاشت محصول به سرفصل: شناسه `3`
- سرفصل دفتر کل: شناسه `1`

نتایج:

| آزمون | نتیجه |
|---|---|
| افتتاح حساب اول از طریق HTTP | `201 Created` |
| دریافت حساب اول | `200 OK` |
| افتتاح حساب دوم با همان مشتری، محصول و شعبه | `201 Created` |
| دریافت حساب دوم | `200 OK` |
| متفاوت‌بودن شماره حساب دو افتتاح | موفق |
| مانده اولیه حساب جدید | صفر |
| ایجاد Journal برای افتتاح حساب صفرمانده | انجام نشد |

شماره‌های مشاهده‌شده:
- `0100000000017`
- `0100000000022`

این دو شماره نمونه نتیجه اجرای الگوریتم هستند؛ نباید در کد به‌صورت ثابت استفاده شوند.

نتیجه تاریخی فوق نشان می‌دهد دو افتتاح حساب و دریافت جزئیات آن‌ها در محیط آزمون موفق بوده‌اند. نام دقیق دیتابیس مورد استفاده در این رکورد تاریخی مشخص نشده است؛ در نتیجه نباید بدون بررسی، آن را آزمون تأییدشده روی دیتابیس اصلی محسوب کرد.

## 9. آزمون Account API و چرخه عمر حساب

مسیرهای بررسی‌شده:
- `GET /api/v1/accounts/{id}`
- `PATCH /api/v1/accounts/{id}/status`

نتایج ثبت‌شده:

| آزمون | نتیجه |
|---|---|
| دریافت حساب موجود | `200 OK` |
| دریافت حساب `999999` | `404 Not Found` |
| وضعیت مقصد `UNKNOWN` | `400`, کد `INVALID_ACCOUNT_STATUS` |
| انتقال `ACTIVE` به `DORMANT` | `200 OK` |
| انتقال `DORMANT` به `ACTIVE` | `200 OK` |
| انتقال `ACTIVE` به `BLOCKED` | `200 OK` |
| انتقال `BLOCKED` به `ACTIVE` | `200 OK` |
| انتقال `ACTIVE` به `ACTIVE` | `422`, کد `ACCOUNT_STATUS_TRANSITION_REJECTED` |
| بستن حساب دوم | `200 OK` |
| فعال‌سازی حساب بسته‌شده | `422`, کد `ACCOUNT_STATUS_TRANSITION_REJECTED` |

در آزمون ثبت‌شده، پس از انتقال نامعتبر وضعیت قبلی حساب حفظ شد. مقدار `closedAt` حساب بسته‌شده نیز پس از رد فعال‌سازی مجدد حفظ شده بود.

وضعیت پایانی گزارش‌شده:
- حساب `1`: `ACTIVE`
- حساب `2`: `CLOSED`

این نتایج تمام ترکیب‌های وضعیت و تمام قواعد کسب‌وکار حساب را پوشش نمی‌دهند.

## 10. آزمون Deposit API در دیتابیس اصلی

تاریخ ثبت گزارش: 2026-10-26.

مسیر:

`POST /api/v1/deposits`

نتیجه ثبت‌شده:
- واریز یک واحد به حساب `1` در دیتابیس اصلی محلی `corebanking` موفق بود.
- تراکنش ایجادشده: شناسه `1`.
- Journal ایجادشده: شناسه `1`.
- وضعیت Journal: `POSTED`.
- سند متوازن گزارش شد.
- پس از واریز، `ledger_balance` حساب `1` برابر `1` و `available_balance` نیز برابر `1` بود.
- Retry با همان کلید Idempotency همان تراکنش را برگرداند و رکورد تکراری ایجاد نکرد.

سرفصل‌های استفاده‌شده در سابقه:
- سرفصل تسویه `10100101`: شناسه `4`، ارز `1`، دسته `ASSET`، فعال و قابل ثبت.
- سرفصل سپرده مشتری `20100101`: دسته `LIABILITY`.

این گزارش به معنای آزمون کامل همه حالت‌های Idempotency یا تأیید نهایی یکپارچگی در بار هم‌زمان نیست. آزمون کلید یکسان با payload متفاوت، هم‌زمانی واقعی و تمام مسیرهای Rollback جداگانه لازم‌اند.

## 11. آزمون Internal Transfer API

مسیر:

`POST /api/v1/transfers`

**Snapshot تاریخی در 2026-10-26** (و نه وضعیت نهایی کنونی):
- در آن تاریخ، API انتقال داخلی در مخزن پیاده‌سازی شده بود.
- در آن snapshot، انتقال موفق روی دیتابیس اصلی `corebanking` هنوز ثبت نشده بود.
- حساب `2` در آن گزارش `CLOSED` بود؛ وضعیت جاری هر حساب باید از API/دیتابیس همان محیط بررسی شود.
- مسیر نیازمند تسویه اضافه‌برداشت با `OVERDRAFT_SETTLEMENT_NOT_CONFIGURED` رد می‌شد.
- آزمون موفق انتقال در دیتابیس آزمایشی در سابقه قدیمی‌تر گزارش شده بود.

**اصلاح وضعیت در 2026-10-28:** کاربر تأیید کرده API انتقال داخلی تکمیل و تست شده است. این تأیید، عبارت «API تست نشده» را به‌عنوان وضعیت فعلی رفع می‌کند. با این حال، چون جزئیات تست جدید (محیط دیتابیس، payload، پاسخ و نتایج مانده/Journal) هنوز در این سند درج نشده، از آن نمی‌توان نتیجه گرفت که حتماً تست موفق در دیتابیس اصلی یا همه حالت‌های شکست اجرا شده است.

مواردی که همچنان در آزمون جامع نیازمند پوشش/ثبت شواهدند:
- انتقال با موجودی ناکافی و حفظ بی‌تغییری مانده در صورت رد.
- Rollback در تمام نقاط شکست.
- درخواست‌های هم‌زمان برای یک حساب مبدأ یا مقصد.
- Retry با کلید یکسان و محتوای متفاوت.
- تطبیق مانده حساب‌ها، مانده دفتر کل و Journal در همه سناریوها.
- مسیر نیازمند تسویه اضافه‌برداشت؛ تا تکمیل چرخه اضافه‌برداشت، رد امن این مسیر باید حفظ شود.

## 12. تاریخچه Commitهای مرتبط

Commitهای تاریخی ثبت‌شده:

| Commit | پیام |
|---|---|
| `ec035ff` | `Implement account transfer and financial posting` |
| `47815bd` | `Remove startup tests from main` |
| `b5c836a` | `Add product ledger mapping schema` |
| `b619965` | `Ignore database backup dumps` |
| `7ca1fd9` | `Implement product management API` |
| `0c5ac38` | `Add account opening and lifecycle API` |
| `eaf34ce` | `Add product and account balance rules schema` |
| `3258fdd` | `Add initial account holds migration` |
| `ec4706e` | `Add hold event idempotency validation` |
| `c37a1b7` | `Fix ledger balance posting for internal transfers` |
| `1fe1c1d` | `Implement deposit API and redesign internal transfers` |

این جدول بخشی از تاریخچه Commitهاست، نه تضمین ترتیب فعلی همه Commitها. در تاریخ 2026-10-26، دو Commit آخر بالا گزارش شده‌اند؛ SHA کامل HEAD و هماهنگی فعلی `origin/main` باید هنگام ادامه پروژه مجدداً بررسی شوند.

### جزئیات Commit افتتاح حساب

Commit `0c5ac38` شامل این تغییرات گزارش شده بود:
- سرویس افتتاح حساب.
- Controller افتتاح حساب.
- Controller دریافت حساب و تغییر وضعیت.
- اتصال مسیرها به HTTP Router.
- تغییرات لازم در `main.cpp` و `CMakeLists.txt`.
- Schema شماره 013 برای سریال مستقل نوع حساب.

### جزئیات تغییرات مسدودی

- `3258fdd`: افزودن Migration اولیه مسدودی.
- `ec4706e`: افزودن اعتبارسنجی Idempotency برای رویدادهای مسدودی.

### آخرین وضعیت Git ثبت‌شده

در تاریخ 2026-10-24، SHA محلی و ریموت زیر گزارش شده بود:

`ec4706e1a2d6dcb1b9ee0647d78b727ceed882c4`

این SHA پس از ثبت Commitهای 2026-10-26 دیگر نباید به‌عنوان آخرین HEAD فرض شود.

## 13. اشکالات و محدودیت‌های شناخته‌شده

### سازگاری سرویس‌های مالی با Schema جدید

سرویس‌های قدیمی مانده و ثبت حسابداری مرجع معماری جدید محسوب نمی‌شوند. مسیر انتقال واریز باید با قواعد و Schema جاری بررسی شود؛ این مورد به‌معنای منکرشدن تست APIهایی که کاربر تأیید کرده نیست، بلکه یکپارچگی مالی جامع و پوشش تمام سناریوها را هدف می‌گیرد.

### محاسبه مانده قابل برداشت

`available_balance` در Schema ذخیره می‌شود. وجود ستون به معنی تضمین محاسبه سازگار با مسدودی و اعتبار باقی‌مانده اضافه‌برداشت نیست.

### اضافه‌برداشت

تسویه اضافه‌برداشت و ثبت کامل بدهی مشتری و مطالبات بانک هنوز کامل و آزمون‌شده محسوب نمی‌شوند. مسیر انتقال نیازمند اضافه‌برداشت طبق سابقه با `OVERDRAFT_SETTLEMENT_NOT_CONFIGURED` رد می‌شود.

### مسدودی

Migration و Triggerهای مسدودی در دیتابیس ثبت شده‌اند، اما سرویس C++ و API کامل مسدودی و آزادسازی در وضعیت ثبت‌شده تأیید نشده‌اند.

### هم‌زمانی

آزمون SQL با `ROLLBACK` جایگزین آزمون بار هم‌زمان واقعی نیست. سناریوهای رقابتی در واریز، برداشت، انتقال، برگشت و آزادسازی مسدودی باید جداگانه آزمون شوند.

## 14. گام‌های بعدی ثبت‌شده در تاریخچه قبلی

این فهرست در تاریخچه قبلی نوشته شده بود و در بازبینی 2026-10-28 اصلاح شده است:
1. بررسی سازگاری `account_balance` و لایه‌های Repository/Service با Schema فعلی.
2. طراحی و تکمیل API ایجاد Hold، آزادسازی جزئی/کامل، انقضا و لغو؛ مسیرهای HTTP آن در Router بررسی‌شده وجود ندارند.
3. تکمیل Idempotency رویدادهای Hold: بازیابی نتیجه در Retry با همان `(hold_id, idempotency_key)` و یکسان‌بودن fingerprint/effective time.
4. تکمیل محاسبه اعتبار باقی‌مانده اضافه‌برداشت و ثبت بدهی مشتری/مطالبات بانک.
5. پوشش آزمون جامع HTTP و تطبیق مانده، Transaction، Journal، `ledger_account_balance` و رویدادهای Hold.
6. ثبت شواهد آزمون‌های مستقیم Province، Account Type و Product–Ledger Mapping در صورت موجودبودن/نیاز.
7. افزودن یا تعیین تکلیف endpointهای Withdrawal، Reversal، Balance و جست‌وجوی Transaction/Journal.
8. آزمون Idempotency با payload متفاوت، Rollback در نقاط شکست، موجودی ناکافی و بار هم‌زمان واقعی.
9. ثبت گزارش شفاف Build، تست HTTP و وضعیت Git. Commit/Push فقط پس از ارائه نتیجه و تأیید کاربر.

## 15. قاعده پایانی تاریخچه

History شاهدی از اتفاقات گذشته است. هر نتیجه باید همراه با محدودیت‌ها و محیط اجرای آن خوانده شود.

اگر در ادامه پروژه قاعده کسب‌وکار جدیدی تصویب شد، باید به `PROJECT_CONTEXT.md` منتقل شود. اگر آزمون جدیدی اجرا شد، نتیجه دقیق آن باید در همین فایل ثبت شود. سابقه قدیمی بدون آزمون جدید، مدرک کافی برای تأیید وضعیت جاری نیست.

## 16. بازبینی Router و اصلاح فهرست APIها — 2026-10-28

### منبع بررسی

- Commit گزارش‌شده از سوی کاربر: `038638e76a89012e1d94275b192514b4afb4696d`.
- فایل Router بررسی‌شده: `src/web/httprouter.cpp`.
- فایل سیم‌کشی Controllerها در برنامه: `src/main.cpp`.
- فهرست فایل‌های Build: `CMakeLists.txt`.
- اسناد بررسی‌شده: `docs/PROJECT_CONTEXT.md` و `docs/PROJECT_HISTORY.md`.

این بازبینی از کد Router برای استخراج method/path استفاده می‌کند، و از تأیید مستقیم کاربر برای وضعیت «تکمیل و تست‌شده» در دوازده گروه استفاده می‌کند. وجود یک route بدون گزارش تست، به‌تنهایی به‌عنوان تست‌شده ثبت نشده است. این بازبینی فقط مستنداتی/کدخوانی بود و در این نوبت Build یا آزمون HTTP جدیدی اجرا نشد؛ وضعیت آزمون APIهای دوازده‌گانه بر اساس تأیید کاربر است.

فایل‌های اصلاح‌شده‌ای که همراه این گزارش تحویل می‌شوند هنوز جایگزین فایل‌های درخت کاری کاربر نشده‌اند و Commit/Push جدیدی برای آن‌ها انجام نشده است.

### 16.1 فهرست کامل مسیرهای موجود در Router بررسی‌شده

| گروه | روش‌ها و مسیرها |
|---|---|
| Health | `GET /api/v1/health` |
| Transfers | `POST /api/v1/transfers` |
| Deposits | `POST /api/v1/deposits` |
| Accounts | `POST /api/v1/accounts`; `GET /api/v1/accounts/{id}`; `PATCH /api/v1/accounts/{id}/status` |
| Customers | `POST /api/v1/customers`; `GET /api/v1/customers?nationalId={value}`; `GET /api/v1/customers/{id}` |
| Currencies | `POST /api/v1/currencies`; `GET /api/v1/currencies`; `GET /api/v1/currencies/{id}` |
| Account Types | `POST /api/v1/account-types`; `GET /api/v1/account-types` (فیلتر `status`, `currencyId`); `GET /api/v1/account-types/{id}`; `PATCH /api/v1/account-types/{id}/status` |
| Products | `POST /api/v1/products`; `GET /api/v1/products` (فیلتر `status`, `accountTypeId`, `currencyId`); `GET /api/v1/products/{id}`; `PATCH /api/v1/products/{id}/status` |
| Product–Ledger Mappings | `POST /api/v1/product-ledger-mappings`; `GET /api/v1/product-ledger-mappings` (فیلتر `status`, `productId`, `ledgerAccountId`); `GET /api/v1/product-ledger-mappings/{id}`; `PATCH /api/v1/product-ledger-mappings/{id}/status`; `PATCH /api/v1/product-ledger-mappings/{id}/effective-to` |
| Ledger Accounts | `POST /api/v1/ledger-accounts`; `GET /api/v1/ledger-accounts` (فیلتر `status`, `category`, `currencyId`); `GET /api/v1/ledger-accounts/{id}`; `PATCH /api/v1/ledger-accounts/{id}/status` |
| Countries | `POST /api/v1/countries`; `GET /api/v1/countries`; `GET /api/v1/countries/{id}` |
| Provinces | `POST /api/v1/provinces`; `GET /api/v1/provinces`; `GET /api/v1/provinces/{id}` |
| Cities | `POST /api/v1/cities`; `GET /api/v1/cities`; `GET /api/v1/cities/{id}` |
| Branches | `POST /api/v1/branches`; `GET /api/v1/branches`; `GET /api/v1/branches/{id}`; `PUT /api/v1/branches/{id}`; `PATCH /api/v1/branches/{id}/status` |

Router در صورت ناشناخته‌بودن مسیر، پاسخ `404 Not Found` با کد `ROUTE_NOT_FOUND` برمی‌گرداند. برای Deposit و Transfer، اگر Controller مربوطه تنظیم نشده باشد، Router پاسخ `503 Service Unavailable` برمی‌گرداند.

### 16.2 APIهای تکمیل و تست‌شده — تأیید مستقیم کاربر در 2026-10-28

کاربر صریحاً تأیید کرد همه گروه‌های زیر پیاده‌سازی و تست شده‌اند. این جدول مستقل است تا هنگام ادامهٔ پروژه این قابلیت‌ها به‌اشتباه «باقی‌مانده» معرفی نشوند.

| گروه API | مسیرهای Router | وضعیت ثبت‌شده |
|---|---|---|
| Health | `GET /api/v1/health` | تکمیل و تست‌شده |
| Countries | `POST /api/v1/countries`؛ `GET /api/v1/countries`؛ `GET /api/v1/countries/{id}` | تکمیل و تست‌شده |
| Currencies | `POST /api/v1/currencies`؛ `GET /api/v1/currencies`؛ `GET /api/v1/currencies/{id}` | تکمیل و تست‌شده |
| Cities | `POST /api/v1/cities`؛ `GET /api/v1/cities`؛ `GET /api/v1/cities/{id}` | تکمیل و تست‌شده |
| Branches | `POST /api/v1/branches`؛ `GET /api/v1/branches`؛ `GET /api/v1/branches/{id}`؛ `PUT /api/v1/branches/{id}`؛ `PATCH /api/v1/branches/{id}/status` | تکمیل و تست‌شده |
| Customers | `POST /api/v1/customers`؛ `GET /api/v1/customers?nationalId={value}`؛ `GET /api/v1/customers/{id}` | تکمیل و تست‌شده |
| Products | `POST /api/v1/products`؛ `GET /api/v1/products`؛ `GET /api/v1/products/{id}`؛ `PATCH /api/v1/products/{id}/status` | تکمیل و تست‌شده |
| Ledger Accounts | `POST /api/v1/ledger-accounts`؛ `GET /api/v1/ledger-accounts`؛ `GET /api/v1/ledger-accounts/{id}`؛ `PATCH /api/v1/ledger-accounts/{id}/status` | تکمیل و تست‌شده |
| Account Opening | `POST /api/v1/accounts` | تکمیل و تست‌شده |
| Account Details / Status | `GET /api/v1/accounts/{id}`؛ `PATCH /api/v1/accounts/{id}/status` | تکمیل و تست‌شده |
| Deposits | `POST /api/v1/deposits` | تکمیل و تست‌شده |
| Internal Transfers | `POST /api/v1/transfers` | تکمیل و تست‌شده |

این وضعیت بر اساس تأیید مستقیم کاربر است. چون جزئیات کامل تست همه گروه‌ها (تاریخ، محیط، payload، پاسخ و تطبیق مانده/Journal) در History موجود نیست، هیچ خروجی HTTP جدیدی بازسازی یا حدس زده نشده و نباید همه این تست‌ها را خودبه‌خود «تست روی دیتابیس اصلی» یا «پوشش کامل همه سناریوها» نامید.

### 16.3 مسیرهای پیاده‌سازی‌شده که شواهد تست آن‌ها در History کافی نیست

برای Province، Account Type و تمام عملیات Product–Ledger Mapping، مسیر در Router وجود دارد ولی شواهد تست HTTP مستقیم هر عملیات در سابقه فعلی کامل نیست. نگاشت با شناسه `3` در آزمون افتتاح حساب استفاده شده؛ این تنها، به معنی تست همه endpointهای نگاشت نیست. این سه گروه را API مفقود تلقی نکنید؛ شواهد آزمون را بیابید یا فقط در صورت اجرا نشدن آزمون لازم، تست اضافه کنید.

### 16.4 مواردی که Router مسیرشان را ندارد

در Router بررسی‌شده endpointی برای Hold، Hold release/cancel/expiry، Withdrawal، Reversal، دریافت Balance، فهرست/جزئیات Transaction یا Journal، مدیریت `product_balance_rule` و `account_balance_rule_override`، مدیریت روابط/اختیارات حساب و مدیریت مستقل محدودیت‌های عملیاتی دیده نشد. وجود جدول یا Migration مرتبط به معنی وجود API نیست. این موارد در بخش «کارهای باقی‌مانده» ثبت می‌شوند؛ هیچ مسیر پیشنهادی به‌عنوان قرارداد فعلی فرض نشده است.

## 17. فهرست کارهای باقی‌مانده پس از بازبینی 2026-10-28

1. **Hold API:** تکمیل Controller/Service/Repository و ثبت مسیرهای HTTP برای ایجاد، مشاهده و آزادسازی جزئی/کامل، لغو و انقضا. منطق دیتابیس Migration 015 وجود دارد، اما endpointهای آن در Router نیستند.
2. **Withdrawal:** تعیین قرارداد و پیاده‌سازی برداشت با بررسی وجه قابل برداشت، Holdها، حداقل مانده، اضافه‌برداشت مجاز و Journal متوازن.
3. **Reversal:** ایجاد API برگشت که تراکنش و Journal معکوس مستقل بسازد، برگشت دوگانه را با کنترل هم‌زمانی رد کند و اثر کارمزد/Hold/Overdraft را لحاظ کند.
4. **Overdraft settlement:** جایگزینی مسیر رد `OVERDRAFT_SETTLEMENT_NOT_CONFIGURED` فقط پس از پیاده‌سازی و آزمون ثبت بدهی مشتری و مطالبات بانک؛ مانده سپرده مشتری نباید برای نمایش بدهی منفی شود.
5. **Balance and history endpoints:** تصمیم درباره نیاز و قرارداد APIهای دریافت مانده، تراکنش‌ها و Journal؛ در صورت تأیید نیاز، پیاده‌سازی با مجوزهای دسترسی لازم.
6. **Available balance invariant:** بررسی یکپارچگی فرمول `ledger_balance - active_holds + remaining_overdraft_limit` در Deposit، Transfer و مسیرهای مالی آینده.
7. **بازنویسی/هم‌ترازی سرویس‌های مالی قدیمی:** سرویس‌ها و Repositoryهای قدیمی مانده حساب، تراکنش و ثبت دفتر کل باید با Schema بازطراحی‌شده تطبیق داده یا بازنویسی شوند. تا وقتی سازگاری آن‌ها با `CURRENT_SCHEMA.sql` و قواعد جدید (Hold، Idempotency، Journal و اضافه‌برداشت) اثبات نشده، آن‌ها را مرجع معماری فعلی فرض نکنید.
8. **Financial reconciliation:** کنترل اینکه هر Journal ثبت‌شده متوازن باشد و مانده حساب‌ها با Transactionها و مجموع Debit/Credit دفتر کل سازگار بماند.
9. **Concurrency / Idempotency / Rollback:** تست درخواست‌های رقابتی؛ کلید یکسان با payload متفاوت؛ Retry؛ موجودی ناکافی؛ شکست بین درج Transaction، Journal و به‌روزرسانی مانده؛ اطمینان از عدم ثبت تکراری.
10. **ثبت شواهد آزمون:** ثبت مستقیم تست‌های Province، Account Type و Product–Ledger Mapping؛ تکمیل جزئیات تست‌های APIهای تأییدشده توسط کاربر در صورت امکان، بدون جعل خروجی تاریخی.
11. **بازبینی نهایی Router و راه‌اندازی:** تأیید اینکه `main.cpp` Controllerها را به Router متصل می‌کند، Build جاری موفق است و پاسخ 503 ناشی از Controller تنظیم‌نشده رخ نمی‌دهد.
12. **به‌روزرسانی اسناد بعد از هر کار:** Context برای قراردادها، تصمیم‌ها و وضعیت فعلی؛ History برای SHA، محیط، دستور، پاسخ، کنترل مانده/Journal و محدودیت‌های آزمون.

این فهرست به معنای باقی‌ماندن دوازده گروه API تأییدشده از سوی کاربر نیست؛ موارد فوق عمدتاً endpointهایی هستند که Router ندارد، عمق کامل آزمون مالی را می‌خواهند، یا شواهد مستقیمشان در History ناقص است.

## 18. پیاده‌سازی HoldService — 2026-11-01

### 18.1 محدوده و فایل‌ها

- ایجاد `src/application/holdservice.h`
- ایجاد `src/application/holdservice.cpp`
- تغییر `CMakeLists.txt` فقط برای افزودن دو فایل بالا به target (با تأیید کاربر)
- به‌روزرسانی `docs/PROJECT_CONTEXT.md` و همین سند
- ایجاد گزارش `docs/opencode-reports/HOLD_SERVICE_IMPLEMENTATION.md`

در این مرحله هیچ Controller، Router، Endpoint، `main.cpp`، Migration یا تغییر Git انجام نشد.

### 18.2 پیش‌نیاز Schema

کاربر اجرای موفق Migration 017 را تأیید کرد. با اتصال read-only به `corebanking` موارد زیر تأیید شدند:

- ستون‌های `account_hold.idempotency_key` (`varchar(100)`, nullable) و `account_hold.request_fingerprint` (`varchar(64)`, nullable)
- `ck_hold_idempotency_pair`، `ck_hold_idempotency_key_length` و `ck_hold_fingerprint_length`
- ایندکس یکتای جزئی `uq_hold_api_idempotency` روی `idempotency_key` برای مقادیر غیر NULL
- وجود VIEW `account_hold_status` و Trigger اعتبارسنجی رویداد مطابق Migration 015

هیچ DDL یا DML اجرا نشد.

### 18.3 Build

دستور اجراشده:

```bash
cmake --build /home/ahmad/projects/build-CoreBanking-Desktop-Debug -j2
```

نتیجه واقعی خروجی:

```text
-- Configuring done
-- Generating done
-- Build files have been written to: /home/ahmad/projects/build-CoreBanking-Desktop-Debug
[  1%] Building CXX object CMakeFiles/CoreBanking.dir/src/application/holdservice.cpp.o
[  2%] Building CXX object CMakeFiles/CoreBanking.dir/src/infrastructure/database.cpp.o
[  4%] Linking CXX executable CoreBanking
[100%] Built target CoreBanking
```

Build موفق بود. هیچ هشدار کامپایلر در خروجی مشاهده نشد. پس از یک اصلاح کوچک در بایندینگ پارامتر Idempotency، Build افزایشی دوباره اجرا شد و مجدداً با `[100%] Built target CoreBanking` پایان یافت.

### 18.4 آزمون‌ها

- آزمون HTTP انجام نشد؛ در این مرحله هیچ Controller/Route برای Hold وجود ندارد و فراخوانی سرویس از طریق API محلی ممکن نیست.
- داده آزمایشی ایجاد نشد و هیچ نوشتن مستقیم در دیتابیس انجام نشد.
- بررسی دیتابیس فقط read-only با نقش `corebanking_reader` انجام شد.
- آزمون عملکردی `createHold`/`createEvent`، Idempotency، قفل‌ها و سناریوهای خطا باید در مرحله Controller/Route و با API واقعی انجام و ثبت شود.

### 18.5 نکات پیاده‌سازی

- `createHold`: اعتبارسنجی ورودی، fingerprint بخش 8.1 طراحی، Advisory Lock با پیشوند `HOLD:`، Idempotency Lookup روی `account_hold`، قفل Account → Balance → Hold، بررسی وضعیت حساب/محصول/سرفصل، `AvailableForHold = ledger_balance - active holds`، INSERT با Idempotency، خواندن `account_hold_status` پیش از Commit.
- `createEvent`: پارس و نرمال‌سازی زمان پیش از Idempotency، fingerprint بخش 8.2، Advisory Lock با پیشوند `HOLD-EVENT:`، Pre-check رویداد پیش از اعتبارسنجی وضعیت/مبلغ، قفل Account → Balance → Hold، بازخوانی وضعیت از VIEW، قواعد مبلغ PARTIAL/FULL/EXPIRY/CANCELLATION و نگاشت خطاهای Trigger.
- در همه SELECTها خطای `exec()` از نتیجه صفر ردیف (`query.next() == false`) جدا مدیریت می‌شود و `numRowsAffected()` مبنای تشخیص وجود ردیف نیست.
- در مسیر رقابت نادر `uq_hold_api_idempotency`، برای امکان ادامه Query پس از خطای PostgreSQL از `SAVEPOINT hold_insert` و `ROLLBACK TO SAVEPOINT` استفاده شد؛ سپس ردیف موجود خوانده و نتیجه قبلی برگردانده می‌شود.
- فیلد `replayed` به `HoldResult` و `HoldEventResult` اضافه شد تا Controller مرحله بعد بتواند 201 (ایجاد جدید) را از 200 (Retry) تفکیک کند.
- کد خطای `HOLD_INVALID_REFERENCE` برای طول بیش از حد `referenceType`/`referenceId` اضافه شد؛ این مورد در جدول خطاهای طراحی به‌صراحت نیامده بود ولی برای جلوگیری از خطای 500 ناشی از طول ستون لازم است.
- برای محاسبه موجودی Hold، تابع بارگذاری وضعیت حساب علاوه بر فیلدهای Deposit، ستون `b.ledger_balance` را نیز می‌خواند؛ به همین دلیل SQL آن نسخه تطبیق‌یافته‌ی `loadLockedAccount` است و بخش Overdraft (که برای Hold استفاده نمی‌شود) حذف شده است.

### 18.6 محدودیت‌های باقی‌مانده

- Controller، Route و Endpointهای Hold هنوز وجود ندارند.
- قرارداد پاسخ JSON و نگاشت HTTP (201/200/422/409/404/500) در مرحله Controller پیاده‌سازی و آزمون می‌شود.
- آزمون هم‌زمانی واقعی، Retry با payload متفاوت، موجودی ناکافی و بررسی مالی پس از Commit هنوز اجرا نشده‌اند.

### 18.7 تکمیل HoldService — 2026-11-02

#### محدوده و فایل‌ها

- تغییر `src/application/holdservice.h`
- تغییر `src/application/holdservice.cpp`
- به‌روزرسانی `docs/PROJECT_CONTEXT.md`
- به‌روزرسانی همین سند
- به‌روزرسانی `docs/opencode-reports/HOLD_SERVICE_IMPLEMENTATION.md`

هیچ Controller، Route، Endpoint، Migration، تغییر Schema، `main.cpp`، `CMakeLists.txt`، `DepositService` یا `TransferService` تغییر نکرد. هیچ عملیات Git انجام نشد.

#### تغییرات پیاده‌سازی

- افزودن `databaseNow()` با خواندن `CURRENT_TIMESTAMP` داخل تراکنش و Truncate به میلی‌ثانیه. زمان پیش‌فرض Hold و Event اکنون از دیتابیس می‌آید.
- Fingerprint بدون زمان ارسالی تغییر نکرده است؛ زمان پیش‌فرض سرور وارد Fingerprint نمی‌شود.
- Idempotency Lookup در `createHold` و `createEvent` پیش از اعتبارسنجی‌های وابسته به وضعیت فعلی Hold باقی مانده است.
- افزودن `HoldStatusData`، `HoldEventData`، `HoldQueryResult`، `HoldListResult` و `HoldEventsResult`.
- افزودن `getHoldById`، `getHoldsByAccount` و `getHoldEvents`.
- افزودن `snapshot` و `hasSnapshot` به `HoldResult` و `HoldEventResult` و پرکردن آن در همه مسیرهای `Completed` پیش از Commit، شامل Retry و بازیابی Unique Conflict.
- مقاوم‌سازی نگاشت خطا با SQLSTATE، `databaseText()`، `text()` و نام Constraint/Index. کدهای اعتبارسنجی Trigger به Rejected و کدهای immutability/ناشناخته به Failed نگاشت می‌شوند.
- افزودن `SAVEPOINT hold_event_insert` و مسیر بازیابی `uq_account_hold_event_idempotency`. شکست `ROLLBACK TO SAVEPOINT` باعث پایان تراکنش با خطا می‌شود و ادامه Query انجام نمی‌شود.

#### Build

دستور اجراشده:

```bash
cmake --build /home/ahmad/projects/build-CoreBanking-Desktop-Debug -j2
```

خروجی نهایی:

```text
[  1%] Building CXX object CMakeFiles/CoreBanking.dir/src/application/holdservice.cpp.o
[  2%] Linking CXX executable CoreBanking
[100%] Built target CoreBanking
```

نتیجه: موفق. هشدار کامپایلری در خروجی مشاهده نشد.

#### آزمون‌ها

- **آزمون HTTP: انجام نشد.** در این مرحله Controller/Route/Endpoint وجود ندارد و نوشتن از طریق API ممکن نیست.
- **آزمون نوشتن Hold/Event: انجام نشد.** هیچ داده آزمایشی ایجاد نشد و هیچ DML اجرا نشد.
- **بررسی Schema: فقط read-only** با نقش `corebanking_reader` روی `corebanking`:
  - وجود `account_hold.idempotency_key` و `request_fingerprint`
  - وجود ایندکس `uq_hold_api_idempotency`
  - وجود ستون‌های VIEW `account_hold_status`
  - وجود Triggerهای `trg_validate_account_hold_event` و `trg_account_hold_event_immutable`
  - خروجی نمونه `CURRENT_TIMESTAMP` با فرمت ISO-8601 UTC و میلی‌ثانیه
- **آزمون مسیرهای خواندن:** یک Harness موقت خارج از مخزن در `/tmp/opencode/hold_read_test.cpp` با اتصال read-only به نقش `corebanking_reader` اجرا شد. موارد بررسی‌شده:
  - `getHoldById(0)` → `Failed` با `HOLD_INVALID_HOLD_ID`
  - `getHoldById(999999999)` → `NotFound` با `HOLD_NOT_FOUND`
  - `getHoldsByAccount(0)` → `Failed` با `HOLD_INVALID_ACCOUNT_ID`
  - `getHoldsByAccount(1)` → `Completed` با لیست خالی
  - `getHoldEvents(0)` → `Failed` با `HOLD_INVALID_HOLD_ID`
  - `getHoldEvents(999999999)` → `HoldNotFound` با `HOLD_NOT_FOUND`
  - خروجی: `READ_METHOD_CHECKS_PASSED`
- در زمان اجرای آزمون، جدول‌های `account_hold` و `account_hold_events` صفر ردیف داشتند؛ بنابراین مسیرهای خواندن با داده واقعی Hold و Event و همچنین Snapshot مسیر Create هنوز آزمون نشده‌اند.

#### شناسه‌های ایجادشده

هیچ شناسه کسب‌وکاری جدیدی ایجاد نشد.

#### محدودیت‌های باقی‌مانده

- Controller، Route و Endpointهای Hold هنوز وجود ندارند.
- آزمون HTTP، Idempotency واقعی، Snapshot پس از Create، خطاهای Trigger و هم‌زمانی باید در مرحله Controller با API واقعی انجام شوند.
- `database/CURRENT_SCHEMA.sql` نسبت به Migration 017 همچنان قدیمی است؛ در این مرحله تغییر نکرد.

### 18.8 HoldController و اتصال HTTP — 2026-11-02

#### محدوده و فایل‌ها

- ایجاد `src/web/holdcontroller.h`
- ایجاد `src/web/holdcontroller.cpp`
- تغییر `src/web/httprouter.h` و `src/web/httprouter.cpp`
- تغییر `src/main.cpp`
- تغییر `CMakeLists.txt` برای افزودن فایل‌های Controller
- به‌روزرسانی `docs/PROJECT_CONTEXT.md` و همین سند
- ایجاد `docs/opencode-reports/HOLD_CONTROLLER_IMPLEMENTATION.md`

هیچ Migration، DDL/DML مستقیم، تغییر Schema، تغییر `DepositService`/`TransferService` یا عملیات Git انجام نشد.

#### Endpointهای پیاده‌شده

- `POST /api/v1/holds`
- `GET /api/v1/holds/{id}`
- `GET /api/v1/holds?accountId={id}`
- `POST /api/v1/holds/{id}/events`
- `GET /api/v1/holds/{id}/events`

Controller برای پاسخ Create از Snapshot سرویس استفاده می‌کند و پس از Commit هیچ Query جدیدی اجرا نمی‌کند. ایجاد جدید `201`، Retry دقیق `200`، تعارض Idempotency `409`، ورودی نامعتبر `400`، Hold/Account ناموجود `404`، رد کسب‌وکاری `422` و خطای داخلی `500` برمی‌گرداند. نبود Controller در Router نیز `503 HOLD_SERVICE_UNAVAILABLE` است.

#### Build

```bash
cmake --build /home/ahmad/projects/build-CoreBanking-Desktop-Debug -j2
```

خروجی نهایی:

```text
-- Configuring done
-- Generating done
-- Build files have been written to: /home/ahmad/projects/build-CoreBanking-Desktop-Debug
[  1%] Building CXX object CMakeFiles/CoreBanking.dir/src/main.cpp.o
[  2%] Building CXX object CMakeFiles/CoreBanking.dir/src/web/httpserver.cpp.o
[  4%] Building CXX object CMakeFiles/CoreBanking.dir/src/web/httprouter.cpp.o
[  5%] Building CXX object CMakeFiles/CoreBanking.dir/src/web/holdcontroller.cpp.o
[  2%] Linking CXX executable CoreBanking
[100%] Built target CoreBanking
```

در تلاش اول، خطای نوع `QString` در برابر `HttpResponse::status` مشاهده و اصلاح شد؛ Build نهایی موفق بود.

#### آزمون HTTP محلی

سرور محلی از Build فعلی روی `http://localhost:8080` اجرا و پس از آزمون متوقف شد. همه نوشتن‌ها از API انجام شدند.

| سناریو | نتیجه |
|---|---|
| `POST /api/v1/holds` با `stage3-hold-001-20261102` و مبلغ `0.10` | `201`، `holdId=1`، status=`ACTIVE`، snapshot کامل |
| Retry همان Hold با همان Payload | `200`، همان `holdId=1`، `replayed=true` |
| همان کلید با Payload متفاوت | `409 IDEMPOTENCY_KEY_REUSED` |
| `GET /api/v1/holds/1` | `200`، Snapshot منطبق |
| `GET /api/v1/holds/999999999` | `404 HOLD_NOT_FOUND` |
| `GET /api/v1/holds?accountId=1` | `200`، `count=1` |
| `GET /api/v1/holds` بدون `accountId` | `400 MISSING_ACCOUNT_ID` |
| `GET /api/v1/holds?accountId=abc` | `400 HOLD_INVALID_ACCOUNT_ID` |
| `GET /api/v1/holds/abc` | `400 INVALID_HOLD_ID` |
| `POST /holds/1/events` با PARTIAL `0.04` | `201`، `eventId=1`، remaining=`0.06`، status=`PARTIALLY_RELEASED` |
| Retry همان Event | `200`، همان `eventId=1`، `replayed=true` |
| `POST /holds/1/events` با FULL_RELEASE | `201`، `eventId=2`، remaining=`0`، status=`RELEASED` |
| Retry FULL_RELEASE | `200`، همان `eventId=2`، `replayed=true` |
| همان کلید Event با Payload متفاوت | `409 IDEMPOTENCY_KEY_REUSED` |
| `GET /holds/1/events` | `200`، `count=2`، هر دو Event |
| `POST /holds/999999999/events` | `404 HOLD_NOT_FOUND` |
| `GET /holds/999999999/events` | `404 HOLD_NOT_FOUND` |
| JSON نامعتبر | `400 INVALID_JSON` |
| `eventType` نامعتبر | `400 HOLD_INVALID_EVENT_TYPE` |
| PARTIAL برابر remaining | `422 PARTIAL_RELEASE_MUST_BE_LESS_THAN_REMAINING_AMOUNT` |
| رویداد با `effectiveAt` آینده | `422 ACCOUNT_HOLD_EVENT_CANNOT_BE_FUTURE_DATED` |
| Hold با مبلغ بیشتر از موجودی قابل Hold | `422 INSUFFICIENT_AVAILABLE_FUNDS` |
| Hold برای حساب ناموجود | `404 ACCOUNT_NOT_FOUND` |

داده‌های ساخته‌شده:

- Hold `1`: `stage3-hold-001-20261102`، مبلغ `0.10`، وضعیت نهایی `RELEASED`
- Event `1`: `PARTIAL_RELEASE` مبلغ `0.04` روی Hold `1`
- Event `2`: `FULL_RELEASE` مبلغ `0.06` روی Hold `1`
- Hold `2`: `stage3-hold-002-20261102`، مبلغ `0.05`، وضعیت نهایی `RELEASED`
- Event `3`: `FULL_RELEASE` مبلغ `0.05` روی Hold `2`

بررسی read-only دیتابیس:

- `account_balance` حساب `1` قبل و بعد از همه عملیات: `ledger_balance=1`، `available_balance=1`
- `account_hold_status`: Holdهای `1` و `2` با `remaining_amount=0`، `currently_blocked_amount=0` و وضعیت `RELEASED`
- `account_hold_events`: سه رویداد مطابق موارد بالا

#### محدودیت‌ها و انحراف‌های ثبت‌شده

- `HoldEventResult` در این مرحله فیلدهای واقعی Event را برنمی‌گرداند و Controller آن‌ها را از ورودی درخواست منعکس می‌کرد. این محدودیت در بخش 18.9 رفع شد.
- آزمون هم‌زمانی، بار، Expiry Release واقعی، CANCELLATION_RELEASE و پوشش کامل همه حالت‌های مرزی Trigger انجام نشده است.
- `database/CURRENT_SCHEMA.sql` همچنان نسبت به Migration 017 قدیمی است و تغییر نکرد.

### 18.9 اصلاح HoldEventResult برای بازگرداندن داده واقعی Event — 2026-11-02

#### محدوده و فایل‌ها

- تغییر `src/application/holdservice.h`
- تغییر `src/application/holdservice.cpp`
- تغییر `src/web/holdcontroller.h`
- تغییر `src/web/holdcontroller.cpp`
- به‌روزرسانی `docs/PROJECT_CONTEXT.md` و همین سند
- ایجاد `docs/opencode-reports/HOLD_EVENT_RESULT_FIX.md`

هیچ Migration، DDL/DML مستقیم، تغییر Schema، تغییر منطق کسب‌وکار یا تغییر در سرویس‌های دیگر انجام نشد.

#### تغییرات

- `HoldEventResult` اکنون فیلدهای `eventId`، `holdId`، `eventType`، `amount`، `effectiveAt` و `reasonCode` را دارد.
- یک Loader جدید، رکورد Event را با `eventId` از `account_hold_events` داخل همان تراکنش می‌خواند.
- این Loader در مسیر ایجاد جدید، Trigger RETURN NULL، بازیابی Unique Conflict و Idempotency Retry پیش از Commit فراخوانی می‌شود.
- Controller دیگر از `amount`، `effectiveAt` و `reasonCode` ورودی برای ساخت پاسخ استفاده نمی‌کند و پاسخ را از `HoldEventResult` می‌سازد.
- هیچ Query پس از Commit اضافه نشد.

#### Build

```bash
cmake --build /home/ahmad/projects/build-CoreBanking-Desktop-Debug -j2
```

خروجی نهایی:

```text
[  1%] Building CXX object CMakeFiles/CoreBanking.dir/src/application/holdservice.cpp.o
[  2%] Building CXX object CMakeFiles/CoreBanking.dir/src/main.cpp.o
[  4%] Building CXX object CMakeFiles/CoreBanking.dir/src/web/httpserver.cpp.o
[  5%] Building CXX object CMakeFiles/CoreBanking.dir/src/web/httprouter.cpp.o
[  7%] Building CXX object CMakeFiles/CoreBanking.dir/src/web/holdcontroller.cpp.o
[  8%] Linking CXX executable CoreBanking
[100%] Built target CoreBanking
```

نتیجه: موفق، بدون هشدار کامپایلر در خروجی.

#### آزمون HTTP

- Hold جدید `3` از API با مبلغ `0.01` و کلید `stage4-hold-001-20261102` ایجاد شد.
- Event بدون `effectiveAt` با `FULL_RELEASE` و کلید `stage4-evt-full-001` ایجاد شد:
  - پاسخ ایجاد: `201`، `eventId=4`، `amount="0.01"`، `effectiveAt="2026-11-02T18:41:31.810Z"`، `holdStatus="RELEASED"`
  - Retry همان درخواست: `200`، همان `eventId=4`، همان `amount` و همان `effectiveAt`، `replayed=true`
- بررسی read-only دیتابیس:
  - رکورد Event `4`: `amount=0.01`، `effective_at=2026-11-02 22:11:31.81+03:30`، `reason_code=API_TEST_EVENT_DEFAULT_TIME`
  - زمان پاسخ `18:41:31.810Z` با مقدار ذخیره‌شده در دیتابیس منطبق است.
- `account_balance` حساب `1` پس از آزمون: `ledger_balance=1`، `available_balance=1`
- Hold `3` در `account_hold_status`: `remaining_amount=0`، `currently_blocked_amount=0`، `status=RELEASED`

#### محدودیت

آزمون هم‌زمانی و مسیرهای Expiry/Cancellation همچنان خارج از این اصلاح باقی مانده‌اند.

### 18.10 اصلاح دقت مبلغ در Hold API — 2026-11-02

#### محدوده و فایل‌ها

- تغییر `src/web/holdcontroller.cpp`
- به‌روزرسانی `docs/PROJECT_CONTEXT.md` و همین سند
- به‌روزرسانی `docs/opencode-reports/HOLD_CONTROLLER_DESIGN.md`
- به‌روزرسانی `docs/opencode-reports/HOLD_CONTROLLER_IMPLEMENTATION.md`
- ایجاد `docs/opencode-reports/HOLD_AMOUNT_VALIDATION_FIX.md`

هیچ Migration یا تغییر Schema، DDL/DML مستقیم، تغییر `HoldService`، تغییر `DepositService`/`TransferService` یا عملیات Git انجام نشد.

#### منطق اعتبارسنجی

- `amountToText` که ورودی عددی JSON را با `QString::number(value, 'f', 8)` تبدیل می‌کرد حذف شد.
- `amount` در Hold و Event فقط به‌صورت JSON string پذیرفته می‌شود.
- رشته خالی، فاصله ابتدا/انتها و ورودی عددی JSON در Controller با `400 INVALID_AMOUNT` رد می‌شوند.
- اعتبارسنجی دقیق‌تر مقدار (مثبت بودن، حداکثر ۸ رقم اعشار، رد قالب علمی/جداکننده/صفر) در `HoldService` باقی مانده و پاسخ آن `400 HOLD_INVALID_AMOUNT` است.
- `HoldService` مقدار معتبر را قبل از Fingerprint نرمال می‌کند؛ بنابراین `"0.10"` و `"0.1"` یک مقدار canonical دارند.
- ستون‌های مبلغ در Schema فعلی `numeric` بدون precision/scale ثابت هستند؛ محدودیت ۸ رقم اعشار قاعده موجود سرویس است و فرض جدیدی درباره دقت ارز ایجاد نشد.

#### Build

```bash
cmake --build /home/ahmad/projects/build-CoreBanking-Desktop-Debug -j2
```

خروجی نهایی:

```text
[  1%] Building CXX object CMakeFiles/CoreBanking.dir/src/web/holdcontroller.cpp.o
[  2%] Linking CXX executable CoreBanking
[100%] Built target CoreBanking
```

نتیجه: موفق، بدون هشدار کامپایلر در خروجی.

#### آزمون‌های HTTP

| ورودی | نتیجه |
|---|---|
| `"0.12"` | `201`، مبلغ ذخیره‌شده `0.12` |
| `"0.12345678"` | `201`، مبلغ ذخیره‌شده دقیقاً `0.12345678` |
| `"0.123456789"` | `400 HOLD_INVALID_AMOUNT` |
| عدد JSON `0.1` | `400 INVALID_AMOUNT` |
| `"0"` | `400 HOLD_INVALID_AMOUNT` |
| `"-0.1"` | `400 HOLD_INVALID_AMOUNT` |
| `""` | `400 INVALID_AMOUNT` |
| `" 0.1"` و `"0.1 "` | `400 INVALID_AMOUNT` |
| `"   "` | `400 INVALID_AMOUNT` |
| `"1e-3"` | `400 HOLD_INVALID_AMOUNT` |
| `"1,000.00"` | `400 HOLD_INVALID_AMOUNT` |
| `"+0.1"` | `400 HOLD_INVALID_AMOUNT` |
| `"01.0"` | `400 HOLD_INVALID_AMOUNT` |
| Event با `amount` عددی JSON | `400 INVALID_AMOUNT` |
| Event با `"0.123456789"` | `400 HOLD_INVALID_AMOUNT` |

آزمون Idempotency canonical:

- ایجاد Hold با `amount="0.10"` و کلید `amount-canonical-20261102` → `201`، `holdId=6`
- Retry همان کلید با `amount="0.1"` → `200`، همان `holdId=6`، `replayed=true`
- مقدار ذخیره‌شده در دیتابیس: `0.1`

#### داده‌های آزمایشی جدید

- Hold `4`، مبلغ `0.12`، کلید `amount-valid-2dp-20261102`، وضعیت نهایی `RELEASED`
- Hold `5`، مبلغ `0.12345678`، کلید `amount-valid-8dp-20261102`، وضعیت نهایی `RELEASED`
- Hold `6`، مبلغ `0.1`، کلید `amount-canonical-20261102`، وضعیت نهایی `RELEASED`
- Eventهای `5`، `6` و `7` برای آزادسازی کامل این Holdها

`account_balance` حساب `1` پس از آزمون: `ledger_balance=1`، `available_balance=1`.

#### محدودیت‌ها

- آزمون هم‌زمانی انجام نشد.
- هیچ مبلغی در مسیر عددی JSON گرد نشد؛ چنین ورودی‌ای اکنون رد می‌شود.

### 18.11 اصلاح Idempotency مربوط به `effectiveAt` رویداد — 2026-11-03

#### محدوده و فایل‌ها

- تغییر `src/application/holdservice.cpp`
- تغییر `src/web/holdcontroller.cpp`
- به‌روزرسانی `docs/PROJECT_CONTEXT.md` و همین سند
- ایجاد `docs/opencode-reports/HOLD_EVENT_EFFECTIVE_AT_IDEMPOTENCY_FIX.md`

هیچ Migration یا تغییر Schema، DDL/DML مستقیم، تغییر `DepositService`/`TransferService`، تغییر `main.cpp`/`CMakeLists.txt` یا عملیات Git انجام نشد.

#### بررسی Fingerprint و علت نقص

- `fingerprintForEvent` شامل `holdId`، `eventType`، `amount` (فقط `PARTIAL_RELEASE`)، `effectiveAt` (نرمال‌شده یا رشته خالی)، `reasonCode`، `referenceType` و `referenceId` است.
- نتیجه Fingerprint رویداد ذخیره نمی‌شود؛ `account_hold_events` ستون `request_fingerprint` ندارد و Lookup فیلدبه‌فیلد است.
- در `lookupEventByKey` قدیمی، اگر Retry بدون `effectiveAt` بود، شرط زمان Wildcard می‌شد و زمان ذخیره‌شده مقایسه نمی‌شد؛ در نتیجه Retry بدون زمان برای رویداد اولیه صریح به‌اشتباه Replay می‌شد.

#### منطق اصلاح‌شده

- Presence/absence زمان در Lookup اضافه شد. برای درخواست بدون `effectiveAt`، ردیف ذخیره‌شده باید `effective_at = date_trunc('milliseconds', created_at)` باشد. برای درخواست با زمان صریح، مقدار ذخیره‌شده باید با زمان نرمال‌شده کلاینت برابر باشد و شرط پیش‌فرض بالا را نداشته باشد.
- عدم تطابق `effectiveAt` با کد `IDEMPOTENCY_CONFLICT` و HTTP `409` پاسخ داده می‌شود. این کد در `HoldController` به `409 Conflict` نگاشت شد.
- سایر فیلدها همچنان با `IDEMPOTENCY_KEY_REUSED` و HTTP `409` رد می‌شوند.
- `fingerprintForEvent` تغییر نکرد، چون از قبل «غایب» را با رشته خالی و «صریح» را با مقدار نرمال‌شده تفکیک می‌کرد؛ نقص در منطق Lookup بود.

#### Build

```bash
cmake --build /home/ahmad/projects/build-CoreBanking-Desktop-Debug -j2
```

خروجی نهایی:

```text
[  1%] Building CXX object CMakeFiles/CoreBanking.dir/src/application/holdservice.cpp.o
[  2%] Linking CXX executable CoreBanking
[100%] Built target CoreBanking
```

نتیجه: موفق، بدون هشدار کامپایلر در خروجی.

#### آزمون‌های HTTP

سرور محلی `http://localhost:8080`، دیتابیس `corebanking`. Hold آزمایشی `7` روی حساب `1` با مبلغ `0.50` ساخته شد. زمان‌های صریح: `T1=2026-11-03T16:23:06.000Z` و `T2=2026-11-03T16:23:07.000Z`.

| سناریو | نتیجه |
|---|---|
| Retry یکسان با `effectiveAt` صریح | `201` سپس `200`، `replayed=true`، همان `eventId=8` |
| Retry یکسان بدون `effectiveAt` | `201` سپس `200`، `replayed=true`، همان `eventId=9` |
| اولیه صریح، Retry بدون زمان | `201` سپس `409 IDEMPOTENCY_CONFLICT` |
| اولیه بدون زمان، Retry صریح | `201` سپس `409 IDEMPOTENCY_CONFLICT` |
| دو `effectiveAt` صریح متفاوت | `201` سپس `409 IDEMPOTENCY_CONFLICT` |
| تفاوت `reasonCode` بدون زمان | `201` سپس `409 IDEMPOTENCY_KEY_REUSED` |

#### بررسی دیتابیس

با نقش read-only `corebanking_reader`:

- برای `hold_id=7` دقیقاً ۶ رویداد با ۶ کلید مجزا ثبت شد؛ Retryها رکورد تکراری ایجاد نکردند.
- مجموع آزادشده `0.06` از مبلغ اولیه `0.50` بود.
- ردیف‌های بدون زمان دارای `effective_at = date_trunc('milliseconds', created_at)` و ردیف‌های صریح دارای مقدار T1 بودند.

#### داده‌های آزمایشی جدید

- Hold `7`، مبلغ `0.50`، کلید `effat-review-1793723166-hold`
- Eventهای `8` تا `13` با کلیدهای `effat-review-1793723166-t1` تا `effat-review-1793723166-t6`

#### محدودیت‌ها

- تشخیص Presence زمان به رابطه `effective_at` با `created_at` وابسته است، چون ستون Presence/Fingerprint در جدول رویداد وجود ندارد.
- اگر زمان صریح درخواست اولیه دقیقاً برابر `date_trunc('milliseconds', created_at)` باشد، تشخیص ممکن است اشتباه شود. رفع قطعی نیازمند Migration و ذخیره Presence/Fingerprint است و در این مرحله انجام نشد.
- آزمون هم‌زمانی برای این تغییر انجام نشد.

### 18.12 پیاده‌سازی Versioned Idempotency رویداد Hold — 2026-11-09

#### محدوده و فایل‌ها

- تغییر `src/application/holdservice.cpp`
- تغییر `src/web/holdcontroller.cpp`
- ایجاد `src/application/holdeventfingerprint.h`
- ایجاد `tests/hold_event_fingerprint_and_validation_test.cpp`
- ایجاد `docs/opencode-reports/HOLD_EVENT_VERSIONED_IDEMPOTENCY_IMPLEMENTATION.md`
- به‌روزرسانی `docs/PROJECT_CONTEXT.md` و همین سند

انجام نشد: اجرای Migration 018، هر نوع DDL/DML یا نوشتن در دیتابیس، تغییر فایل Migration یا `CURRENT_SCHEMA.sql`، آزمون HTTP، تغییر `CMakeLists.txt`، `DepositService`، `TransferService` یا `main.cpp`، و هر عملیات Git.

#### Canonicalizer نسخه ۱

- Trim با مجموعه ثابت Unicode White_Space نسخه ۱ پیاده‌سازی شد؛ Whitespace داخلی حفظ می‌شود و U+001C تا U+001F جزو مجموعه نیستند.
- طول فیلدها با `toUtf8().size()` محاسبه می‌شود.
- Amount با حذف صفرهای انتهایی و نقطه اعشاری انتهایی Canonical می‌شود.
- Timestamp به UTC تبدیل و به میلی‌ثانیه Truncate می‌شود. Parser ابتدا کسر ثانیه را به سه رقم Truncate می‌کند تا Round کردن Qt رخ ندهد.
- Timestamp بدون Timezone و Timestamp نامعتبر رد می‌شوند.
- Payload با ترتیب `HOLD_EVENT_FP`، نسخه، HoldId، EventType، AmountProvided/Amount، EffectiveAtProvided/EffectiveAt، ReasonCode، ReferenceType و ReferenceId و Trailing Newline ساخته می‌شود.

#### Test Vectorها

| Vector | Hash |
|---|---|
| A — با `effectiveAt` صریح | `f541ed0f9447fc6e41b03dae6cef34e49d95e2f6978ba96a6b52c625c73bb1d1` |
| B — بدون `effectiveAt` | `5e7271fc717f758194af0a0a66247da6a65e34d669359d084876397a3fa5ea8f` |

هر دو Hash در آزمون Unit C++ با Payload دقیقاً هم‌شکل SQL بازتولید شدند.

#### Service و Lookup

- INSERT رویداد اکنون `request_fingerprint`، `fingerprint_version = 1` و `effective_at_provided` را ارسال می‌کند.
- `lookupEventByKey` سه ستون Metadata را می‌خواند.
- هر سه NULL: Legacy Fallback با مقایسه فیلد‌به‌فیلد و heuristic قبلی زمان.
- Metadata ناقص: Fail-Closed با `ACCOUNT_HOLD_EVENT_FINGERPRINT_INVALID`.
- Version ناشناخته: Fail-Closed با `ACCOUNT_HOLD_EVENT_FINGERPRINT_VERSION_UNSUPPORTED`.
- Version 1: بررسی فرمت و مقایسه Fingerprint؛ Replay فقط با برابری کامل.
- مسیرهای Replay، Conflict، Unique Conflict با Savepoint و Trigger RETURN NULL حفظ شدند.
- تفکیک `IDEMPOTENCY_CONFLICT` و `IDEMPOTENCY_KEY_REUSED` مطابق رفتار قبلی حفظ شد.

#### Validation و نگاشت خطا

- U+0000 در همه ورودی‌های متنی Hold و Event در Controller و Service رد می‌شود.
- Controller کد `INVALID_TEXT_INPUT` و Service کد `HOLD_INVALID_TEXT_INPUT` را با HTTP `400` برمی‌گردانند.
- کدهای اعتبارسنجی جدید Trigger به `422`، Metadata/Fingerprint به `500` و Immutability به `500` نگاشت می‌شوند.
- `triggerErrorInfo` کدهای جدید را می‌شناسد و کدهای Fail-Closed را به `Failed` نگاشت می‌کند.

#### Build

```bash
cmake --build /home/ahmad/projects/build-CoreBanking-Desktop-Debug -j2
```

خروجی نهایی:

```text
[  1%] Building CXX object CMakeFiles/CoreBanking.dir/src/application/holdservice.cpp.o
[  2%] Linking CXX executable CoreBanking
[100%] Built target CoreBanking
```

نتیجه: موفق.

#### آزمون Unit

```bash
g++ -std=c++17 -fPIC -I. \
  tests/hold_event_fingerprint_and_validation_test.cpp \
  src/application/holdservice.cpp \
  src/web/holdcontroller.cpp \
  src/web/apiresponse.cpp \
  $(pkg-config --cflags --libs Qt5Core Qt5Sql) \
  -o /tmp/hold_event_fingerprint_and_validation_test

/tmp/hold_event_fingerprint_and_validation_test
```

خروجی:

```text
All hold event fingerprint and validation tests passed
```

پوشش آزمون: Trim نسخه ۱، Amount Canonical، Timestamp با Timezone/بدون Timezone، Truncate میلی‌ثانیه، UTF-8 byte length، هر دو Test Vector، Legacy/Versioned classification، Metadata ناقص، Version ناشناخته، Fingerprint نامعتبر، و U+0000 در Service و Controller.

#### آزمون‌های انجام‌نشده

- Replay و Conflict واقعی از طریق API و دیتابیس پس از Migration 018
- Legacy Retry واقعی بدون و با `effectiveAt` صریح
- هم‌زمانی و Unique Conflict واقعی
- بررسی Read-only ستون‌های Metadata و Fingerprint ردیف‌های جدید
- آزمون Trigger جدید با INSERT مستقیم

#### داده‌های آزمایشی جدید

هیچ داده‌ای از طریق API یا SQL ایجاد یا تغییر نکرد.

#### محدودیت‌ها

- در زمان ثبت این بخش، Migration 018 اجرا نشده بود؛ بنابراین Schema آن زمان ستون‌های جدید را نداشت و Service جدید بدون Migration قابل استقرار نبود. وضعیت به‌روز در بخش 18.14 آمده است.
- Migration 018 بدون Service جدید نیز نوشتن Event را متوقف می‌کند؛ استقرار باید هماهنگ و در Maintenance Window باشد.
- تطابق Hashها در سطح Unit تأیید شد، نه با فراخوانی توابع SQL روی دیتابیس.
- رویه Restore و Rollback باید طبق گزارش آمادگی Migration بررسی شود.

### 18.13 جمع‌بندی نهایی Versioned Idempotency رویداد Hold — 2026-11-11

#### محدوده و فایل‌ها

- تغییر `src/application/holdeventfingerprint.h`
- تغییر `src/application/holdservice.h`
- تغییر `src/application/holdservice.cpp`
- تغییر `tests/hold_event_fingerprint_and_validation_test.cpp`
- ایجاد `docs/opencode-reports/HOLD_EVENT_FINAL_CLOSURE.md`
- ایجاد `docs/opencode-reports/HOLD_018_COREBANKING_TEST_PLAN.md`
- به‌روزرسانی کوتاه `docs/PROJECT_CONTEXT.md` و همین سند

انجام نشد: اتصال به دیتابیس، هر نوع DDL/DML یا Migration، تغییر فایل Migration یا `CURRENT_SCHEMA.sql`، تغییر `HoldController`، `CMakeLists.txt`، `DepositService`، `TransferService` یا `main.cpp`، آزمون HTTP/یکپارچه‌سازی، و هر عملیات Git.

#### تعیین تکلیف موارد باز

- تفاوت Legacy مقایسه `amount` برای آزادسازی کامل حفظ شد: Trigger خط ۵۱۸ Migration 018 برای همه انواع مبلغ را مقایسه می‌کند، ولی Lookup سرویس فقط برای `PARTIAL_RELEASE` مبلغ را بررسی می‌کند. مسیر عادی API پیش از INSERT همان رویداد را Replay می‌کند؛ فقط رقابت باریک روی ردیف Legacy می‌تواند `409` بدهد. این رفتار از Migration 015 نیز وجود داشت.
- ریسک Round/Truncate برای Retry Holdهای Legacy تأیید شد: Qt 5.15.8 برای `...06.1239Z` مقدار `...06.124Z` تولید می‌کند، در حالی که Parser جدید `...06.123Z` می‌سازد. سازگاری صرفاً در کد اضافه شد: Fingerprint فعلی و یک Fingerprint کاندید Legacy محاسبه می‌شود و Replay فقط با برابری Fingerprint ذخیره‌شده با یکی از آن دو پذیرفته می‌شود. Timestamp بدون Timezone همچنان طبق قرارداد جدید رد می‌شود.
- پاسخ عمومی چهار کد `ACCOUNT_HOLD_EVENT_FINGERPRINT_*` از متن خام دیتابیس به پیام ثابت تغییر کرد و متن خام فقط با `qWarning` ثبت می‌شود.
- منشأ `ACCOUNT_HOLD_EVENT_INVALID_EVENT_TYPE`، `INVALID_REASON_CODE`، `INVALID_AMOUNT` و `INVALID_EFFECTIVE_AT` فقط شاخه دفاعی Trigger است و از مسیر عادی API قابل‌دسترس نیست. نگاشت `422` به‌عنوان قرارداد API تغییر نکرد.
- تشخیص Metadata به تابع Production `classifyMetadata` منتقل شد و Service از همان تابع استفاده می‌کند.

#### آزمون‌های Unit اضافه‌شده

- همه ۸ ترکیب NULL/غیرNULL برای سه ستون Metadata.
- Versionهای `0`، `-1` و `2` و Fingerprint کوتاه/uppercase.
- یکسانی Fingerprint برای `0.10` و `0.1`.
- نادیده‌گرفتن مبلغ محاسبه‌شده در Fingerprint `FULL_RELEASE`.
- Timestamp با Offset مثبت، Offset فقط‌ساعت، Offset منفی و Truncate بدون Round.
- سازگاری Fingerprint Hold Legacy: Round قبلی Qt در برابر Truncate جدید و پذیرش Fingerprint ذخیره‌شده Legacy فقط با کاندید Legacy.

#### Build

```bash
cmake --build /home/ahmad/projects/build-CoreBanking-Desktop-Debug -j2
```

خروجی واقعی:

```text
[  1%] Building CXX object CMakeFiles/CoreBanking.dir/src/main.cpp.o
[  2%] Building CXX object CMakeFiles/CoreBanking.dir/src/application/holdservice.cpp.o
[  4%] Building CXX object CMakeFiles/CoreBanking.dir/src/web/httpserver.cpp.o
[  5%] Building CXX object CMakeFiles/CoreBanking.dir/src/web/httprouter.cpp.o
[  7%] Building CXX object CMakeFiles/CoreBanking.dir/src/web/holdcontroller.cpp.o
[  8%] Linking CXX executable CoreBanking
[100%] Built target CoreBanking
```

نتیجه: موفق.

#### آزمون Unit

```bash
g++ -std=c++17 -fPIC -I. \
  tests/hold_event_fingerprint_and_validation_test.cpp \
  src/application/holdservice.cpp \
  src/web/holdcontroller.cpp \
  src/web/apiresponse.cpp \
  $(pkg-config --cflags --libs Qt5Core Qt5Sql) \
  -o /tmp/hold_event_fingerprint_and_validation_test

/tmp/hold_event_fingerprint_and_validation_test
```

خروجی واقعی:

```text
All hold event fingerprint and validation tests passed
```

نتیجه: موفق و بدون اتصال به دیتابیس.

#### داده‌های آزمایشی جدید

هیچ داده‌ای از طریق API یا SQL ایجاد یا تغییر نکرد.

#### محدودیت‌ها

- در زمان ثبت این بخش، Migration 018 و آزمون یکپارچه‌سازی هنوز اجرا نشده بودند؛ وضعیت به‌روز در بخش 18.14 آمده است.
- در زمان ثبت این بخش، تطابق Fingerprint با توابع SQL روی دیتابیس آزمون نشده بود؛ این آزمون در بخش 18.14 انجام شد.
- سازگاری Holdهای Legacy با Timestamp بیش از سه رقم اعشار در کد اضافه شد و آزمون Unit دارد؛ در زمان ثبت این بخش آزمون Regression دیتابیس هنوز اجرا نشده بود. آزمون مصنوعی پس از 018 در بخش 18.14 انجام شد.
- در 2026-11-11 کاربر حفظ HTTP `400` برای Timestamp بدون Timezone را پذیرفت؛ این مورد به‌عنوان محدودیت شناخته‌شده ثبت شد و اصلاح جدیدی انجام نشد.
- بررسی فقط‌خواندنی پیش از Migration روی `corebanking`: Schema روی 017 بود و 018 اعمال نشده بود؛ 7 Hold و 13 Event موجود بود. Eventهای 8 و 9 به‌عنوان Fixture Legacy با زمان صریح و غایب قابل استفاده‌اند. Hold 7 با زمان صریح روی مرز `.000` است و مسیر Fallback چهاررقمی را فعال نمی‌کند؛ برای این آزمون از Hold مصنوعی پس از 018 استفاده می‌شود. باینری قدیمی پیش از 018 موجود نبود و سرویس در حال اجرا نبود. هیچ نوشتن، API یا تغییر باینری انجام نشد.
- برنامه آزمون دیتابیس توسعه `corebanking` در `docs/opencode-reports/HOLD_018_COREBANKING_TEST_PLAN.md` آماده شد؛ اجرای پس از 018 در بخش 18.14 و بخش ۱۲ همان گزارش ثبت شده است.
- تصمیم درباره نگاشت `ACCOUNT_HOLD_EVENT_INVALID_*` به `422` یا `500` باقی است.
- هیچ رویه Restore/Rollback آزمون یا تأیید نشده است.

### 18.14 استقرار و آزمون یکپارچه‌سازی Hold پس از Migration 018 — 2026-11-11

#### محدوده و فایل‌ها

- تغییر `docs/PROJECT_CONTEXT.md`
- تغییر `docs/PROJECT_HISTORY.md`
- تغییر `docs/opencode-reports/HOLD_018_COREBANKING_TEST_PLAN.md` (افزودن بخش ۱۲ نتایج و دستورهای باقی‌مانده)
- کد برنامه، `CMakeLists.txt`، فایل Migration و `CURRENT_SCHEMA.sql` در این مرحله توسط مدل تغییر نکردند.

اقدامات کاربر پیش از این مرحله: تهیه دامپ کامل پیش از 018 در `database/backups`، اجرای موفق Migration 018 با COMMIT، و به‌روزرسانی `database/CURRENT_SCHEMA.sql` با pg_dump از دیتابیس واقعی.

انجام نشد: هیچ SQL نوشتنی مستقیم، Migration، DDL، تغییر Schema، Build مجدد، اجرای Unit Test مجدد، یا عملیات Git توسط مدل انجام نشد. آزمون‌های SQL کنترل‌شده بخش ۸ برنامه آزمون نیز اجرا نشدند.

#### بررسی read-only پس از 018

اتصال فقط با نقش `corebanking_reader` روی `corebanking`:

- ستون‌های `account_hold_events.request_fingerprint` (`character varying`)، `fingerprint_version` (`smallint`) و `effective_at_provided` (`boolean`) موجودند.
- Constraintهای `ck_account_hold_event_fingerprint_format`، `ck_account_hold_event_fingerprint_version` و `ck_account_hold_event_idempotency_metadata` موجودند؛ Constraintهای قبلی `amount`، `idempotency_key`، `reason` و `type` نیز حفظ شده‌اند.
- توابع `hold_event_fp_trim(text)`، `hold_event_canonical_amount(numeric)`، `hold_event_fingerprint_v1(...)` و `hold_event_fingerprint(...)` موجودند.
- Triggerهای `trg_validate_account_hold_event` و `trg_account_hold_event_immutable` فعال‌اند.
- `database/CURRENT_SCHEMA.sql` همین ستون‌ها، Constraintها، توابع و Triggerها را منعکس می‌کند.
- پیش از نوشتن جدید: `total_events=13`، `legacy_events=13`، `non_legacy_events=0`، `hold_count=7`.
- پس از آزمون: `total_events=17`، `legacy_events=13`، `versioned_events=4`، `inconsistent_metadata=0`، `hold_count=9`.

#### اجرای باینری جدید

- باینری: `/home/ahmad/projects/build-CoreBanking-Desktop-Debug/CoreBanking` با زمان `2026-11-11 16:51`.
- فرآیند جدید با PID `5240` اجرا شد و روی پورت `8080` گوش می‌دهد.
- `GET /api/v1/health` پاسخ `200` با `{"data":{"status":"UP"},"success":true}` داد.
- باینری قدیمی اجرا نشد.

#### آزمون تطابق Fingerprint C++ و SQL

یک Probe موقت در `/tmp/fp_probe.cpp` با `HoldEventFingerprintV1::fingerprint` کامپایل و اجرا شد. برای Test Vector A و ورودی با `reasonCode` فارسی `سلام`:

- C++ Vector A: `f541ed0f9447fc6e41b03dae6cef34e49d95e2f6978ba96a6b52c625c73bb1d1`
- SQL Vector A: `f541ed0f9447fc6e41b03dae6cef34e49d95e2f6978ba96a6b52c625c73bb1d1`
- C++ فارسی: `3ece7c699eb93232f9d0589a92e720d51dc1871eb14eb274a8decf13e7756ee2`
- SQL فارسی: `3ece7c699eb93232f9d0589a92e720d51dc1871eb14eb274a8decf13e7756ee2`

نتیجه: برابر و موفق.

#### آزمون‌های API

- ایجاد Hold جدید (حساب `1`، مبلغ `0.10`، کلید `hold018-api-20261111-h1`) → `201`، `holdId=8`.
- ایجاد Event (`PARTIAL_RELEASE`، `0.01`، `R`، کلید `hold018-api-20261111-e1`) → `201`، `eventId=14`.
- همان درخواست → `200`، همان `eventId=14`، `replayed=true`.
- همان کلید با `effectiveAt` متفاوت → `409 IDEMPOTENCY_CONFLICT`.
- همان کلید با `amount` متفاوت → `409 IDEMPOTENCY_KEY_REUSED`.
- Legacy Event `8` (`effat-review-1793723166-t1`) با `effectiveAt=2026-11-03T16:23:06.000Z` → `200 replayed=true`، همان `eventId=8`.
- Legacy Event `9` (`effat-review-1793723166-t2`) بدون `effectiveAt` → `200 replayed=true`، همان `eventId=9`.
- همان کلید Legacy با زمان متفاوت `2026-11-03T16:28:25.390Z` → `409 IDEMPOTENCY_CONFLICT`.
- Hold مصنوعی پس از 018 با `effectiveAt=2026-11-03T16:23:06.123Z` و کلید `hold018-api-20261111-h2` → `201`، `holdId=9`.
- Retry همان Hold با `effectiveAt=2026-11-03T16:23:06.1229Z` → `200 replayed=true`، همان `holdId=9` (مسیر Fallback Round/Truncate).
- هم‌زمانی دو درخواست با کلید یکسان `hold018-api-20261111-c1` روی Hold `8` → یکی `201 eventId=15` و دیگری `200 replayed=true` با همان `eventId=15`؛ فقط یک ردیف.
- هم‌زمانی دو درخواست با کلیدهای متفاوت `hold018-api-20261111-c2a` و `hold018-api-20261111-c2b` → دو Event مستقل `eventId=16` و `eventId=17` با `201`.
- Timestamp بدون Timezone (`2026-11-03T16:23:06`) → `400 HOLD_INVALID_EFFECTIVE_AT`؛ هیچ ردیفی با کلید `hold018-api-20261111-tz` ایجاد نشد.

#### داده‌های ایجادشده

- Hold `8`، حساب `1`، کلید `hold018-api-20261111-h1`، مبلغ `0.10`، `reasonCode=H018`، وضعیت نهایی `PARTIALLY_RELEASED`، رویدادهای `14` تا `17`، آزادشده `0.04`، باقی‌مانده `0.06`.
- Hold `9`، حساب `1`، کلید `hold018-api-20261111-h2`، مبلغ `0.02`، `reasonCode=H018-ROUND`، `effectiveAt=2026-11-03T16:23:06.123Z` (`.1229Z` به همان Replay شد)، بدون Event، باقی‌مانده `0.02`.
- Eventهای جدید `14` (`hold018-api-20261111-e1`)، `15` (`hold018-api-20261111-c1`)، `16` (`hold018-api-20261111-c2a`) و `17` (`hold018-api-20261111-c2b`) روی Hold `8`؛ همه `PARTIAL_RELEASE` با مبلغ `0.01`، Metadata کامل، `fingerprint_version=1` و `effective_at_provided=false`.
- هیچ رکورد قبلی تغییر یا حذف نشد.

#### کنترل SQL پس از آزمون

- کنترل مجموع برای همه Holdها سازگار است؛ برای Hold `8`: مبلغ اولیه `0.10`، آزادشده `0.04`، باقی‌مانده `0.06`، `event_count=4`.
- Hold `7` بدون تغییر: مبلغ اولیه `0.50`، آزادشده `0.06`، باقی‌مانده `0.44`، `event_count=6`.
- تعداد ردیف‌های کلید هم‌زمانی `hold018-api-20261111-c1` برابر `1` است.
- تعداد کلید Timestamp بدون Timezone برابر `0` است.

#### وضعیت موارد تکمیلی و محدودیت‌ها

- آزمون‌های SQL کنترل‌شده بخش ۸ برنامه آزمون (رد Metadata ناقص، Version نامعتبر، Fingerprint بدفرمت و Trigger RETURN NULL روی ردیف Legacy) بخشی از دامنه آزمون API این مرحله نیستند و اجرای آن‌ها به تصمیم کاربر خارج از این دامنه واگذار شده است. اجرا نشده‌اند و موفق اعلام نمی‌شوند. دستورهای دقیق در بخش ۱۲ گزارش `HOLD_018_COREBANKING_TEST_PLAN.md` آمده است.
- Timestamp بدون Timezone برای Hold/Event همچنان `400` است؛ این محدودیت پذیرفته‌شده باقی می‌ماند.
- آزمون Round/Truncate روی Hold مصنوعی ساخته‌شده پس از 018 انجام شد و ادعای آزمون کامل رکورد ساخته‌شده با باینری قدیمی نیست.
- پوشش Expiry/Cancellation در بخش 18.15 تکمیل شد. آزمون بار، مرزهای اضافه و رویه Restore/Rollback صرفاً آزموده‌نشده‌اند و شرط پایان این مرحله نیستند.
- سرویس جدید در پایان مرحله در حال اجرا روی پورت `8080` باقی ماند.

### 18.15 آزمون API مسیرهای Expiry/Cancellation Hold — 2026-11-11

#### محدوده و فایل‌ها

- تغییر `docs/PROJECT_CONTEXT.md`
- تغییر `docs/PROJECT_HISTORY.md`
- تغییر `docs/opencode-reports/HOLD_018_COREBANKING_TEST_PLAN.md` (افزودن بخش ۱۳)
- هیچ تغییر کد، `CMakeLists.txt`، Migration، Schema یا `CURRENT_SCHEMA.sql` انجام نشد؛ چون مسیرهای `CANCELLATION_RELEASE` و `EXPIRY_RELEASE` از قبل در `HoldService::createEvent` و Endpoint عمومی `POST /api/v1/holds/{id}/events` پیاده‌سازی شده بودند.
- Build مجدد اجرا نشد چون کد تغییر نکرد. هیچ SQL نوشتنی مستقیم، DDL/DML یا عملیات Git انجام نشد.

#### آزمون‌های API

- ایجاد Hold `10` (حساب `1`، مبلغ `0.03`، کلید `hold018-cancel-20261111-h1`) → `201`، وضعیت `ACTIVE`.
- `CANCELLATION_RELEASE` روی Hold `10` با کلید `hold018-cancel-20261111-e1` → `201`، `eventId=18`، `holdStatus=CANCELLED`، `remainingAmount=0`، `currentlyBlockedAmount=0`.
- Retry همان Event → `200`، همان `eventId=18`، `replayed=true`.
- `FULL_RELEASE` جدید روی Hold لغوشده با کلید `hold018-cancel-20261111-e2` → `422 ACCOUNT_HOLD_ALREADY_FULLY_RELEASED`.
- ایجاد Hold `11` (حساب `1`، مبلغ `0.03`، `effectiveAt=2026-11-01T00:00:00Z`، `expiresAt=2026-11-02T00:00:00Z`، کلید `hold018-exp-20261111-h1`) → `201`، وضعیت `EXPIRED`، `currentlyBlockedAmount=0`.
- `CANCELLATION_RELEASE` روی Hold `11` با کلید `hold018-exp-20261111-e0` → `422 EXPIRED_HOLD_REQUIRES_EXPIRY_RELEASE`؛ هیچ Eventی ایجاد نشد.
- `EXPIRY_RELEASE` روی Hold `8` (غیرمنقضی) با کلید `hold018-exp-20261111-e2` → `422 ACCOUNT_HOLD_NOT_EXPIRED`؛ هیچ Eventی ایجاد نشد.
- `EXPIRY_RELEASE` روی Hold `11` با کلید `hold018-exp-20261111-e1` → `201`، `eventId=19`، `holdStatus=EXPIRED`، `remainingAmount=0`.
- Retry همان Event → `200`، همان `eventId=19`، `replayed=true`.

#### داده‌های ایجادشده

- Hold `10`، حساب `1`، کلید `hold018-cancel-20261111-h1`، مبلغ `0.03`، وضعیت `CANCELLED`، Event `18` با کلید `hold018-cancel-20261111-e1`.
- Hold `11`، حساب `1`، کلید `hold018-exp-20261111-h1`، مبلغ `0.03`، وضعیت `EXPIRED`، Event `19` با کلید `hold018-exp-20261111-e1`.
- کلیدهای `hold018-exp-20261111-e0` و `hold018-exp-20261111-e2` هیچ ردیفی ایجاد نکردند.

#### کنترل read-only

- `hold_count=11`، `event_count=19`، `legacy_events=13`، `versioned_events=6`.
- Hold `10`: `status=CANCELLED`، `remaining_amount=0.00`، `currently_blocked_amount=0.00`، `release_event_count=1`، `last_release_event_type=CANCELLATION_RELEASE`.
- Hold `11`: `status=EXPIRED`، `remaining_amount=0.00`، `currently_blocked_amount=0`، `release_event_count=1`، `last_release_event_type=EXPIRY_RELEASE`.
- Hold `8` بدون تغییر باقی ماند: `PARTIALLY_RELEASED`، باقی‌مانده `0.06`، `event_count=4`.
- `ledger_balance` حساب‌های `1` و `2` بدون تغییر (`1` و `0`)؛ مسدودی وجه روی دفتر کل اثر ندارد.

#### نتیجه

- نتیجه: مسیرهای Expiry/Cancellation از طریق API فعلی بدون نیاز به کدنویسی جدید موفق و با SQL فقط‌خواندنی تأیید شدند.
- آزمون SQL مستقیم بخش ۸ شرط پایان این مرحله نیست و به تصمیم کاربر خارج از دامنه آزمون API واگذار شده است. آزمون بار، مرزهای اضافه و رویه Restore/Rollback صرفاً آزموده‌نشده‌اند و شرط جدید پایان مرحله نیستند.
- سرویس جدید همچنان روی پورت `8080` در حال اجراست.

### 18.16 بستن مرحله Hold API — 2026-11-11

#### محدوده و فایل‌ها

- تغییر `docs/PROJECT_CONTEXT.md`
- تغییر `docs/PROJECT_HISTORY.md`
- تغییر `docs/opencode-reports/HOLD_018_COREBANKING_TEST_PLAN.md` (جمع‌بندی پایانی و رفع ابهام وضعیت بخش ۸)
- هیچ تغییر کد، Build، Migration، Schema، `CURRENT_SCHEMA.sql`، SQL جدید، آزمون جدید یا عملیات Git انجام نشد.

#### وضعیت نهایی

- Migration 018 اجرا شده است و `CURRENT_SCHEMA.sql` پس از آن از دیتابیس واقعی به‌روز و تطابق read-only آن بررسی شده است. چون پس از آن تغییر جدید Schema رخ نداده، فایل دوباره تولید نشد.
- نتایج واقعی API شامل Create/Replay/Conflict، Legacy Retry، هم‌زمانی، Cancellation و Expiry و داده‌های آزمایشی باقی‌مانده در بخش‌های 18.14 و 18.15 ثبت شده‌اند.
- آزمون SQL مستقیم بخش ۸ برنامه آزمون، شرط پایان این مرحله نیست و به تصمیم کاربر خارج از دامنه آزمون API واگذار شده است؛ اجرا نشده و موفق اعلام نمی‌شود.
- آزمون بار، مرزهای اضافه و رویه Restore/Rollback صرفاً آزموده‌نشده‌اند و شرط جدید پایان مرحله نیستند.

#### نتیجه

- کار ضروری دیگری برای پایان API مسدودی باقی نمانده است. مرحله Hold API در دامنه مصوب خود بسته است.

### 18.17 زیرمرحله 1A — Unit of Work و Transaction Slice در Deposit — 2026-11-11

#### محدوده و فایل‌ها

- ایجاد `src/infrastructure/unitofwork.h`
- ایجاد `src/infrastructure/unitofwork.cpp`
- بازنویسی `src/domain/transaction.h`
- بازنویسی `src/domain/transaction.cpp`
- بازنویسی `src/infrastructure/repository/itransactionrepository.h`
- بازنویسی `src/infrastructure/repository/transactionrepository.h`
- بازنویسی `src/infrastructure/repository/transactionrepository.cpp`
- ایجاد `src/application/transactionservice.h`
- ایجاد `src/application/transactionservice.cpp`
- تغییر `src/application/depositservice.cpp` فقط برای Transaction و Idempotency
- تغییر `CMakeLists.txt` فقط برای افزودن فایل‌های جدید
- به‌روزرسانی `docs/PROJECT_CONTEXT.md` و همین سند

انجام نشد: هیچ Migration، DDL/DML مستقیم، تغییر Schema یا `CURRENT_SCHEMA.sql`، تغییر Connection/Pool/Credential، تغییر Transfer/Hold/افتتاح/بستن حساب، Withdrawal، Reversal، تغییر قرارداد HTTP یا عملیات Git انجام نشد. SQL مربوط به Balance، Journal، TransactionEntry و LedgerBalance در Deposit بازنویسی نشد.

#### بررسی مصرف‌کنندگان پیش از بازنویسی

- `Transaction` و `ITransactionRepository` فقط در `TransactionRepository` قدیمی و فایل‌های خودشان استفاده می‌شدند.
- هیچ سرویس فعال، Controller یا `main.cpp` از این مدل/Repository استفاده نمی‌کرد.
- بنابراین بازنویسی آن‌ها نیازمند تغییر Transfer یا مسیرهای خارج از محدوده نبود.

#### تصمیم‌های اجرایی

- `UnitOfWork` مالک `begin/commit/rollback` است و به‌صورت RAII فقط Unit of Work فعال را Rollback می‌کند.
- شکست Commit به وضعیت `CommitOutcomeUnknown` منتقل می‌شود؛ Destructor در این حالت Rollback انجام نمی‌دهد و نتیجه به‌عنوان Rollback قطعی گزارش نمی‌شود.
- `TransactionService` و `TransactionRepository` هیچ Commit/Rollback مستقلی ندارند.
- چرخه داخلی Deposit: `INITIATED -> PROCESSING -> COMPLETED/REJECTED` در همان تراکنش دیتابیس.
- Idempotency Lookup پیش از اعتبارسنجی شرایط متغیر حساب انجام می‌شود.
- الگوریتم Fingerprint، Canonicalization، دامنه Idempotency و قرارداد HTTP فعلی Deposit دقیقاً حفظ شد.

#### Build

دستور اجراشده:

```bash
cmake --build /home/ahmad/projects/build-CoreBanking-Desktop-Debug -j2
```

نتیجه واقعی: موفق. تلاش اول به دلیل نبود Default Constructor در مدل `Transaction` خطای کامپایل داد؛ پس از اصلاح `transactionFromQuery` به `std::optional<Transaction>`، Build نهایی با `[100%] Built target CoreBanking` پایان یافت.

#### آزمون‌های API واقعی

سرور از باینری جدید روی `http://localhost:8080` اجرا شد. آزمون‌ها روی دیتابیس `corebanking` انجام شدند.

| سناریو | نتیجه واقعی |
|---|---|
| Deposit موفق، حساب `1`، مبلغ `0.01`، کلید `stage1a-dep-success-20261111-a1` | `201`، `transactionId=2`، `DEP-1794428505308-3415EF73` |
| Retry دقیق همان درخواست | `201`، همان `transactionId=2` و همان `transactionNumber` |
| همان کلید با مبلغ `0.02` | `422 IDEMPOTENCY_KEY_REUSED` |
| Retry کلید پیش از بازنویسی `deposit-main-20261026-a74c91` با Payload اصلی | `201`، همان `transactionId=1`، `DEP-1792961783964-C2534ABA` |
| همان کلید قدیمی با مبلغ `2` | `422 IDEMPOTENCY_KEY_REUSED` |
| Deposit به حساب `2` (CLOSED)، کلید `stage1a-dep-reject-20261111-a1` | `422 ACCOUNT_NOT_ACTIVE` |
| Retry همان درخواست ردشده | `422 ACCOUNT_NOT_ACTIVE` |
| همان کلید ردشده با مبلغ متفاوت | `422 IDEMPOTENCY_KEY_REUSED` |
| مبلغ `"0"`، کلید `stage1a-dep-invalid-20261111-a1` | `422 INVALID_AMOUNT` |
| درخواست بدون `idempotencyKey` | `400 INVALID_DEPOSIT_REQUEST` |

دو درخواست HTTP پشت‌سرهم/هم‌زمان‌شده با کلید `stage1a-dep-concurrent-20261111-a1`:

- هر دو `201` با همان `transactionId=4` و `DEP-1794428619566-4D11C33B` برگشتند.
- فقط یک ردیف Transaction با این کلید ایجاد شد.

محدودیت آزمون هم‌زمانی: سرور تک‌ریسمانی است و Connection مشترک دارد؛ بنابراین این نتیجه Replay منطقی همان کلید را نشان می‌دهد، نه اثبات هم‌پوشانی واقعی دو تراکنش دیتابیس.

#### کنترل SQL فقط‌خواندنی

- Transactionهای ایجادشده/موجود: `1` تا `4`.
- `transaction 2` و `4`: `COMPLETED`، هر کدام یک Journal با وضعیت `POSTED`، دو سطر، Debit=`0.01` و Credit=`0.01`.
- `transaction 3`: `REJECTED` با `result_code=ACCOUNT_NOT_ACTIVE`؛ بدون TransactionEntry و بدون Journal.
- برای کلید `stage1a-dep-invalid-20261111-a1` هیچ ردیفی ایجاد نشد.
- هیچ کلید Idempotency تکراری در `channel='API'` وجود ندارد.
- `account_balance` حساب `1`: `ledger_balance=1.02`، `available_balance=0.50`؛ Active Holds برابر `0.52`، بنابراین `1.02 - 0.52 = 0.50`.
- `account_balance` حساب `2` بدون تغییر: `ledger_balance=0`، `available_balance=0`.
- `ledger_account_balance` سرفصل `1`: `credit_total=1.02`، `balance=-1.02`؛ سرفصل `4`: `debit_total=1.02`، `balance=1.02`.
- تغییر `available_balance` ناشی از SQL فعلی Deposit است که در این مرحله بازنویسی نشد؛ مسئله Cache کهنه‌شونده همچنان برای مرحله Balance باقی است.

#### داده‌های آزمایشی باقی‌مانده

- Transaction `2`، حساب `1`، مبلغ `0.01`، کلید `stage1a-dep-success-20261111-a1`، وضعیت `COMPLETED`.
- Transaction `3`، حساب `2`، مبلغ `0.01`، کلید `stage1a-dep-reject-20261111-a1`، وضعیت `REJECTED`.
- Transaction `4`، حساب `1`، مبلغ `0.01`، کلید `stage1a-dep-concurrent-20261111-a1`، وضعیت `COMPLETED`.
- Transaction `1` و Journal `1` بدون تغییر باقی ماندند.

#### محدودیت‌ها و موارد باقی‌مانده

- Rollback میانی پس از چند نوشتن و پیش از Commit آزمون نشد؛ هیچ Fault Injection یا Test Hook جدیدی اضافه نشد.
- نتیجه نامعلوم Commit آزمون نشد. رفتار UnitOfWork برای این حالت در کد صریح است، اما شاهد اجرایی ندارد.
- آزمون Retry با شرایط متغیر حساب (مثلاً تغییر وضعیت حساب بین درخواست اول و Retry) اجرا نشد؛ ترتیب کد Lookup پیش از اعتبارسنجی حساب حفظ شده است، اما اثبات سناریوی متغیر نیازمند داده/محیط کنترل‌شده است.
- Transfer، Hold، افتتاح حساب و بستن حساب همچنان از مسیرهای قبلی استفاده می‌کنند.
- شکاف قفل قاعده مؤثر ناموجود برای `FOR SHARE` حل نشده و برای پیش از Balance Slice ثبت شده است.
- `available_balance` همچنان Cache کهنه‌شونده است؛ هیچ تصمیم مالی جدیدی در این مرحله بر آن بنا نشد.
- سرویس جدید در پایان مرحله روی پورت `8080` در حال اجرا باقی ماند.

### 18.18 پذیرش محدود زیرمرحله 1A — 2026-11-12

#### دامنه پذیرش

- 1A در دامنه محدود پذیرفته شد: UnitOfWork و مالکیت تراکنش در Deposit، TransactionService و قرارداد Repository، حفظ API/fingerprint/idempotency و Retry قدیمی، عدم تغییر SQL مالی و ترتیب Balance/Journal، و اصلاح محدود F1/F2 با گزینه 1.
- گزارش پذیرش: [1A_ACCEPTANCE_WITH_LIMITATIONS.md](opencode-reports/1A_ACCEPTANCE_WITH_LIMITATIONS.md).

#### شواهد

- آزمون‌های API قبلی 1A (2026-11-11) در بخش 18.17 همین سند خلاصه شده‌اند: Deposit موفق، Retry دقیق، تعارض کلید، Retry کلید قدیمی، رد حساب CLOSED، مبلغ نامعتبر، درخواست بدون کلید و دو درخواست پشت‌سرهم با کلید یکسان. این نتایج در نوبت پذیرش دوباره اجرا نشدند.
- Build پس از اصلاح F1/F2 در نوبت پیاده‌سازی موفق بود: `[100%] Built target CoreBanking`. در نوبت پذیرش، Build تکرار نشد.
- Harness هدفمند F1/F2 با UnitOfWork واقعی و FakeDriver کنترل‌شده (Qt 5.15.8) اجرا شد؛ سناریوهای A/B/C/D/E1/E2/E3 PASS و `TOTAL FAILURES: 0`:
  - A (commit ناموفق): begin=1 commit=1 rollback=0 close=1؛ open true→false.
  - B (rollback صریح ناموفق): begin=1 commit=0 rollback=1 close=1؛ open true→false.
  - C (rollback ناموفق در Destructor): begin=1 commit=0 rollback=1 close=1؛ open true→false.
  - D (BEGIN ناموفق): begin=1 commit=0 rollback=0 close=1؛ open true→false.
  - E1/E2/E3 (مسیرهای موفق): close=0 و open true→true.
- آزمون QSQLITE برای shared-close PASS: close روی یک کپی، `isOpen()` کپی دیگر را false کرد و Query روی آن شکست خورد.
- ثبت State از کدخوانی و رفتار متناظر از Harness تأیید شده است؛ دسترسی مستقیم به private انجام نشده است.
- گزارش‌های بازبینی/پیاده‌سازی/Harness در `/tmp` بودند و پیش از این سند، گزارش دائمی 1A در `docs/opencode-reports/` وجود نداشت.

#### محدودیت‌های پذیرش

- رفتار واقعی QPSQL/PostgreSQL در قطع ارتباط و Retry پس از Commit نامعلوم آزموده نشده است؛ Harness فقط منطق UnitOfWork و قرارداد Qt SQL را می‌سنجد.
- پس از شکست‌های مشخص‌شده، اتصال مشترک بسته می‌ماند و دسترسی دیتابیس تا restart متوقف می‌شود. restart نتیجه Commit قبلی را تعیین نمی‌کند؛ Retry باید با همان idempotency key باشد.
- مسیرهای legacy (Transfer/Hold/AccountOpening/AccountService و چند Repository) خارج از این اصلاح‌اند و ریسک مشترک اتصال دارند.
- مدیریت مرکزی اتصال/recovery (گزینه 2) مرحله مستقل آینده است و اجرا نشد.
- پذیرش محدود 1A معادل آمادگی کامل برای بهره‌برداری بانکی نیست. 1B و Balance Slice شروع نشده‌اند؛ شکاف هم‌زمانی قواعد مؤثر و نبود Override باید پیش از Balance Slice تعیین تکلیف شود.

### 18.19 بازآرایی مستندات — 2026-11-12

### دامنه و فایل‌ها

- تغییر `docs/PROJECT_CONTEXT.md` برای تبدیل آن به مرجع عملی وضعیت و قواعد جاری.
- تغییر همین سند فقط برای افزودن این ورود تاریخی و حفظ سوابق قبلی.
- ایجاد گزارش‌های دائمی زیر `docs/opencode-reports/`:
  - `1A_CODE_REVIEW.md`
  - `1A_F1_F2_IMPLEMENTATION.md`
  - `1A_F1_F2_HARNESS_EVIDENCE.md`
  - `DOCUMENTATION_REORGANIZATION.md`
- هیچ فایل کد، CMake، Schema، Migration، تنظیم اتصال یا Credential تغییر نکرد. Build، HTTP، SQL، Fault Injection و restart اجرا نشد. Git فقط read-only بررسی شد و stage/commit/branch انجام نشد.

### تغییر ساختار Context

- یک «راهنمای سریع عامل» در ابتدای Context اضافه شد: وضعیت جاری 1A/1B/Balance Slice، سیاست fail-closed، ابهام Commit و Retry با همان idempotency key، ریسک legacy، هشدار `available_balance` کهنه و نقاط توقف نیازمند تأیید.
- یک خلاصه «معماری جاری» اضافه شد: لایه‌ها، Connection مشترک و مالکیت آن، مالکیت تراکنش در 1A، Idempotency و ثبت مالی.
- شرح‌های طولانی اجرای گذشته Hold که در Context تکرار شده بودند، با خلاصه قواعد جاری و ارجاع به `PROJECT_HISTORY.md` بخش‌های 18.7 تا 18.16 و گزارش‌های Hold جایگزین شدند.
- جزئیات تاریخی 1A در Context خلاصه شد و به بخش‌های 18.17 و 18.18 همین سند و گزارش‌های `1A_*` ارجاع داده شد.
- شماره بخش‌های اصلی 1 تا 20 حفظ شد. بخش‌های جدید ابتدای Context بدون شماره هستند تا ارجاعات موجود شکسته نشوند.

### حفظ شواهد و انتقال به گزارش‌های دائمی

- اجرای اولیه 1A و آزمون‌های API تاریخ 2026-11-11 از قبل در بخش 18.17 همین سند نگهداری می‌شوند و دوباره اجرا نشدند.
- گزارش بازبینی کد از `/tmp/core-banking-1a-review.md` به `docs/opencode-reports/1A_CODE_REVIEW.md` منتقل شد؛ متن اصلی حفظ شد و به‌عنوان شاهد تاریخی، نه اجرای جدید، علامت‌گذاری شد.
- گزارش پیاده‌سازی F1/F2 از `/tmp/core-banking-1a-f1-f2-implementation.md` به `docs/opencode-reports/1A_F1_F2_IMPLEMENTATION.md` منتقل شد.
- گزارش Harness و خروجی خام `/tmp/core-banking-f1-f2-test/run.log` در `docs/opencode-reports/1A_F1_F2_HARNESS_EVIDENCE.md` نگهداری شد.
- فایل حجیم `/tmp/core-banking-1a-review-code.txt` (شامل متن کامل کد و diff) کپی دائمی نشد؛ محتوای آن با کد جاری و گزارش بازبینی هم‌پوشانی دارد و به‌عنوان منبع موقت در گزارش بازآرایی ثبت شد.
- طرح `/tmp/core-banking-1a-failure-handling-plan.md` کپی دائمی نشد چون یک سند طراحی پیش از پیاده‌سازی است و گزارش پیاده‌سازی F1/F2 تصمیم اجراشده را ثبت می‌کند.
- پاسخ `/tmp/core-banking-1a-acceptance-response.md` کپی نشد چون با گزارش دائمی `1A_ACCEPTANCE_WITH_LIMITATIONS.md` و بخش 18.18 همین سند هم‌پوشانی دارد.
- هیچ اطلاعات حساسی در منابع منتقل‌شده یافت نشد؛ بنابراین موردی برای `[REDACTED]` وجود نداشت.

### تناقض‌ها و لینک‌ها

- تناقض مستندی درباره وضعیت جاری یافت نشد: 1A پذیرفته‌شده محدود، 1B شروع‌نشده و Balance Slice شروع‌نشده در Context و History هم‌راستا هستند.
- یک ابهام مستنداتی درباره جدول انتقال Transaction رفع شد: مسیر Deposit فقط `INITIATED -> PROCESSING -> COMPLETED/REJECTED` را استفاده می‌کند، اما مدل Domain جدول انتقال بخش 10 (شامل `INITIATED -> CANCELLED`) را حفظ می‌کند. این تفکیک در Context بخش 18.5 ثبت شد و رفتار جدیدی ایجاد نکرد.
- لینک Context به گزارش پذیرش و گزارش‌های `1A_*` و لینک History به گزارش پذیرش بررسی شدند و مسیر نسبی آن‌ها معتبر است.
- ارجاعات به بخش‌های 18.7 تا 18.18 و بخش‌های 16.1، 16.4 و 3 History حفظ شدند.

### محدودیت‌ها

- گزارش دائمی مستقل برای «اجرای اولیه 1A» وجود نداشت؛ شاهد اصلی همان بخش 18.17 History است.
- خروجی خام کامل HTTP آزمون‌های 2026-11-11 در مخزن موجود نیست و بازسازی نشد.
- رفتار واقعی QPSQL/PostgreSQL در قطع ارتباط و Retry پس از Commit نامعلوم همچنان اثبات‌نشده است.
- هیچ تصمیم معماری یا رفتاری جدیدی در این بازآرایی ایجاد نشد.

### 18.20 زیرمرحله 1A.1 — انتقال قرارداد Transaction/UoW — 2026-11-12

#### محدوده و فایل‌ها

- ایجاد `src/application/contracts/operationerror.h`
- ایجاد `src/application/contracts/itransactionrepository.h`
- ایجاد `src/application/contracts/itransactionunitofwork.h`
- حذف `src/infrastructure/repository/itransactionrepository.h` (منتقل‌شده به Application)
- تغییر `src/application/transactionservice.h`/`.cpp`
- تغییر `src/application/depositservice.h`/`.cpp`
- تغییر `src/infrastructure/repository/transactionrepository.h`/`.cpp`
- تغییر `src/infrastructure/unitofwork.h`/`.cpp`
- تغییر `src/main.cpp`
- تغییر `CMakeLists.txt` فقط برای مسیر قراردادهای جدید و حذف مسیر قدیمی

انجام نشد: هیچ Schema، Migration، DDL/DML، داده، HTTP، SQL روی دیتابیس واقعی، Integration/Concurrency واقعی، Fault Injection واقعی، restart، نصب ابزار یا عملیات Git انجام نشد. Balance/Journal SQL و `QSqlDatabase` تزریق‌شده در Deposit به‌صورت انتقالی باقی ماندند.

#### تغییرات

- `ITransactionRepository` و `TransactionLookupResult` در `src/application/contracts/` قرار گرفتند؛ `TransactionService` فقط به این قرارداد Application وابسته است.
- `ITransactionUnitOfWork` و `ITransactionUnitOfWorkFactory` در Application تعریف شدند؛ `UnitOfWork` و `UnitOfWorkFactory` در Infrastructure پیاده‌سازی شدند.
- `UnitOfWork` اکنون `transactions()` را برمی‌گرداند و `database()` از API عمومی آن حذف شد. state machine و رفتار F1/F2 بدون تغییر منطقی حفظ شد.
- `DepositService` در هر فراخوانی یک UoW مستقل از factory می‌سازد؛ دیگر `UnitOfWork` یا `TransactionRepository` concrete نمی‌سازد. `TransactionService` با repository همان scope ساخته می‌شود.
- SQL `transaction_entry` با همان INSERT، همان پارامترها و همان جای ترتیب قبلی به `ITransactionRepository::appendDestinationEntry` منتقل شد.
- خطاهای Transaction/UoW با `OperationError` امن منتقل می‌شوند؛ کدهای API (`TRANSACTION_START_FAILED`، `DATABASE_COMMIT_FAILED`، `DATABASE_ROLLBACK_FAILED`، `TRANSACTION_ENTRY_CREATE_FAILED`، `IDEMPOTENCY_*`) حفظ شدند و متن خام SQL از این قراردادها حذف شد.
- `main.cpp` به‌عنوان Composition Root همان `QSqlDatabase` را به `UnitOfWorkFactory` و `DepositService` می‌دهد تا scope و SQLهای انتقالی Balance/Journal از یک Connection/تراکنش استفاده کنند.

#### Build

```bash
cmake --build /home/ahmad/projects/build-CoreBanking-Desktop-Debug -j2
```

نتیجه واقعی: موفق. CMake به‌دلیل تغییر فهرست فایل‌ها یک بار خودکار Reconfigure شد و سپس:

```text
[  1%] Building CXX object CMakeFiles/CoreBanking.dir/src/application/depositservice.cpp.o
[  4%] Building CXX object CMakeFiles/CoreBanking.dir/src/infrastructure/unitofwork.cpp.o
[ 12%] Linking CXX executable CoreBanking
[100%] Built target CoreBanking
```

#### آزمون Harness (بدون دیتابیس واقعی)

Harness قبلی F1/F2 با FakeDriver و UnitOfWork واقعی برای APIهای جدید سازگار شد و اجرا شد. نتیجه: `TOTAL FAILURES: 0` و `EXIT_CODE=0`.

| سناریو | نتیجه | begin | commit | rollback | close | openBefore | openAfter |
|---|---|---|---|---|---|---|---|
| A: commit ناموفق | PASS | 1 | 1 | 0 | 1 | true | false |
| B: rollback صریح ناموفق | PASS | 1 | 0 | 1 | 1 | true | false |
| C: rollback ناموفق در Destructor | PASS | 1 | 0 | 1 | 1 | true | false |
| D: BEGIN ناموفق | PASS | 1 | 0 | 0 | 1 | true | false |
| E1: commit موفق | PASS | 1 | 1 | 0 | 0 | true | true |
| E2: rollback صریح موفق | PASS | 1 | 0 | 1 | 0 | true | true |
| E3: rollback خودکار موفق | PASS | 1 | 0 | 1 | 0 | true | true |

آزمون QSQLITE برای shared-close نیز PASS بود: close روی یک کپی، `isOpen()` کپی دیگر را false کرد و Query روی آن شکست خورد.

#### حفظ رفتار

- API، fingerprint، canonicalization، replay، conflict و retry کلیدهای قدیمی تغییر نکردند.
- SQL و ترتیب Balance/Journal تغییر نکردند.
- commit ناموفق همچنان `CommitOutcomeUnknown` است و هیچ rollback خودکاری پس از آن انجام نمی‌شود.
- شکست rollback و fail-closed فعلی حفظ شدند.
- هیچ اتصال فیزیکی جدید، reconnect، pool یا recovery مرکزی اضافه نشد.

#### بدهی انتقالی و محدودیت‌ها

- `DepositService` هنوز `QSqlDatabase` تزریق‌شده و SQLهای Balance/Journal را تا 1C نگه می‌دارد؛ تکمیل معماری Deposit ادعا نمی‌شود.
- `Balances()`/`Journals()` یا stub مراحل بعد اضافه نشد.
- آزمون HTTP، SQL واقعی، Integration/Concurrency و Fault Injection واقعی اجرا نشد.
- پیام‌های خطای داخلی Transaction/UoW از متن خام دیتابیس به پیام ثابت/ایمن تغییر کردند؛ کدهای API حفظ شدند.
- `UnitOfWork` همچنان با Connection مشترک کار می‌کند؛ هم‌زمانی واقعی با اتصال‌های مستقل همچنان آزموده‌نشده است.

### 18.21 زیرمرحله 1B.1 — استخراج ساختاری Balance از Deposit — 2026-11-13

#### محدوده و فایل‌ها

- ایجاد `src/application/contracts/ibalancerepository.h`
- ایجاد `src/infrastructure/repository/balancerepository.h`
- ایجاد `src/infrastructure/repository/balancerepository.cpp`
- ایجاد `tests/balance_repository_unitofwork_test.cpp`
- تغییر `src/application/contracts/itransactionunitofwork.h`
- تغییر `src/infrastructure/unitofwork.h`/`.cpp`
- تغییر `src/application/depositservice.h`/`.cpp`
- تغییر `CMakeLists.txt` برای افزودن قرارداد و Repository جدید
- تغییر `docs/PROJECT_CONTEXT.md` و همین سند

انجام نشد: هیچ Schema، Migration، DDL/DML، تغییر داده، HTTP، SQL روی PostgreSQL واقعی، Integration/Concurrency واقعی، Fault Injection واقعی، restart، نصب ابزار یا عملیات Git انجام نشد. Journal، Transfer، HoldService و مسیرهای نوشتن Hold تغییر نکردند.

#### تغییرات

- `IBalanceRepository` با سه عملیات موردنیاز واقعی Deposit تعریف شد:
  - قفل ردیف `account_balance`
  - خواندن Snapshot قفل‌شده ورودی‌های محاسبه موجودی
  - اعمال افزایش واریز روی `account_balance`
- قرارداد از `OperationError` امن استفاده می‌کند و هیچ `QSqlDatabase`، `QSqlQuery`، SQL یا متن خام خطای دیتابیس را منتشر نمی‌کند.
- `BalanceRepository` در Infrastructure پیاده‌سازی شد. SQL، bindها، ترتیب Queryها، `FOR UPDATE`، `FOR UPDATE OF a, b`، `CURRENT_TIMESTAMP`/`CURRENT_DATE`، تبدیل `NUMERIC` به رشته و فرمول فعلی `available_balance` دقیقاً حفظ شدند.
- `balances()` به `ITransactionUnitOfWork` اضافه شد. `UnitOfWork` همان `QSqlDatabase` خود را به `BalanceRepository` می‌دهد؛ Connection یا تراکنش مستقل ساخته نشد.
- `DepositService` قفل Balance، خواندن ورودی‌های محاسبه و UPDATE موجودی را از `IBalanceRepository` انجام می‌دهد. منطق تصمیم‌گیری و اعتبارسنجی Use Case در Deposit باقی ماند.
- قفل Account، قفل Hold، SQLهای Journal/Ledger/TransactionEntry و `QSqlDatabase` انتقالی در Deposit باقی ماندند. ترتیب کلی Account Lock → Balance Lock → Hold Lock → Snapshot → ... حفظ شد.
- `available_balance` همچنان همان Cache فعلی است و جایگزین منبع محاسبه نشد.

#### تغییر پیام‌های خطا

کدهای API تغییر نکردند، اما متن خطای این سه مسیر Balance از `QSqlError::text()` خام به پیام امن ثابت تغییر کرد:

| کد API | متن قبلی | متن فعلی |
|---|---|---|
| `ACCOUNT_BALANCE_LOCK_FAILED` | متن خام درایور/دیتابیس | `Account balance row lock failed` |
| `ACCOUNT_LOCK_OR_READ_FAILED` | متن خام درایور/دیتابیس | `Account balance state could not be loaded` |
| `ACCOUNT_BALANCE_UPDATE_FAILED` | متن خام درایور/دیتابیس | `Account balance update failed` |

#### حفظ SQL

مقایسه خودکار رشته‌های SQL با نسخه پیش از تغییر انجام شد و نتیجه برای هر سه بخش `True` بود:

- Snapshot: طول ۲۴۴۷ کاراکتر، یکسان.
- قفل `account_balance`: طول ۸۰ کاراکتر، یکسان.
- `UPDATE account_balance`: طول ۲۹۶ کاراکتر، یکسان.

فایل مقایسه دائمی ایجاد نشد؛ این بررسی بخشی از شواهد همین مرحله است.

#### Build

```bash
cmake --build /home/ahmad/projects/build-CoreBanking-Desktop-Debug -j2
```

نتیجه واقعی: موفق. CMake به‌دلیل تغییر فهرست فایل‌ها یک بار خودکار Reconfigure شد:

```text
-- Configuring done
-- Generating done
[  1%] Building CXX object CMakeFiles/CoreBanking.dir/src/application/depositservice.cpp.o
[  2%] Building CXX object CMakeFiles/CoreBanking.dir/src/main.cpp.o
[  4%] Building CXX object CMakeFiles/CoreBanking.dir/src/infrastructure/repository/balancerepository.cpp.o
[  5%] Building CXX object CMakeFiles/CoreBanking.dir/src/infrastructure/unitofwork.cpp.o
[  6%] Building CXX object CMakeFiles/CoreBanking.dir/src/web/httpserver.cpp.o
[  8%] Building CXX object CMakeFiles/CoreBanking.dir/src/web/httprouter.cpp.o
[  9%] Building CXX object CMakeFiles/CoreBanking.dir/src/web/depositcontroller.cpp.o
[ 10%] Linking CXX executable CoreBanking
[100%] Built target CoreBanking
```

#### آزمون هدفمند بدون PostgreSQL

```bash
g++ -std=c++17 -fPIC -I. tests/balance_repository_unitofwork_test.cpp \
  src/infrastructure/unitofwork.cpp \
  src/infrastructure/repository/balancerepository.cpp \
  src/infrastructure/repository/transactionrepository.cpp \
  src/domain/transaction.cpp \
  $(pkg-config --cflags --libs Qt5Core Qt5Sql) \
  -o /tmp/balance_repository_unitofwork_test

/tmp/balance_repository_unitofwork_test
```

خروجی واقعی:

```text
QSqlQuery::prepare: database not open
QSqlQuery::prepare: database not open
All balance repository and unit-of-work tests passed
```

دو هشدار `database not open` مربوط به آزمون عمدی اتصال بسته برای بررسی پیام امن است؛ assertionها موفق بودند.

پوشش آزمون:

- `UnitOfWorkFactory`/`UnitOfWork` واقعی با `QSQLITE` حافظه‌ای.
- `balances()` از همان scope و همان Connection استفاده می‌کند.
- اعمال افزایش واریز داخل تراکنش، خواندن مقدار، و بازگشت مقدار پس از `rollback`.
- اعمال دوم و `commit`، سپس خواندن مقدار پایدارشده.
- Account ناموجود: شکست امن `Account balance update failed` بدون نشت نام جدول یا SQL.
- اتصال بسته: قفل و Snapshot با پیام‌های امن ثابت شکست می‌خورند و متن خام `not open` نشت نمی‌کند.

این آزمون جایگزین آزمون PostgreSQL نیست. رفتار `FOR UPDATE`/`FOR UPDATE OF`، `NUMERIC` واقعی PostgreSQL، قواعد مؤثر Override/Product و هم‌زمانی واقعی آزموده نشدند.

#### داده‌های آزمایشی

هیچ داده‌ای در دیتابیس `corebanking` ایجاد یا تغییر نکرد. آزمون فقط از دیتابیس حافظه‌ای `QSQLITE` استفاده کرد و هیچ شناسه کسب‌وکاری تولید نشد.

#### بدهی و محدودیت‌های باقی‌مانده

- Journal، Ledger Balance، TransactionEntry و `QSqlDatabase` انتقالی هنوز در `DepositService` هستند.
- شکاف هم‌زمانی قواعد مؤثر و نبود Override حل نشده و برای Balance Slice باز است.
- زمان مرجع و روش محاسبه دقیق Domain، انتخاب `CURRENT_TIMESTAMP`/`CURRENT_DATE` و معنای `available_balance` تغییر نکرده و تکمیل نشده‌اند.
- `available_balance` همچنان Cache کهنه‌شونده است.
- HoldService و مسیرهای نوشتن Hold تغییر نکردند.
- آزمون HTTP، PostgreSQL واقعی، Integration/Concurrency واقعی و Fault Injection واقعی اجرا نشد.
- این مرحله تکمیل 1B، رفع race یا تکمیل معماری Deposit نیست.

### 18.22 زیرمرحله 1C.1 — استخراج ساختاری Journal/Ledger از Deposit — 2026-11-13

#### محدوده و فایل‌ها

- ایجاد `src/application/contracts/ijournalrepository.h`
- حذف `src/infrastructure/repository/ijournalrepository.h` (قرارداد به Application منتقل شد)
- تغییر `src/infrastructure/repository/journalrepository.h`/`.cpp` (پیاده‌سازی قرارداد جدید Application)
- ایجاد `tests/journal_repository_unitofwork_test.cpp`
- تغییر `src/application/contracts/itransactionunitofwork.h`
- تغییر `src/infrastructure/unitofwork.h`/`.cpp`
- تغییر `src/application/depositservice.h`/`.cpp`
- تغییر `CMakeLists.txt` برای مسیر قرارداد جدید و حذف مسیر قدیمی
- تغییر `docs/PROJECT_CONTEXT.md` و همین سند

انجام نشد: هیچ Schema، Migration، DDL/DML، تغییر داده، HTTP، SQL روی PostgreSQL واقعی، Integration/Concurrency واقعی، Fault Injection واقعی، restart، نصب ابزار یا عملیات Git انجام نشد. Balance، Transfer، HoldService و مسیرهای نوشتن Hold تغییر نکردند.

#### تغییرات

- `IJournalRepository` در Application با عملیات واقعی Deposit تعریف شد:
  - lookup سرفصل تسویه با `FOR SHARE`
  - مقداردهی اولیه `ledger_account_balance`
  - قفل ردیف‌های `ledger_account_balance`
  - ایجاد Journal پیش‌نویس
  - درج دو سطر Journal واریز
  - خواندن تعداد و توازن سطرها
  - به‌روزرسانی تجمعی Ledger
  - posting مشروط Journal
- قرارداد از `OperationError` امن استفاده می‌کند و هیچ `QSqlDatabase`، `QSqlQuery`، SQL یا متن خام خطای دیتابیس را منتشر نمی‌کند.
- `JournalRepository` موجود Infrastructure برای پیاده‌سازی قرارداد جدید استفاده شد. متدهای CRUD عمومی قبلی آن هیچ مصرف‌کننده‌ای نداشتند و با عملیات واقعی Deposit جایگزین شدند؛ رفتار آن‌ها در مسیر فعال پروژه استفاده نمی‌شد.
- `journals()` به `ITransactionUnitOfWork` اضافه شد. `UnitOfWork` همان `QSqlDatabase` خود را به `JournalRepository` می‌دهد؛ Connection یا تراکنش مستقل ساخته نشد.
- `DepositService` Journal/Ledger SQL را از `IJournalRepository` انجام می‌دهد. تصمیم‌ها و اعتبارسنجی‌های Use Case در Deposit باقی ماندند.
- ترتیب کلی حفظ شد: Transaction create → Account/Balance/Hold locks → Snapshot → Settlement lookup → Ledger init/lock → TransactionEntry → Journal create/entries/check → Balance update → Ledger update → Journal post → Transaction complete.
- `QSqlDatabase` انتقالی در Deposit حذف نشد، چون سه SQL دیگر باقی‌اند: Account currency lookup، Account row lock و Hold row lock.

#### SQLهای باقی‌مانده در Deposit

- `SELECT currency_id FROM account WHERE id = :id`
- `SELECT id FROM account WHERE id = :account_id FOR UPDATE`
- `SELECT id FROM account_hold WHERE account_id = :account_id ORDER BY id FOR UPDATE`

این SQLها عمداً پنهان یا به Repository نامرتبط منتقل نشدند.

#### حفظ SQL و bindها

مقایسه خودکار SQL و ترتیب bindها با نسخه پیش از تغییر انجام شد. نتیجه برای هر هشت بخش `sql=True` و `bind_order=True` بود:

| بخش | طول SQL | bindها |
|---|---|---|
| Settlement ledger lookup | ۱۶۹ | `:code`, `:currency_id` |
| Ledger balance init | ۳۶۱ | `:customer_ledger`, `:settlement_ledger` |
| Ledger balance lock | ۱۹۰ | `:customer_ledger`, `:settlement_ledger` |
| Journal create | ۱۷۴ | `:transaction_id`, `:description` |
| Journal entries | ۳۵۲ | `:journal_id`, `:settlement_ledger`, `:customer_ledger`, `:currency_id`, `:debit_amount`, `:credit_amount`, `:account_id`, `:cash_description`, `:customer_description` |
| Journal balance read | ۱۴۵ | `:journal_id` |
| Ledger update | ۹۷۷ | `:settlement_ledger`, `:customer_ledger`, `:cash_debit`, `:customer_credit` |
| Journal post | ۴۰۲ | `:journal_id` |

فایل مقایسه دائمی ایجاد نشد؛ این بررسی بخشی از شواهد همین مرحله است.

#### تغییر پیام‌های خطا

کدهای API و شاخه‌های کنترل حفظ شدند. متن خام جایگزین‌شده:

| کد API | متن قبلی | متن فعلی |
|---|---|---|
| `SETTLEMENT_LEDGER_LOOKUP_FAILED` | متن خام `QSqlError::text()` | `Settlement ledger lookup failed` |
| `LEDGER_BALANCE_INIT_FAILED` | متن خام `QSqlError::text()` | `Ledger balance initialization failed` |
| `LEDGER_BALANCE_LOCK_FAILED` | متن خام `QSqlError::text()` | `Ledger balance rows could not be locked` |
| `LEDGER_BALANCE_LOCK_FAILED` (تعداد ناکافی) | `Could not lock all ledger balance rows` | بدون تغییر |
| `JOURNAL_CREATE_FAILED` | متن خام `QSqlError::text()` | `Journal could not be created` |
| `JOURNAL_ENTRY_CREATE_FAILED` | متن خام `QSqlError::text()` | `Journal entries could not be created` |
| `JOURNAL_BALANCE_CHECK_FAILED` | متن خام `QSqlError::text()` | `Journal balance check failed` |
| `JOURNAL_NOT_BALANCED` | `Journal debit and credit totals do not match` | بدون تغییر |
| `LEDGER_BALANCE_PREPARE_FAILED` | متن خام `QSqlError::text()` | `Ledger balance update could not be prepared` |
| `LEDGER_BALANCE_UPDATE_FAILED` | متن خام `QSqlError::text()` | `Ledger balance update failed` |
| `JOURNAL_POST_FAILED` (خطای اجرا) | متن خام `QSqlError::text()` | `Journal could not be posted` |
| `JOURNAL_POST_FAILED` (رد شدن) | متن خام یا fallback | `Journal is unbalanced or could not be posted` |

#### Build

```bash
cmake --build /home/ahmad/projects/build-CoreBanking-Desktop-Debug -j2
```

نتیجه واقعی: موفق.

```text
-- Configuring done
-- Generating done
[  1%] Building CXX object CMakeFiles/CoreBanking.dir/src/application/depositservice.cpp.o
[  2%] Building CXX object CMakeFiles/CoreBanking.dir/src/main.cpp.o
[  4%] Building CXX object CMakeFiles/CoreBanking.dir/src/infrastructure/repository/journalrepository.cpp.o
[  5%] Building CXX object CMakeFiles/CoreBanking.dir/src/infrastructure/unitofwork.cpp.o
[  6%] Building CXX object CMakeFiles/CoreBanking.dir/src/web/httpserver.cpp.o
[  8%] Building CXX object CMakeFiles/CoreBanking.dir/src/web/httprouter.cpp.o
[  9%] Building CXX object CMakeFiles/CoreBanking.dir/src/web/depositcontroller.cpp.o
[ 10%] Linking CXX executable CoreBanking
[100%] Built target CoreBanking
```

CMake به‌دلیل تغییر فهرست فایل‌ها یک بار خودکار Reconfigure شد. دستور `cmake -S` جداگانه اجرا نشد.

#### آزمون هدفمند بدون PostgreSQL

```bash
g++ -std=c++17 -fPIC -I. tests/journal_repository_unitofwork_test.cpp \
  src/infrastructure/unitofwork.cpp \
  src/infrastructure/repository/journalrepository.cpp \
  src/infrastructure/repository/balancerepository.cpp \
  src/infrastructure/repository/transactionrepository.cpp \
  src/domain/transaction.cpp \
  $(pkg-config --cflags --libs Qt5Core Qt5Sql) \
  -o /tmp/journal_repository_unitofwork_test

/tmp/journal_repository_unitofwork_test
```

خروجی واقعی:

```text
QSqlQuery::prepare: database not open
QSqlQuery::prepare: database not open
QSqlQuery::prepare: database not open
QSqlQuery::prepare: database not open
QSqlQuery::prepare: database not open
QSqlQuery::prepare: database not open
QSqlQuery::prepare: database not open
QSqlQuery::prepare: database not open
All journal repository and unit-of-work tests passed
```

هشدارهای `database not open` مربوط به آزمون عمدی اتصال بسته برای بررسی پیام امن هستند؛ assertionها موفق بودند.

#### پوشش و محدودیت آزمون

- `UnitOfWorkFactory`/`UnitOfWork` واقعی با `QSQLITE` حافظه‌ای.
- `journals()` از همان scope و Connection است و از `transactions()`/`balances()` جداست.
- ایجاد Journal پیش‌نویس، درج دو سطر، خواندن تعداد/توازن و rollback بدون باقی‌ماندن ردیف.
- ایجاد و commit دومین Journal و دو سطر آن.
- اتصال بسته و بررسی پیام‌های امن برای lookup، init، lock، create، entries، balance read، ledger update و post.
- موفقیت `postIfBalanced` و موفقیت `ensureLedgerBalanceRows`/`applyLedgerDeltas` روی `QSQLITE` اجرا نشد، چون SQL آن‌ها PostgreSQL-specific است (`UPDATE ... alias`، `unnest(ARRAY[...])`، CTE/ON CONFLICT). فقط مسیرهای خطای امن آن‌ها آزموده شد.
- آزمون PostgreSQL واقعی، HTTP، Integration/Concurrency واقعی و Fault Injection واقعی اجرا نشد. `QSQLITE` اثبات سازگاری PostgreSQL نیست.

#### داده‌ها

هیچ داده‌ای در دیتابیس `corebanking` ایجاد یا تغییر نکرد و هیچ شناسه کسب‌وکاری تولید نشد. آزمون فقط از دیتابیس حافظه‌ای `QSQLITE` استفاده کرد.

#### بدهی و محدودیت‌های باقی‌مانده

- Account currency lookup، Account row lock و Hold row lock همچنان در `DepositService` و روی `QSqlDatabase` انتقالی هستند.
- Journal invariants جدید، بازطراحی قواعد Journal و رفع race قواعد مؤثر Balance انجام نشد.
- زمان مرجع، isolation، advisory locks و روش محاسبات پولی تغییر نکردند.
- Transfer، HoldService و مسیرهای نوشتن Hold تغییر نکردند.
- آزمون PostgreSQL واقعی، HTTP، Integration/Concurrency واقعی و Fault Injection واقعی اجرا نشد.
- این مرحله تکمیل کل 1B/1C، رفع race یا آمادگی عملیاتی بانکی نیست.

### 18.23 زیرمرحله 1C.2 — بسته نهایی استخراج persistence از Deposit — 2026-11-13

#### محدوده و فایل‌ها

- ایجاد `src/application/contracts/iaccountstaterepository.h`
- ایجاد `src/application/contracts/iholdrepository.h`
- ایجاد `src/infrastructure/repository/accountstaterepository.h`/`.cpp`
- ایجاد `src/infrastructure/repository/holdrepository.h`/`.cpp`
- ایجاد `tests/deposit_orchestration_test.cpp`
- ایجاد `tests/account_hold_persistence_test.cpp`
- تغییر `src/application/contracts/itransactionunitofwork.h`
- تغییر `src/infrastructure/unitofwork.h`/`.cpp`
- تغییر `src/application/depositservice.h`/`.cpp`
- تغییر `src/main.cpp` برای wiring جدید Composition Root
- تغییر `CMakeLists.txt` برای قراردادها و Repositoryهای جدید
- تغییر `docs/PROJECT_CONTEXT.md` و همین سند

انجام نشد: هیچ Schema، Migration، DDL/DML، تغییر داده، HTTP، SQL روی PostgreSQL واقعی، Integration/Concurrency واقعی، Fault Injection واقعی، restart، نصب ابزار یا عملیات Git انجام نشد.

#### تغییرات

- Account currency lookup و Account row lock در قرارداد `IAccountStateRepository` Application و پیاده‌سازی `AccountStateRepository` Infrastructure قرار گرفتند.
- Hold row lock در قرارداد `IHoldRepository` Application و پیاده‌سازی `HoldRepository` Infrastructure قرار گرفت.
- `accounts()` و `holds()` به `ITransactionUnitOfWork` اضافه شدند. `UnitOfWork` هر دو Repository را با همان `QSqlDatabase` و همان scope می‌سازد؛ Connection یا transaction مستقل اضافه نشد.
- `DepositService` تمام persistence را از قراردادهای Application و UoW انجام می‌دهد. SQL اجرایی، `QSqlDatabase`، `QSqlQuery`، `QSqlError` و include مستقیم Infrastructure از آن حذف شدند.
- برای حفظ `DATABASE_UNAVAILABLE` و ترتیب کنترل قبلی، `ITransactionUnitOfWorkFactory::isConnectionAvailable()` اضافه شد. این متد فقط وضعیت Connection مشترک را گزارش می‌کند و در Deposit وابستگی Qt SQL ایجاد نمی‌کند.
- `main.cpp` فقط factory و کد سرفصل تسویه را به `DepositService` می‌دهد؛ `QSqlDatabase` دیگر به constructor آن پاس نمی‌شود.
- ترتیب کامل Account/Balance/Hold lock و تمام مراحل Transaction/Balance/Journal حفظ شد. طول عمر قفل‌ها تا پایان همان UoW/تراکنش تغییر نکرد.
- HoldService و مسیرهای نویسنده Hold تغییر نکردند.

#### حفظ SQL و bindها

سه SQL منتقل‌شده با نسخه قبل مقایسه شدند:

| بخش | SQL | bind | طول |
|---|---|---|---|
| Account currency lookup | یکسان | `:id` | ۴۶ |
| Account row lock | یکسان | `:account_id` | ۵۶ |
| Hold row lock | یکسان | `:account_id` | ۸۱ |

ترتیب فراخوانی و ترتیب قفل‌ها نیز در آزمون orchestration بررسی شد: Account lock → Balance lock → Hold lock و سپس Snapshot و ادامه Journal/Balance.

#### تغییر پیام‌های خطا

کدهای API و شاخه‌های کنترل حفظ شدند. متن خام جایگزین‌شده:

| کد API | متن قبلی | متن فعلی |
|---|---|---|
| `ACCOUNT_LOOKUP_FAILED` | متن خام `QSqlError::text()` | `Account currency lookup failed` |
| `ACCOUNT_LOCK_FAILED` | متن خام `QSqlError::text()` | `Account row lock failed` |
| `HOLD_LOCK_FAILED` | متن خام `QSqlError::text()` | `Account hold rows could not be locked` |

وضعیت «ردیف پیدا نشد» در Account currency lookup با `Found`/`NotFound`/`Failed` از خطای persistence جدا ماند و مسیر `ACCOUNT_NOT_FOUND` بدون تغییر حفظ شد.

#### Build

```bash
cmake --build /home/ahmad/projects/build-CoreBanking-Desktop-Debug -j2
```

نتیجه واقعی: موفق.

```text
-- Configuring done
-- Generating done
[  1%] Building CXX object CMakeFiles/CoreBanking.dir/src/application/depositservice.cpp.o
[  2%] Building CXX object CMakeFiles/CoreBanking.dir/src/main.cpp.o
[  4%] Building CXX object CMakeFiles/CoreBanking.dir/src/infrastructure/repository/accountstaterepository.cpp.o
[  5%] Building CXX object CMakeFiles/CoreBanking.dir/src/infrastructure/repository/holdrepository.cpp.o
[  6%] Building CXX object CMakeFiles/CoreBanking.dir/src/infrastructure/unitofwork.cpp.o
[  8%] Building CXX object CMakeFiles/CoreBanking.dir/src/web/httpserver.cpp.o
[  9%] Building CXX object CMakeFiles/CoreBanking.dir/src/web/httprouter.cpp.o
[ 10%] Building CXX object CMakeFiles/CoreBanking.dir/src/web/depositcontroller.cpp.o
[ 12%] Linking CXX executable CoreBanking
[100%] Built target CoreBanking
```

#### آزمون orchestration Deposit بدون Qt SQL

این آزمون فقط با Qt5Core کامپایل شد و هیچ فایل Infrastructure یا Qt5Sql را لینک نکرد؛ بنابراین fakeها و خود `DepositService` به اتصال Qt SQL نیاز ندارند.

```bash
g++ -std=c++17 -fPIC -I. tests/deposit_orchestration_test.cpp \
  src/application/depositservice.cpp \
  src/application/transactionservice.cpp \
  src/domain/transaction.cpp \
  $(pkg-config --cflags --libs Qt5Core) \
  -o /tmp/deposit_orchestration_test

/tmp/deposit_orchestration_test
```

خروجی واقعی:

```text
All deposit orchestration tests passed
```

پوشش:

- موفقیت کامل و ترتیب حساس فراخوانی‌ها از `uow.begin` تا `uow.commit`
- استفاده از `transactions()`، `accounts()`، `balances()`، `holds()` و `journals()` همان UoW
- Replay تراکنش Completed و عدم ورود به Account/Balance/Journal
- Account not found و rollback بدون ایجاد Transaction
- خطای persistence امن در Account currency lookup
- شکست Hold lock و توقف پیش از Journal
- شکست Journal post پس از نوشتن Balance و rollback پیش از commit
- `DATABASE_UNAVAILABLE` و توقف پیش از ساخت UoW

#### آزمون persistence Account/Hold

```bash
g++ -std=c++17 -fPIC -I. tests/account_hold_persistence_test.cpp \
  src/infrastructure/repository/accountstaterepository.cpp \
  src/infrastructure/repository/holdrepository.cpp \
  $(pkg-config --cflags --libs Qt5Core Qt5Sql) \
  -o /tmp/account_hold_persistence_test

/tmp/account_hold_persistence_test
```

خروجی واقعی:

```text
QSqlQuery::prepare: database not open
QSqlQuery::prepare: database not open
QSqlQuery::prepare: database not open
All account and hold persistence tests passed
```

پوشش:

- خواندن موفق `currency_id` از `account` با `QSQLITE`
- تشخیص `NotFound` برای Account ناموجود، جدا از خطای persistence
- خطای امن برای currency lookup، account row lock و hold lock روی Connection بسته
- عدم نشت متن خام `not open`

محدودیت: موفقیت `FOR UPDATE` روی `QSQLITE` آزموده نشد؛ این آزمون جایگزین PostgreSQL نیست.

#### بررسی نهایی وابستگی‌های Deposit

- جست‌وجوی `QSqlDatabase`، `QSqlQuery`، `QSqlError`، `lastError` و `infrastructure/repository` در `depositservice.h`/`.cpp`: بدون نتیجه.
- includeهای Deposit فقط شامل قراردادهای Application، `transactionservice.h` و Qt Core هستند.
- وابستگی Qt Core (`QDateTime`، `QCryptographicHash`، `QRegularExpression`، `QUuid`، `QDebug`) خارج از دامنه این مرحله باقی ماند.
- `DepositService` هیچ تصمیم مالی جدیدی دریافت نکرد و فقط محل اجرای SQL تغییر کرد.

#### موارد باز که حل نشده‌اند

- هم‌زمانی قواعد مؤثر Balance، همه نویسندگان آن‌ها و شکاف نبود Override باز است.
- زمان مرجع پس از قفل‌ها و انتخاب `CURRENT_TIMESTAMP`/`CURRENT_DATE` تعیین تکلیف نشده است.
- محاسبات دقیق monetary و قواعد Domain تکمیل نشده‌اند.
- آزمون PostgreSQL واقعی، رفتار commit نامعلوم در QPSQL، Integration/Concurrency و Fault Injection واقعی اجرا نشد.
- محدودیت Connection مشترک و fail-closed فعلی باقی است.
- این مرحله تکمیل 1B/1C، رفع race یا آمادگی عملیاتی بانکی نیست.

### 18.24 بررسی و طراحی مرحله بعدی Balance در مسیر Deposit — 2026-11-16

#### دامنه و SHA بررسی

- بررسی صرفاً read-only روی مخزن محلی با HEAD `fd23100c06f5862234f14019ac4b4eac26b0ff86`؛ `origin/main` همان SHA بود و working tree پاک.
- منابع اصلی: `docs/PROJECT_CONTEXT.md`، همین سند، `database/CURRENT_SCHEMA.sql` و کد Deposit و قراردادها/Repositoryهای مرتبط. Transfer، HoldService و مسیرهای legacy فقط برای شناسایی نویسندگان و وابستگی‌ها خوانده شدند.

#### فایل‌های مستند تغییرکرده

- ایجاد `docs/opencode-reports/BALANCE_DEPOSIT_NEXT_STEP_DESIGN.md`.
- تغییر `docs/PROJECT_CONTEXT.md`: به‌روزرسانی وضعیت جاری، افزودن «تفکیک نقشه‌راه از وضعیت واقعی»، «ماتریس تطبیق نقشه‌راه و وضعیت مخزن» و «وضعیت مرحله جاری»، و لینک گزارش طراحی.
- تغییر همین سند برای افزودن این ورود تاریخی.

#### خلاصه نتیجه طراحی

- رفتار فعلی Deposit مستند شد: `loadLockedAccountSnapshot` و `applyDepositIncrement`، معنای `ledger_balance`/`active_holds`/`available_balance`، ترتیب قفل Account → Balance → Hold، زمان مرجع `CURRENT_TIMESTAMP`/`CURRENT_DATE` (زمان شروع تراکنش)، و نویسندگان مؤثر بر مانده/Hold/قاعده.
- موانع اصلی: عدم قفل روی ردیف‌های قاعده مؤثر، ابهام سیاست Override حداقل (بدون LEAST در Transfer)، و تعیین‌نشدن زمان مرجع رسمی و سیاست هم‌زمانی.
- کوچک‌ترین گام پیشنهادی برای ادامه 1B: زیرمرحله 1B.2 «قرارداد حل قاعده مؤثر مانده» به‌صورت read-only و Deposit-scoped، بدون تغییر رفتار مالی؛ این زیرمرحله هنوز تأیید یا اجرا نشده است.
- Balance Slice با این گزارش «شروع‌شده» یا «انجام‌شده» محسوب نمی‌شود و ادامه 1C نیز خودکار مجاز نشد.

#### تصریح محدوده

- هیچ کد اجرایی، تست، Schema، Migration، داده یا تنظیم اتصال تغییر نکرد.
- هیچ Build، HTTP، SQL یا اتصال به دیتابیس اجرا نشد.
- هیچ stage/commit/push یا دستور تغییردهنده Git اجرا نشد.

### 18.25 تکمیل و آزمون واقعی سرویس Deposit — 2026-11-16

#### محدوده و SHA

- HEAD مبنا: `fd23100c06f5862234f14019ac4b4eac26b0ff86`؛ بدون Commit جدید.
- تغییرات مستنداتی مرحله طراحی Balance (18.24) حفظ شد.
- هیچ Migration/DDL یا تغییر Schema انجام نشد. ساختار `account_balance`، `ledger_account_balance`، `journal`، `journal_entry`، `transaction`، ایندکس `uq_transaction_api_idempotency` و VIEW `account_hold_status` با نقش read-only بررسی و کافی تشخیص داده شد.

#### نقص و اصلاح کد

- نقص واقعی: `DepositController` مبلغ JSON number را با `QString::number(value,'f',8)` تبدیل می‌کرد و مبالغ با بیش از ۸ رقم اعشار را بی‌صدا گرد می‌کرد. Probe پیش از اصلاح با `amount: 0.123456789` → `201` و ذخیره `0.12345679` در `transactionId=8`.
- اصلاح: در `src/web/depositcontroller.cpp` ورودی عددی فقط وقتی پذیرفته می‌شود که canonical ۸ رقمی با `toDouble()` به همان عدد برگردد؛ در غیر این صورت `422 INVALID_AMOUNT` با همان کد موجود. ورودی رشته‌ای و ورودی عددی معتبر تغییر نکرد.
- فایل‌های کد/تست تغییرکرده: `src/web/depositcontroller.cpp`، `tests/deposit_orchestration_test.cpp`.

#### Build و آزمون‌های هدفمند

```bash
cmake --build /home/ahmad/projects/build-CoreBanking-Desktop-Debug -j2
```

نتیجه: موفق (`[100%] Built target CoreBanking`).

```bash
g++ -std=c++17 -fPIC -I. tests/deposit_orchestration_test.cpp \
  src/application/depositservice.cpp src/application/transactionservice.cpp \
  src/domain/transaction.cpp src/web/depositcontroller.cpp \
  src/web/apiresponse.cpp $(pkg-config --cflags --libs Qt5Core) \
  -o /tmp/opencode/deposit_orchestration_test
/tmp/opencode/deposit_orchestration_test
```

نتیجه: `All deposit orchestration tests passed` (شامل دو آزمون جدید مبلغ عددی).

آزمون‌های موجود دیگر نیز موفق بودند: `balance_repository_unitofwork_test`، `journal_repository_unitofwork_test`، `account_hold_persistence_test`. این آزمون‌ها `QSQLITE`/fake هستند و جایگزین PostgreSQL، هم‌زمانی یا Fault Injection نیستند.

#### آزمون واقعی API و داده‌ها

- سرویس از باینری Build فعلی روی `http://localhost:8080` اجرا شد؛ همه نوشتن‌ها از API انجام شد.
- حساب `1` (`0100000000017`, ACTIVE) برای واریز استفاده شد. حساب `2` از قبل `CLOSED` بود و برای سناریوی `ACCOUNT_NOT_ACTIVE` به‌کار رفت. حساب `3` (`0100000000038`) با `POST /api/v1/accounts` ایجاد شد و برای مرحله‌های بعد رزرو است (مانده صفر، بدون تراکنش).
- Replay کلید `deposit-completion-20261116-fixed-s1` همان `transactionId=9` را برگرداند؛ Conflict با مبلغ متفاوت `422 IDEMPOTENCY_KEY_REUSED` داد؛ تراکنش ردشده Replay شد و رکورد جدید نساخت.
- ورودی عددی `0.123456789` پس از اصلاح `422 INVALID_AMOUNT` و بدون رکورد؛ ورودی عددی `0.12345678` پس از اصلاح `201` و ذخیره دقیق `0.12345678` (`transactionId=10`).

شناسه‌های این مرحله:

| کلید | Transaction | Journal | نتیجه |
|---|---|---|---|
| `deposit-completion-20261116-s1` | `5` | `4` | `COMPLETED`, `0.1` |
| `deposit-completion-20261116-closed-acct` | `6` | — | `REJECTED`, `ACCOUNT_NOT_ACTIVE` |
| `deposit-completion-20261116-numeric` | `7` | `5` | `COMPLETED`, `0.1` |
| `deposit-completion-20261116-numeric-precision` | `8` | `6` | `COMPLETED`, `0.12345679` (Probe پیش از اصلاح) |
| `deposit-completion-20261116-fixed-s1` | `9` | `7` | `COMPLETED`, `0.05` |
| `deposit-completion-20261116-fixed-numeric-8dp` | `10` | `8` | `COMPLETED`, `0.12345678` |
| `deposit-completion-20261116-fixed-closed-acct` | `11` | — | `REJECTED`, `ACCOUNT_NOT_ACTIVE` |

#### تطبیق دیتابیس

- مانده حساب `1` پیش از مرحله: `ledger_balance=1.02`، `available_balance=0.50`، Hold فعال `0.52`.
- مانده پس از مرحله: `ledger_balance=1.51691357`، `available_balance=0.99691357`، Hold فعال `0.52` (بدون تغییر).
- تطبیق: `1.51691357 - 0.52000000 = 0.99691357`؛ مجموع واریزهای موفق `0.51691357`.
- هر Journal موفق `POSTED` با ۲ سطر و Debit=Credit؛ سطر اول Debit روی سرفصل `4` (ASSET) و سطر دوم Credit روی سرفصل `1` (LIABILITY)، ارز `1`.
- `ledger_account_balance`: سرفصل `4` → `debit_total=balance=1.51691357`؛ سرفصل `1` → `credit_total=1.51691357`, `balance=-1.51691357`.
- تراکنش‌های `REJECTED` هیچ Journal یا تغییر مانده ندارند؛ کلید Idempotency تکراری وجود ندارد.

#### محدودیت‌ها

- `product_balance_rule` و `account_balance_rule_override` خالی‌اند و API نوشتن ندارند؛ مسیر Overdraft/Override با داده واقعی آزمون نشد.
- تغییر وضعیت محصول مشترک یا سرفصل‌ها برای ساخت fixture انجام نشد؛ سناریوهای `PRODUCT_NOT_ACTIVE` و `CUSTOMER_LEDGER_NOT_POSTABLE`/currency mismatch آزمون واقعی نشدند.
- هم‌زمانی واقعی، Fault Injection، restart و `CommitOutcomeUnknown` اجرا نشد.
- رکورد `transactionId=8` (Probe پیش از اصلاح) در دیتابیس توسعه باقی است و حذف/اصلاح نشد.
- تفاوت رفتاری واحد: مبلغ عددی با اعشار بیش از ۸ رقم اکنون `422` است، نه واریز گردشده.

### 18.26 پیاده‌سازی و آزمون واقعی Withdrawal — 2026-11-16

#### محدوده و SHA

- HEAD مبنا: `d5a31497e3b76806083f72d10ccc56464c109f6b`؛ تغییرات این مرحله uncommitted.
- `origin/main` همان `d5a3149` بود.
- هیچ Migration/DDL یا تغییر Schema انجام نشد. نوع `WITHDRAWAL`، `transaction_entry.entry_type='SOURCE'`، `journal`/`journal_entry`، `account_balance`، `ledger_account_balance` و `uq_transaction_api_idempotency` کافی و سازگار بودند.

#### کد و قرارداد

- ایجاد `src/application/withdrawalservice.{h,cpp}` و `src/web/withdrawalcontroller.{h,cpp}`.
- افزودن متدهای لازم به قراردادهای `IBalanceRepository` (Snapshot با `ledger_balance`/`minimum_balance`، `checkWithdrawalFunds`، `applyWithdrawalDecrement`)، `IJournalRepository` (`createWithdrawalEntries`، `applyWithdrawalLedgerDeltas`) و `ITransactionRepository` (`appendSourceEntry`).
- اتصال در `httprouter.*`، `main.cpp` و `CMakeLists.txt`.
- قرارداد API: `POST /api/v1/withdrawals`؛ `201` موفق، `422` رد کسب‌وکاری، `400` ورودی نامعتبر، `500` خطای فنی، `503 WITHDRAWAL_SERVICE_UNAVAILABLE`.
- قواعد: `deposit_funds = ledger - holds - minimum`، `overdraft_capacity = ledger - holds + effective_overdraft_limit - minimum`؛ برداشت فقط از deposit funds؛ نیاز به Overdraft با `OVERDRAFT_SETTLEMENT_NOT_CONFIGURED` رد می‌شود؛ Journal: بدهکار LIABILITY مشتری، بستانکار ASSET تسویه؛ `transaction_entry` نوع `SOURCE`.
- تغییر مشترک: افزودن دو ستون به `loadLockedAccountSnapshot` برای Withdrawal؛ Deposit از آن‌ها استفاده نمی‌کند و رفتارش حفظ شد. Ruleها با Scalar Subquery و `COALESCE` خوانده می‌شوند (JOIN اضافه‌ای به جدول Rule وجود ندارد).

#### Build و تست

- Build: `cmake --build /home/ahmad/projects/build-CoreBanking-Desktop-Debug -j2` → موفق (`[100%] Built target CoreBanking`).
- `tests/withdrawal_orchestration_test.cpp` → `All withdrawal orchestration tests passed`.
- `tests/balance_repository_unitofwork_test.cpp` (شامل آزمون جدید funds/decrement) → `All balance repository and unit-of-work tests passed`.
- Regression: `deposit_orchestration_test`، `journal_repository_unitofwork_test`، `account_hold_persistence_test` → همگی موفق.

#### آزمون واقعی API و شناسه‌ها

- تأمین وجه: Deposit `0.20` روی حساب `3` با کلید `withdrawal-setup-deposit-20261116-a1` → `transactionId=12`, `journalId=9`.
- برداشت موفق حساب `3`: `0.05` با کلید `withdrawal-completion-20261116-s1` → `transactionId=13`, `journalId=10`.
- برداشت موفق حساب `1` (با Hold `0.52`): `0.10` با کلید `withdrawal-completion-20261116-s2` → `transactionId=14`, `journalId=11`.
- برداشت عددی معتبر حساب `3`: `0.01` با کلید `withdrawal-completion-20261116-numeric-2dp` → `transactionId=18`, `journalId=12`.
- Rejectedها: `15` (`INSUFFICIENT_AVAILABLE_FUNDS`، Hold-limit حساب `1`)، `16` (`INSUFFICIENT_AVAILABLE_FUNDS`، حساب `3`)، `17` (`ACCOUNT_NOT_ACTIVE`، حساب `2` CLOSED)؛ هیچ Journal/TransactionEntry ندارند.
- Replay و Conflict بدون اثر مالی اضافی؛ Reuse کلید Deposit در Withdrawal → `422 IDEMPOTENCY_KEY_REUSED` و بدون رکورد جدید.
- مبلغ `0`، `-0.01`، `"0.123456789"` و JSON number `0.123456789` → `422 INVALID_AMOUNT`؛ حساب ناموجود → `422 ACCOUNT_NOT_FOUND` بدون رکورد.

#### تطبیق read-only دیتابیس

- حساب `1`: `ledger=1.51691357` به `1.41691357`، `available=0.99691357` به `0.89691357`، Hold `0.52` بدون تغییر.
- حساب `3`: `0` → Deposit `0.20` → برداشت `0.05` و `0.01` → `0.14`.
- Journalها `9..12` `POSTED` با دو سطر و Debit=Credit؛ سطر ۱ Debit روی سرفصل `1` (LIABILITY)، سطر ۲ Credit روی سرفصل `4` (ASSET).
- سرفصل `1`: `debit_total=0.16`, `credit_total=1.71691357`, `balance=-1.55691357`؛ سرفصل `4`: `debit_total=1.71691357`, `credit_total=0.16`, `balance=1.55691357`.
- برای همه Transactionهای `REJECTED` تعداد Journal و TransactionEntry صفر است.

#### محدودیت‌ها و تصمیم باز

- **minimum override loosening:** صرفاً آزمون‌نشده نیست؛ معنای مالی آن حل‌نشده است. کد فعلی (هم در Transfer و هم در Snapshot مشترک) برای minimum از `COALESCE(override, product, 0)` بدون `LEAST` استفاده می‌کند؛ بنابراین Override می‌تواند حداقل مانده را کمتر از محصول کند و برداشت را تسهیل کند. فقط ممنوعیت Override برای Overdraft صریح است. تا تصمیم کسب‌وکار، Withdrawal از نظر قواعد حداقل مانده تکمیل قطعی نیست. **(این مورد در بخش 18.27 با تصمیم قطعی کاربر حل شد؛ این متن وضعیت تاریخی پیش از تصمیم است.)**
- Overdraft واقعی آزمون نشد و موفق اعلام نمی‌شود؛ جدول‌های Rule خالی‌اند و API نوشتن ندارند.
- حداقل مانده با Rule واقعی، Override، مرزهای زمانی Rule و درج هم‌زمان Rule آزمون نشدند.
- محصول غیرفعال، سرفصل غیرقابل‌ثبت/عدم‌تطابق ارز با fixture واقعی آزمون نشد.
- هم‌زمانی واقعی، Fault Injection، restart و `CommitOutcomeUnknown` آزمون نشدند. F1/F2، fail-closed و عدم Rollback پس از Commit نامعلوم حفظ شدند.
- Snapshot SQL روی PostgreSQL به‌صورت Unit آزمون نشد؛ فقط مسیر واقعی API برای حساب بدون Rule و حساب دارای Hold اجرا شد.

### 18.27 اعمال سیاست حداقل مانده تأییدشده در Withdrawal — 2026-11-16

#### تصمیم و دامنه

- تصمیم قطعی کاربر: حداقل محصول کف الزام‌آور برداشت است؛ Override حساب فقط می‌تواند حداقل را افزایش دهد. `effective_minimum = MAX(product_minimum, account_override_minimum)`؛ `LEAST` استفاده نمی‌شود. معافیت/کاهش حداقل خارج از دامنه است.
- تغییر در `src/infrastructure/repository/balancerepository.cpp` (`loadLockedAccountSnapshot`) با `GREATEST(COALESCE(product,0), COALESCE(override,0))` و حفظ `CURRENT_TIMESTAMP` و بازه‌های اعتبار اعمال شد.
- مصرف‌کننده `minimumBalance` فقط `WithdrawalService` است (یک بار در `checkWithdrawalFunds`)؛ Deposit آن را نمی‌خواند، Transfer SQL جدا دارد و Hold آن را استفاده نمی‌کند.
- `TransferService` به‌عنوان **مورد بازبینی** باقی ماند (هنوز `COALESCE` بدون `GREATEST` دارد) و در این مرحله تغییر نکرد.

#### Build و تست

- Build: `cmake --build /home/ahmad/projects/build-CoreBanking-Desktop-Debug -j2` → موفق.
- `withdrawal_orchestration_test` → `All withdrawal orchestration tests passed`.
- `balance_repository_unitofwork_test` (شامل مرز `ledger=10, holds=2, minimum=3`: مقدار `5` پذیرفته، `5.00000001` رد) → موفق.
- Regression: `deposit_orchestration_test`، `journal_repository_unitofwork_test`، `account_hold_persistence_test` → موفق.
- harness ایزوله PostgreSQL read-only با `VALUES/CTE` برای ۷ حالت minimum اجرا شد و همه `pass=t` بودند: (100,NULL→100)، (100,20→100)، (100,150→150)، (100,0→100)، (NULL,20→20)، (NULL,NULL→0)، (100,NULL برای Override نامؤثر/منقضی→100). این Query عبارت SQL سیاست را تست می‌کند، نه Subqueryهای جدول Rule/فیلتر زمانی/کل Snapshot تولیدی را.
- پس از Build مجدد و restart سرویس (PID `58285`)، یک Regression واقعی انجام شد: Withdrawal `0.01` از حساب `3` با کلید `withdrawal-minpolicy-20261116-s1` → `201`, `transactionId=19`, `journalId=13`; مانده حساب `3` از `0.14` به `0.13`؛ Journal متوازن با Debit LIABILITY و Credit ASSET.
- شواهد API قبلی (`transactionId=12..18`) مربوط به باینری پیش از اصلاح minimum است و در گزارش با همین تفکیک ثبت شده است.

#### محدودیت‌ها

- سیاست minimum با ردیف Rule واقعی در PostgreSQL آزمون نشد؛ فقط عبارت SQL با VALUES/CTE و مسیر no-rule از طریق API بررسی شد.
- Overdraft واقعی، Override واقعی، مرزهای زمانی Rule، هم‌زمانی، Fault Injection و `CommitOutcomeUnknown` آزمون نشدند.
- این مرحله آمادگی جامع انتشار نیست؛ مسیر پایه Withdrawal آزموده شده، اما قواعد واقعی و سناریوهای رقابتی/خطا پوشش کامل ندارند.

### 18.28 اصلاح محدود سیاست حداقل مانده Transfer — T1 — 2026-11-16

#### منبع شواهد

`docs/opencode-reports/TRANSFER_MINIMUM_POLICY_RESULT.md`

نتایج زیر از گزارش اجرای T1 نقل می‌شوند؛ در مرحله مستندسازی، Build یا آزمون جدیدی اجرا نشده است.

#### محدوده

فقط بلوک محاسبه minimum در `loadLockedAccounts` از `src/application/transferservice.cpp` به قاعده مفهومی زیر تغییر کرد:

```text
GREATEST(COALESCE(product_minimum, 0),
         COALESCE(account_override_minimum, 0))
```

نام‌های بالا بیان مفهومی دو ورودی هستند. عبارت واقعی موجود در گزارش T1، بدون نام‌گذاری جدید، به این صورت است:

```sql
GREATEST(
  COALESCE((SELECT pbr.minimum_balance
            FROM product_balance_rule pbr
           WHERE pbr.product_id = a.product_id
             AND pbr.effective_from <= CURRENT_TIMESTAMP
             AND (pbr.effective_to IS NULL OR pbr.effective_to > CURRENT_TIMESTAMP)
           ORDER BY pbr.effective_from DESC LIMIT 1), 0),
  COALESCE((SELECT o.minimum_balance
            FROM account_balance_rule_override o
           WHERE o.account_id = a.id
             AND o.minimum_balance IS NOT NULL
             AND o.effective_from <= CURRENT_TIMESTAMP
             AND (o.effective_to IS NULL OR o.effective_to > CURRENT_TIMESTAMP)
           ORDER BY o.effective_from DESC LIMIT 1), 0)
)
```

هدف، اجرای تصمیم مصوب بود که Override حساب فقط می‌تواند حداقل محصول را افزایش دهد.

#### نتایج گزارش‌شده

Build موفق؛ ۷ آزمون expression-level موفق.

#### محدودیت آزمون

Query کامل تولیدی `loadLockedAccounts` مستقیماً اجرا نشد. آزمون expression به‌تنهایی انتخاب Rule مؤثر، فیلترهای زمانی، قفل‌ها یا رفتار مالی Transfer با Ruleهای واقعی PostgreSQL را اثبات نمی‌کند.

#### بدون تغییر در T1

Commit/Rollback، قرارداد API، Schema، Migration و داده‌ها.

در خود اجرای T1، `PROJECT_CONTEXT.md` و `PROJECT_HISTORY.md` تغییر نکردند؛ ثبت حاضر در مرحله مستندسازی بعدی اضافه شده است.

#### وضعیت

اصلاح فرمول minimum در دامنه محدود گزارش شده است؛ رفع خطر Commit/Rollback یا آمادگی انتشار Transfer از آن نتیجه نمی‌شود.

جزئیات SHA مبنای اجرای T1، وضعیت Git، دستورها و خروجی‌ها در گزارش مرجع نگهداری می‌شوند.

### 18.29 آماده‌سازی و هم‌ترازی محیط جدید پیش از T2 — 2026-11-17

#### دامنه این ثبت

- این مرحله فقط مستندسازی و هم‌ترازی مسیرهای محیط بود؛ هیچ سرویس، کد، Schema یا آزمونی در آن اجرا نشد.

#### محیط و مسیرهای جدید

- مسیر پروژه: `/home/it4850/Projects/CoreBanking`
- مسیر Build: `/home/it4850/Projects/build-CoreBanking-Desktop-Debug`
- طبق گزارش کاربر، پروژه همراه با تغییرات Commit‌نشده منتقل شده است؛ روش انتقال فلش مموری بوده و توسط کاربر اعلام شده است.

#### تغییرات مسیر در این مرحله

- در `AGENTS.md`، `docs/PROJECT_CONTEXT.md` و بخش محیط همین سند (`PROJECT_HISTORY.md` بخش 2)، مسیر پروژه و Build با محیط جدید هماهنگ شد.
- در رکوردهای تاریخی این سند (بخش‌های 18.x)، مسیرهای قدیمی `/home/ahmad/projects/...` دست‌نخورده نگه داشته شدند؛ زیرا محیط زمان همان رخداد را ثبت می‌کنند.

#### گزارش‌شده توسط کاربر (بررسی مستقل نشده)

- نسخه اعلام‌شده OpenCode: `2.3.0`.
- Build موفق در Qt Creator.
- لاگ ارسالی کاربر اتصال موفق دیتابیس و شروع HTTP server روی پورت `8080` را نشان می‌دهد.
- ایجاد دیتابیس `corebanking` و نقش‌های `corebanking` و `corebanking_reader` و اجرای `CURRENT_SCHEMA.sql` طبق گزارش کاربر.
- اتصال OpenCode به‌گفته کاربر اصلاح شده است.
- این موارد در حد گزارش کاربر ثبت می‌شوند و تأییدکننده صحت Schema، مجوزهای کامل دیتابیس، APIهای مالی یا ایمنی Commit/Rollback نیستند.

#### اجرا نشده در این مرحله

- Build، اجرای برنامه، آزمون HTTP/API، اتصال به دیتابیس و بررسی داده اجرا نشدند.
- Migration، DDL و تغییر داده یا مجوز انجام نشد.

#### وضعیت T1 و T2

- وضعیت T1 همان‌طور که در 18.28 ثبت شده باقی است؛ Build و ۷ آزمون expression-level گزارش‌شده با آزمون Query کامل تولیدی یا آزمون یکپارچه/دیتابیس یکسان نیستند.
- T2 آغاز یا اجرا نشده است.

#### محدودیت‌ها

- مسیرهای تاریخی حفظ‌شده ممکن است با محیط فعلی متفاوت باشند و نباید به‌عنوان وضعیت جاری خوانده شوند.
- `CMakeLists.txt.user.*` موجود جزو فایل‌های Commit‌نشده است و در این مرحله تغییر نکرد.

### 18.30 اصلاح محدود چرخهٔ تراکنش Transfer با UnitOfWork — T2 — 2026-11-18

#### منبع شواهد

`docs/opencode-reports/TRANSFER_TRANSACTION_LIFECYCLE_RESULT.md`

اعداد Build و جدول مسیرهای این رکورد از همان گزارش مرحله نقل می‌شوند. در این ثبت، هیچ Build یا آزمون جدیدی اجرا نشد.

#### مبنا و وضعیت اولیهٔ Git

- HEAD و commit حل‌شدهٔ `a7156dd`: `a7156dd9ae74649352de0c81609a2e099e804508` (یکسان).
- `git status --short`، `git diff --stat` و `git diff --cached --stat` در شروع مرحله بدون خروجی بودند؛ `git diff --check` و `git diff --cached --check` بدون خطا.
- هیچ تغییر محلی قبلی برای حفظ یا تفکیک وجود نداشت و هیچ checkout/reset انجام نشد.

#### محدوده و فایل‌ها

- تغییر: `src/application/transferservice.cpp`
- ایجاد: `docs/opencode-reports/TRANSFER_TRANSACTION_LIFECYCLE_RESULT.md`
- به‌روزرسانی: `docs/PROJECT_CONTEXT.md` و همین سند
- بدون تغییر: `transferservice.h`، `transfercontroller.*`، `src/main.cpp`، `unitofwork.*`، قراردادهای مشترک، Router، Schema/Migration، `CMakeLists.txt` و فایل‌های Qt Creator شخصی.
- هیچ `stage`/`commit`/`push` یا تغییر branch اجرا نشد.

#### تغییر رفتار

- `db.transaction()` با `UnitOfWork::begin` و همهٔ `db.commit()`ها با `UnitOfWork::commit` و همهٔ `db.rollback()`ها با `UnitOfWork::rollback` جایگزین شدند؛ همان اتصال مشترک و همان Queryهای محلی حفظ شدند و Repository استخراج نشد.
- شکست Begin: `Failed` + `TRANSACTION_START_FAILED` + پیام ثابت و امن؛ بدون Query کسب‌وکار؛ بستن اتصال نامطمئن در destructor `UnitOfWork`.
- چهار مسیر Commit (replay Completed، replay Rejected، ثبت Rejection جدید، تکمیل Transfer جدید) فقط با `CommitOutcome::Committed` نتیجهٔ عادی برمی‌گردانند.
- `CommitOutcome::OutcomeUnknown`: `Failed` + `DATABASE_COMMIT_FAILED` + پیام «نتیجه Commit نامعلوم است»؛ بدون Rollback، بدون retry Commit، با حفظ شناسه/شمارهٔ موجود و واگذاری cleanup اتصال به destructor. سایر outcomeهای غیرمنتظره نیز `Failed` هستند.
- Rollback ناموفق در همهٔ مسیرها، از جمله `rollbackFailure`، idempotency conflict و نبود حساب مبدأ، به `Failed` + `DATABASE_ROLLBACK_FAILED` می‌رسد؛ نتیجهٔ اصلی فقط با `RolledBack` برگردانده می‌شود و Rollback ناموفق تکرار نمی‌شود.
- `UnitOfWork` پیش از Queryهای محلی ساخته می‌شود تا Queryها پیش از destructor آن تخریب شوند؛ سرویس هیچ `db.close()` صدا نمی‌زند.
- وابستگی `transferservice.cpp` به `../infrastructure/unitofwork.h` یک بدهی ساختاری ثبت‌شده است، چون تغییر constructor/header/wiring ممنوع بود.

#### Build

```bash
cmake --build /home/it4850/Projects/build-CoreBanking-Desktop-Debug -j2
```

خروجی نهایی:

```text
[  1%] Building CXX object CMakeFiles/CoreBanking.dir/src/application/transferservice.cpp.o
[  2%] Linking CXX executable CoreBanking
[100%] Built target CoreBanking
```

نتیجه: موفق؛ هشدار کامپایلری مشاهده نشد.

#### آزمون‌ها

- هیچ آزمون runtime برای چرخهٔ تراکنش Transfer اجرا نشد.
- در `tests/` هیچ فایل تست Transfer وجود ندارد و `tests/` به هیچ target در `CMakeLists.txt` وصل نیست؛ اجرای آن‌ها نیازمند تغییر زیرساخت Build یا اتصال دیتابیس بود که در دامنهٔ T2 مجاز نیست.
- آزمون expression-level T1 پوششی از Begin/Commit/Rollback ارائه نمی‌کند و در این مرحله دوباره اجرا نشد.
- اجرا نشد: اجرای برنامه/restart، HTTP/API test، SQL، دادهٔ مالی، قطع اتصال، Fault Injection و Migration.
- بنابراین رفتار Begin/Commit/Rollback و مسیرهای `OutcomeUnknown`/`DATABASE_ROLLBACK_FAILED` فقط از روی کد بازبینی شده و runtime-tested نیست.

#### شناسه‌های ایجادشده

هیچ شناسهٔ کسب‌وکاری جدیدی ایجاد نشد.

#### محدودیت‌ها

- T2 فقط چرخهٔ تراکنش را محدود اصلاح می‌کند؛ تکمیل استخراج persistence یا تکمیل Transfer نیست.
- آزمون یکپارچهٔ Query تولیدی Transfer و Ruleهای واقعی PostgreSQL همچنان انجام نشده است.
- اختلاف متن `SELECT` و ستون‌های خروجی در گزارش تاریخی T1 با حدس اصلاح نشد و شواهد آن مستقل تأیید نشده است.
- یافته‌های باز C3/C4/C5/C7/C8 گزارش بازبینی Transfer در T2 تغییر نکردند.
- بستن اتصال مشترک نامطمئن ممکن است درخواست‌های بعدی را تا بازیابی اتصال با `DATABASE_UNAVAILABLE` مواجه کند؛ بازیابی اتصال خارج از دامنهٔ این مرحله است.
- این رکورد ادعای ایمنی مالی اثبات‌شده یا آمادگی انتشار نمی‌کند.

### 18.31 اصلاح تجمیعی Transfer — C3، C5، C7، C8 — 2026-11-18

#### منبع شواهد

`docs/opencode-reports/TRANSFER_C3_C5_C7_C8_RESULT.md`

Build، آزمون‌های API و بررسی‌های SQL این رکورد در همین مرحله و در همین checkout اجرا شدند. هیچ نتیجه‌ای از مرحلهٔ دیگری به‌عنوان شاهد جدید نقل نمی‌شود.

#### مبنا و وضعیت اولیهٔ Git

- HEAD و commit حل‌شدهٔ `33add8f`: `33add8f0260de52d000f26831b01970cfb48fbd6` (یکسان).
- `git status --short` در شروع مرحله بدون خروجی بود؛ working tree پاک.
- تغییرات T1 (سیاست حداقل) و T2 (`UnitOfWork`) در سورس حاضر بودند.
- هیچ checkout/reset/stash یا عملیات نوشتنی Git اجرا نشد.

#### محدوده و فایل‌ها

- تغییر: `src/web/transfercontroller.cpp` (C3)
- تغییر: `src/application/transferservice.cpp` (C5، C7، C8)
- ایجاد: `docs/opencode-reports/TRANSFER_C3_C5_C7_C8_RESULT.md`
- به‌روزرسانی: `docs/PROJECT_CONTEXT.md` و همین سند
- بدون تغییر: `transferservice.h`، `transfercontroller.h`، `unitofwork.*`، Repositoryها، Router، `src/main.cpp`، Schema/Migration، State Machine، سایر سرویس‌ها، CMake و فایل‌های Qt Creator.
- هیچ Migration/DDL، SQL نوشتنی، Fault Injection یا `stage`/`commit`/`push` اجرا نشد.

#### تغییر رفتار

- **C3:** برای مبلغ JSON number، `QString::number(value, 'f', 8)` ساخته می‌شود و اگر `canonical.toDouble() != numericAmount` بود، پیش از فراخوانی سرویس `422 INVALID_AMOUNT` برگردانده می‌شود؛ همان الگوی `DepositController`. ورودی رشته‌ای و اعتبارسنجی سرویس تغییر نکرد و مبلغ صرفاً رشته‌ای نشد. این گارد از گردکردن هنگام قالب‌بندی جلوگیری می‌کند، نه از افت دقت هنگام parse شدن JSON.
- **C8:** روی `description` نرمال‌شده با `trim` و با `QString::size()` بررسی می‌شود؛ بیش از ۵۰۰ پیش از `Begin` و هر نوشتن با `Rejected / INVALID_DESCRIPTION` (HTTP 422) رد می‌شود. پاسخ 400 برای نوع نامعتبر و پذیرش description خالی/اختیاری تغییر نکرد.
- **C5:** همهٔ `lastError().text()`ها در `TransferService` و سه helper داخلی (`loadLockedAccounts`، `persistRejection`، `recalculateAvailableBalance`) با پیام‌های ثابت جایگزین شدند؛ کدهای خطا و HTTP statusها حفظ شدند و متن خام SQL/درایور به `TransferResult` نمی‌رسد. پیام «نتیجه Commit نامعلوم است» و رفتار Commit/Rollback مصوب T2 دست‌نخورده ماند.
- **C7:** از شناسه‌هایی که همان Queryهای قفل موجود `account` و `account_balance` برمی‌گردانند چهار boolean پر می‌شود. نبود هر حساب → `Rejected / ACCOUNT_NOT_FOUND` (مقدم)؛ وجود هر دو حساب بدون ردیف مانده → `Rejected / ACCOUNT_BALANCE_NOT_INITIALIZED`. خطای Query همچنان به `rollbackFailure` می‌رود و به «ردیف موجود نیست» تبدیل نمی‌شود. مسیر rejection/Commit، JOIN اسنپ‌شات، ترتیب قفل account → balance → hold و ترتیب صعودی شناسه‌ها تغییر نکردند و Query/قفل تازه‌ای اضافه نشد.
- شاخهٔ دفاعی قبلی `accounts.size() != 2` که پیش‌تر `ACCOUNT_NOT_FOUND` برمی‌گرداند، به `Failed / ACCOUNT_LOCK_OR_READ_FAILED` با پیام ثابت «Locked account snapshot is incomplete» تغییر کرد تا ناسازگاری داده به «حساب ناموجود» نسبت داده نشود.

#### Build

```bash
cmake --build /home/it4850/Projects/build-CoreBanking-Desktop-Debug -j2
```

خروجی واقعی:

```text
[  1%] Building CXX object CMakeFiles/CoreBanking.dir/src/application/transferservice.cpp.o
[  2%] Building CXX object CMakeFiles/CoreBanking.dir/src/web/transfercontroller.cpp.o
[  3%] Linking CXX executable CoreBanking
[100%] Built target CoreBanking
```

نتیجه: موفق؛ هشدار کامپایلری مشاهده نشد. `git diff --check` نیز بدون خطا (exit 0) بود.

#### آزمون API

سرور از همان Build موجود روی `http://localhost:8080` اجرا شد؛ `GET /api/v1/health` پاسخ `200` و `{"data":{"status":"UP"},"success":true}` داد و سپس متوقف شد (پورت 8080 آزاد شد).

| # | سناریو | نتیجهٔ واقعی |
|---|---|---|
| A | عدد `0.123456789` (قالب‌بندی تغییرش می‌دهد) | `422 INVALID_AMOUNT` |
| B | عدد معتبر `0.12345678` | `422 ACCOUNT_NOT_FOUND` (از سرویس گذشت) |
| C | description با ۵۰۱ کاراکتر پس از trim | `422 INVALID_DESCRIPTION` |
| D | description با ۵۰۰ کاراکتر پس از trim | `422 ACCOUNT_NOT_FOUND` (طول مجاز بود) |
| E | مبلغ رشته‌ای `"1.00"` | `422 ACCOUNT_NOT_FOUND` |
| F | مبلغ رشته‌ای `"0.123456789"` | `422 INVALID_AMOUNT` |
| G | description غایب | `422 ACCOUNT_NOT_FOUND` |
| H | description غیررشته‌ای (`123`) | `400 INVALID_DESCRIPTION` |
| I | مقصد `999999999` | `422 ACCOUNT_NOT_FOUND` |

کلیدهای idempotency: `t4-c3-a-20261118`، `t4-c3-b-20261118`، `t4-c8-c-20261118`، `t4-c8-d-20261118`، `t4-c3-e-20261118`، `t4-c3-f-20261118`، `t4-c8-g-20261118`، `t4-c8-h-20261118`، `t4-c7-i-20261118`.

**محدودیت مهم:** دیتابیس توسعه خالی بود (`accounts=0, balances=0, customers=0, products=0`)، بنابراین همهٔ `ACCOUNT_NOT_FOUND`ها از lookup زودهنگام حساب مبدأ آمدند و مسیر جدید C7 با Queryهای قفل اجرا نشد.

#### آزمون‌های اجرانشده

اجرا نشد (به دلیل نبود fixture مجاز، نه شکست): انتقال موفق با مبلغ رشته‌ای، انتقال موفق با مبلغ عددی ۸ اعشاری، ثبت/بازیابی description ۵۰۰ کاراکتری، حساب مقصد ناموجود با مبدأ موجود، `ACCOUNT_BALANCE_NOT_INITIALIZED`، replay و کنترل نبود اثر مالی تکراری، و خطاهای واقعی DB برای C5. حذف ردیف مانده، خراب‌کردن عمدی دیتابیس/اتصال و Fault Injection انجام نشد.

#### بررسی دیتابیس

با `corebanking_reader` و فقط `SELECT`، پس از آزمون‌ها:

```text
accounts=0, balances=0, transactions=0, tx_entries=0,
journals=0, journal_entries=0, holds=0
```

`SELECT ... FROM transaction ORDER BY id DESC LIMIT 10` بدون ردیف بود؛ ردهای اعتبارسنجی هیچ تراکنش یا نوشتن مالی ایجاد نکردند.

#### شناسه‌های ایجادشده

هیچ شناسهٔ کسب‌وکاری جدیدی ایجاد نشد (نه حساب، نه تراکنش، نه Journal).

#### محدودیت‌ها

- T1 (Query تولیدی با Rule واقعی PostgreSQL) و T2 (آزمون runtime چرخهٔ Commit/Rollback) بسته نشدند.
- C5 فقط با بازبینی کد تأیید شده و با خطای واقعی دیتابیس آزمون نشده است.
- C7 ساختاراً پیاده شده، اما `ACCOUNT_BALANCE_NOT_INITIALIZED` و تفکیک مقصد ناموجود آزمون runtime ندارند.
- C4 (State Machine)، هم‌زمانی، Overdraft واقعی و آمادگی انتشار همچنان باز هستند.
- آزمون‌ها روی دیتابیس خالی انجام شدند و به‌تنهایی صحت مالی Transfer را اثبات نمی‌کنند.

### 18.32 گذار وضعیت موفق Transfer — INITIATED → PROCESSING → COMPLETED — 2026-11-18

#### منبع شواهد

`docs/opencode-reports/TRANSFER_STATE_TRANSITION_RESULT.md`

#### مبنا و وضعیت اولیهٔ Git

- HEAD: `279416c350930fc16edce5d602d39819b2ba4ffc` (پایه‌ای شامل اصلاحات T1/T2/T4).
- `git status --short` در شروع بدون خروجی؛ `git diff --check` exit 0.

#### محدوده و فایل‌ها

- تغییر: `src/application/transferservice.cpp`
- ایجاد: `src/application/transferstatetransitions.h` (ثابت‌های SQL گذار، مشترک سرویس/آزمون)
- ایجاد: `tests/transfer_status_transition_test.cpp` (آزمون متمرکز، خارج از target CMake)
- ایجاد: `docs/opencode-reports/TRANSFER_STATE_TRANSITION_RESULT.md`
- به‌روزرسانی: `docs/PROJECT_CONTEXT.md` و همین سند
- بدون تغییر: Controller، قراردادها، `UnitOfWork`، Repositoryها، Schema/Migration، ترتیب قفل‌ها، کف مانده، fingerprint/replay و اصلاحات T4.
- هیچ Migration/DDL، SQL نوشتنی، Fault Injection یا `stage`/`commit`/`push` اجرا نشد.

#### تغییر رفتار

- پس از همهٔ اعتبارسنجی‌های کسب‌وکاری و پیش از نخستین نوشتن مالی، ردیف تراکنش با گارد `WHERE id = :id AND status = 'INITIATED'` به `PROCESSING` می‌رود؛ صفر ردیف یا خطای SQL → `Failed / TRANSACTION_PROCESSING_FAILED` با پیام ثابت و رول‌بک کل UoW. Commit میانی اضافه نشد.
- گذار نهایی `COMPLETED` فقط با گارد `WHERE id = :id AND status = 'PROCESSING'` انجام می‌شود؛ بدون عبور از PROCESSING، COMPLETED ثبت نمی‌شود.
- ردهای کسب‌وکاری (پیش از گذار) همچنان `INITIATED → REJECTED` هستند.
- نام جدول در SQL گذار نقل‌قول‌شده است تا همان متن در PostgreSQL و آزمون SQLite معتبر باشد.

#### Build

```bash
cmake --build /home/it4850/Projects/build-CoreBanking-Desktop-Debug -j2
```

```text
[  1%] Building CXX object CMakeFiles/CoreBanking.dir/src/application/transferservice.cpp.o
[  2%] Linking CXX executable CoreBanking
[100%] Built target CoreBanking
```

موفق، بدون هشدار.

#### آزمون متمرکز گذار

```bash
g++ -std=c++17 -fPIC -I. tests/transfer_status_transition_test.cpp \
  $(pkg-config --cflags --libs Qt5Core Qt5Sql) \
  -o /tmp/opencode/transfer_status_transition_test
/tmp/opencode/transfer_status_transition_test
```

خروجی: `All transfer status transition tests passed`. پوشش: INITIATED→PROCESSING با گارد یک ردیف، رد تکرار، PROCESSING→COMPLETED با `result_code`/`completed_at`، رد COMPLETED مستقیم از INITIATED، و رد بازگشت COMPLETED→PROCESSING.

#### دادهٔ آزمایشی (ساخته‌شده فقط از API محلی)

Country 1، Province/City/Branch 1/1/1، Currency 1 (IRR)، AccountType 1 (`10`)، Ledger ASSET 1 (`10100101`)، Ledger LIABILITY 2 (`20100101`)، Customer 1/2، Product 1 (`SAV-T5`)، Mapping 1، Account A=1 (`1000000000013`) و B=2 (`1000000000029`)، Deposit A=tx 1 (1000) و B=tx 2 (100).

#### آزمون API (واقعی)

| سناریو | نتیجه |
|---|---|
| رشته `"10.00000000"` + description ۵۰۰ کاراکتری | `201`, tx `3`, `TRF-1794989910596-3C489564` |
| عدد `5.12345678` | `201`, tx `4`, `TRF-1794989910606-5E4FDB56` |
| Replay همان کلید/payload | `201` با همان tx `3` و شماره |
| تعارض همان کلید با payload متفاوت | `422 IDEMPOTENCY_KEY_REUSED` |
| مبدأ ۱ موجود، مقصد ۹۹۹۹۹۹۹۹۹ | `422 ACCOUNT_NOT_FOUND` پیام `Both accounts must exist` (مسیر قفلی C7) |

کلیدهای idempotency: `t5-str-20261118`، `t5-num-20261118`، `t5-missing-dest-20261118`.

#### بررسی دیتابیس (read-only)

- مانده‌ها: حساب ۱ = `984.87654322`، حساب ۲ = `115.12345678`.
- تراکنش: tx 3/4 `COMPLETED / TRANSFER_COMPLETED`؛ tx 5 `REJECTED / ACCOUNT_NOT_FOUND`؛ برای `t5-str-20261118` فقط یک ردیف (replay بدون اثر تکراری)؛ description تراکنش ۳ طول ۵۰۰.
- Journal: چهار Journal `POSTED`، هرکدام ۲ Entry متوازن (۱۰ و ۵٫۱۲۳۴۵۶۷۸). `ledger_account_balance`: ASSET=1100، LIABILITY=-1100.00000000.

#### اجرانشده

- `ACCOUNT_BALANCE_NOT_INITIALIZED`: هیچ fixture مجازی موجود نبود (Account Opening همیشه ردیف مانده می‌سازد و حذف ردیف ممنوع است).
- مشاهدهٔ بیرونی مستقیم PROCESSING در PostgreSQL ممکن نیست (یک تراکنش، بدون Commit میانی)؛ گذر با آزمون متمرکز و گارد `status='PROCESSING'` پوشش داده شد.
- Fault Injection، DDL، SQL نوشتنی و خطاهای واقعی DB اجرا نشدند.

#### شناسه‌های ایجادشده

حساب‌های 1 و 2، تراکنش‌های 1 تا 5 (دو Deposit، دو Transfer، یک Rejection)، Customer 1/2، Product 1، Ledger 1/2 و ردیف‌های مرجع مربوطه.

#### محدودیت‌ها

- فقط گذار مسیر موفق پوشش داده شد؛ State Machine کامل (C4)، هم‌زمانی و Recovery باز هستند.
- آزمون متمرکز QSQLITE است و سرویس کامل PostgreSQL را اجرا نمی‌کند؛ SQL هر دو از یک ثابت مشترک می‌آیند.
- T1/T2 و سایر شکاف‌های ثبت‌شده تغییری نکردند.

### 18.33 آزمون Rule کف مانده Withdrawal — اجرانشده — 2026-11-18

#### منبع شواهد

`docs/opencode-reports/WITHDRAWAL_BALANCE_RULE_TEST_RESULT.md`

#### مبنا و محدوده

- HEAD: `279416c350930fc16edce5d602d39819b2ba4ffc`.
- تغییرات مرحله Transfer در working tree حاضر و در این مرحله دست‌نخورده ماند.
- هدف: آزمون واقعی API برداشت با Rule فعال PostgreSQL؛ سیاست کف مانده بازنویسی نشد.
- هیچ فایل تولیدی، Schema، Migration یا داده‌ای تغییر نکرد؛ هیچ درخواست Withdrawal ارسال نشد.

#### مانع و یافته‌ها

- هیچ Route یا Controller برای `product_balance_rule` و `account_balance_rule_override` وجود ندارد. فهرست Routeها فقط health/transfers/deposits/withdrawals/holds/accounts/customers/currencies/account-types/products/product-ledger-mappings/ledger-accounts/countries/provinces/cities/branches است.
- محصول و Account Opening هیچ فیلد حداقل مانده/Override نمی‌پذیرند.
- پس از ساخت محصول ۱ و حساب‌های ۱ و ۲ فقط از API در مرحله قبل، جدول‌های Rule خالی ماندند؛ مسیر جانبی یا Trigger برای seed وجود ندارد.

وضعیت read-only:

```text
product_balance_rule = 0
account_balance_rule_override = 0
WITHDRAWAL transactions = 0

account 1: ledger_balance=984.87654322, product_min=0, override_min=0, effective_min=0
account 2: ledger_balance=115.12345678, product_min=0, override_min=0, effective_min=0
```

Journalهای موجود ۴ ردیف Deposit/Transfer هستند؛ هیچ Journal برداشت وجود ندارد.

#### سه سناریو

| سناریو | وضعیت |
|---|---|
| Override پایین‌تر کف محصول را کاهش ندهد | اجرا نشد |
| Override بالاتر کف مؤثر را افزایش دهد | اجرا نشد |
| مرز دقیق کف پذیرفته و ۰٫۰۰۰۰۰۰۰۱ بیشتر رد شود | اجرا نشد |

دلیل: fixture مجاز Rule نه در دیتابیس موجود است و نه API ساخت آن وجود دارد؛ SQL نوشتنی ممنوع بود. اجرای برداشت بدون Rule نتیجه‌اش به کف مانده وابسته نیست و به‌جای آزمون واقعی حساب نمی‌شود.

#### پیش‌نیاز دقیق (اجرا نشد)

سه ردیف پیشنهادی برای اعمال دستی کاربر پس از بازبینی: Rule محصول ۱ با حداقل `100.00000000` و Overdraft خاموش؛ Override حساب ۱ با حداقل `50.00000000`؛ Override حساب ۲ با حداقل `200.00000000`؛ همه با `effective_from` گذشته و `effective_to` تهی. سپس سه سناریو طبق برنامهٔ گزارش: رد برداشت ۹۰۰ از حساب ۱ و پذیرش ۸۸۴٫۸۷۶۵۴۳۲۲؛ افزایش ماندهٔ حساب ۲ به ۲۵۰ با Deposit، رد ۵۰٫۰۰۰۰۰۰۰۱ و پذیرش ۵۰؛ و در دو حساب جدید بدون Override با ماندهٔ ۱۵۰، پذیرش ۵۰ و رد ۵۰٫۰۰۰۰۰۰۰۱.

#### Build و آزمون

Build و آزمون جدیدی اجرا نشد، چون هیچ کد یا دادهٔ جدیدی در دامنهٔ این مرحله تغییر نکرد. آزمون واقعی Ruleهای زمان‌مند، هم‌زمانی و Overdraft همچنان اجرا نشده است.

#### شناسه‌های ایجادشده

هیچ شناسهٔ جدیدی ایجاد نشد.

#### محدودیت‌ها

- هیچ ادعای جدیدی دربارهٔ درستی رفتار کف مانده Withdrawal مطرح نیست؛ شواهد قبلی مسیر موفق بدون Rule به‌جای خود باقی است.
- تا اعمال fixture مجاز Rule، سه سناریوی این مرحله «اجرا نشده» می‌مانند.
- DDL/Migration، SQL نوشتنی، Fault Injection و عملیات Git انجام نشد.

### 18.34 آماده‌سازی fixture Withdrawal از API — 2026-11-18

#### منبع شواهد

`docs/opencode-reports/WITHDRAWAL_FIXTURE_READINESS_RESULT.md`

#### محیط و مبنا

- API محلی `http://localhost:8080` از Build موجود اجرا شد؛ health پاسخ `200` داد و در پایان متوقف شد.
- اتصال برنامه: `localhost:5432`، دیتابیس `corebanking`؛ بررسی SQL فقط با `corebanking_reader`.
- هیچ Withdrawal/Transfer ارسال نشد؛ هیچ SQL نوشتنی، DDL/Migration، تغییر کد، reconfigure یا عملیات Git انجام نشد.

#### وضعیت از قبل موجود

Currency 1 (IRR)، Branch 1 (`0000001`)، AccountType 1 (`10`)، Product 1 (`SAV-T5`)، Mapping 1 (product 1 → ledger 2)، Ledger ASSET 1 (`10100101`، settlement)، Ledger LIABILITY 2 (`20100101`)، Customer 1/2 و Account 1/2 با مانده‌های `984.87654322`/`115.12345678`. حساب‌های 1/2 دست‌نخورده ماندند.

#### ساخته‌شده از API

| مورد | مسیر | شناسه | وضعیت |
|---|---|---|---|
| Customer | `POST /api/v1/customers` | 3 (`WDF-000001`) | ACTIVE |
| Account A | `POST /api/v1/accounts` | 3 (`1000000000034`) | ACTIVE، balance row موجود با 0 |
| Account B | `POST /api/v1/accounts` | 4 (`1000000000055`) | ACTIVE، balance row موجود با 0 |

#### واریزها

| حساب | مبلغ | Idempotency key | تراکنش | Journal |
|---|---|---|---|---|
| A (3) | `150.00000000` | `wd-fixture-deposit-a-20261118` | 6 (`DEP-1794995338630-2A2F4604`) | 5، POSTED، 2 Entry، متوازن |
| B (4) | `250.00000000` | `wd-fixture-deposit-b-20261118` | 7 (`DEP-1794995338645-BEB5EFB8`) | 6، POSTED، 2 Entry، متوازن |

ماندهٔ نهایی: حساب 3 = `150`، حساب 4 = `250`؛ Hold مؤثر هر دو 0. هر کلید idempotency فقط یک تراکنش ساخت.

#### وضعیت Rule/Override

- `product_balance_rule` برای محصول 1: 0 ردیف.
- `account_balance_rule_override` برای حساب‌های 3/4: 0 ردیف.
- `effective_minimum` هر دو حساب 0 و `overdraft_limit` 0.
- هیچ API مجاز برای ساخت Rule/Override وجود ندارد.

#### تفکیک آمادگی

- آماده برای برداشت عادی: بله (حساب‌های 3/4 ACTIVE با ماندهٔ 150/250 و بدون Hold).
- آماده برای آزمون کف مانده: خیر؛ Rule/Override فعالِ مجاز وجود ندارد.

#### محدودیت‌ها

- هیچ Journal برداشت ایجاد نشد؛ آزمون Rule کف مانده همچنان مسدود است.
- Ruleهای زمان‌مند، Overdraft و هم‌زمانی آزمون‌نشده‌اند.

### 18.35 برگشت کامل واریز بدون کارمزد (Reversal) — 2026-11-21

#### منبع شواهد

`docs/opencode-reports/REVERSAL_DEPOSIT_RESULT.md`

#### دامنه

فقط برگشت کاملِ یک واریز (DEPOSIT) با وضعیت `COMPLETED` و بدون کارمزد، از مسیر جدید `POST /api/v1/transactions/{id}/reversals`. برگشت برداشت، برگشت انتقال، برگشت جزئی و برگشت واریز دارای کارمزد خارج از دامنه‌اند و هیچ تغییری در Transfer/Withdrawal انجام نشد.

#### مبنا و فایل‌های تغییرکرده

- SHA مبدا: `08b8e37a1aea10998b54e3de1a49096ea806dc93` (درخت قبل از شروع تمیز بود؛ HEAD تغییر نکرد).
- فایل‌های جدید: `src/application/reversalservice.{h,cpp}`، `src/web/reversalcontroller.{h,cpp}`.
- فایل‌های ویرایش‌شده: `src/application/contracts/itransactionrepository.h`، `src/application/contracts/ijournalrepository.h`، `src/infrastructure/repository/transactionrepository.{h,cpp}`، `src/infrastructure/repository/journalrepository.{h,cpp}`، `src/web/httprouter.{h,cpp}`، `src/main.cpp`، `CMakeLists.txt`.

#### Build

`cmake --build /home/it4850/Projects/build-CoreBanking-Desktop-Debug -j2` → موفق (`[100%] Built target CoreBanking`). هیچ reconfigure یا تغییر Kit/نوع Build انجام نشد.

#### رفتار پیاده‌سازی‌شده

- Idempotency: قفل Advisory روی کلید، سپس Lookup/Replay با fingerprint `sha256("REVERSAL\n" + originalId)`.
- قفل `FOR UPDATE` روی سطر تراکنش اصلی پیش از اعتبارسنجی، تا دو کلید متفاوت نتوانند هم‌زمان دو برگشت بسازند.
- شرط‌های برگشت‌پذیری: اصلی از نوع `DEPOSIT`، وضعیت `COMPLETED`، بدون کارمزد، و Journal اصلی `POSTED` با دو سطر متوازن و مجموع برابر مبلغ.
- تراکنش جدید `REVERSAL` با `reverses_transaction_id`؛ گذار `INITIATED → PROCESSING → COMPLETED`؛ Journal معکوس (جابه‌جایی بدهکار/بستانکار سطرهای Journal اصلی)؛ وضعیت اصلی در پایان `COMPLETED → REVERSED`.
- اثر مالی معکوس واریز: بده‌کار سمت بدهی مشتری (`applyWithdrawalDecrement`) و بستانکار سرفصل تسویه (`applyWithdrawalLedgerDeltas` با ledgerهای Journal اصلی)؛ بررسی موجودی `ledger_balance − active_holds − minimum ≥ amount` بدون Overdraft و بدون آزادسازی Hold.
- ردهای کسب‌وکاری (موجودی ناکافی/نبود مانده) یک تراکنش `REVERSAL` با وضعیت `REJECTED` می‌سازند و تراکنش اصلی را `COMPLETED` نگه می‌دارند (هم‌خانواده Withdrawal). موارد ناموجود/غیرقابل‌برگشت/ناپیوسته بدون تراکنش برگشت و بدون اثر مالی رد می‌شوند.

#### عملیات API انجام‌شده (روی حساب اختصاصی 5)

| سناریو | نتیجه |
|---|---|
| برگشت موفق واریز 120 (تراکنش 8) | `201`، تراکنش 9 `REV-1795237616001-30B8A449` COMPLETED |
| Replay همان کلید روی تراکنش 8 | `201` با همان نتیجهٔ ثبت‌شده (تراکنش 9) |
| همان کلید روی تراکنش 1 | `422` `IDEMPOTENCY_KEY_REUSED` |
| برگشت دوگانه با کلید متفاوت روی تراکنش 8 | `422` `TRANSACTION_ALREADY_REVERSED` |
| هم‌زمانی دو کلید روی واریز 50 (تراکنش 10) | فقط یک درخواست موفق (تراکنش 12 `REV-1795238982157-720D3D3A` COMPLETED)؛ درخواست دیگر `422` |
| موجودی ناکافی: واریز 80 + Hold مؤثر 1 (تراکنش 11) | `422` `INSUFFICIENT_AVAILABLE_FUNDS`؛ تراکنش 13 REJECTED |
| تراکنش 999999 ناموجود | `422` `ORIGINAL_TRANSACTION_NOT_FOUND` |
| تراکنش غیر واریز (تراکنش 3) | `422` `TRANSACTION_NOT_REVERSIBLE` |

#### شناسه‌های تجاری ایجادشده

- Customer: 4 (`3293306570`)؛ Account: 5 (`1000000000060`).
- واریزهای fixture: تراکنش 8 (`DEP-1795237593744-3ADB5EE6`، 120)، تراکنش 10 (`DEP-1795237669582-3532A267`، 50)، تراکنش 11 (`DEP-1795237669600-BBD2726E`، 80).
- برگشت‌ها: تراکنش 9 (`REV-1795237616001-30B8A449`، COMPLETED، معکوس 8)، تراکنش 12 (`REV-1795238982157-720D3D3A`، COMPLETED، معکوس 10)، تراکنش 13 (`REV-1795239016548-7AC13C8B`، REJECTED `INSUFFICIENT_AVAILABLE_FUNDS`، معکوس 11).
- Hold: 1 (`rev-test`، مبلغ 1، ACTIVE).
- Journalهای برگشت POSTED: 8 (تراکنش 9) و 11 (تراکنش 12)؛ Journal اصلی 7 دست‌نخورده.

#### تأیید SELECT (فقط `corebanking_reader`)

- تراکنش‌های 8/10 `REVERSED`؛ برگشت‌های 9/12 `COMPLETED`؛ تراکنش 11 `COMPLETED`؛ تراکنش 13 `REJECTED`.
- دقیقاً یک برگشت `COMPLETED` به ازای هر تراکنش اصلی (`{8:1, 10:1, 11:0}`).
- Journalهای برگشت معکوس و POSTED (خط 1 دارایی بستانکار، خط 2 بدهی/حساب بدهکار).
- ماندهٔ نهایی حساب 5: `ledger_balance=80`، `available_balance=80` (Cache؛ Hold 1 جداگانه `currently_blocked_amount=1`).
- `ledger_account_balance`: دارایی 1 `debit=1750 / credit=170 / balance=1580`؛ بدهی 2 `debit=185.12345678 / credit=1765.12345678 / balance=-1580` (توازن حفظ شد).

#### اجرانشده‌ها

- کفِ ماندهٔ فعال (Rule/Override) آزمون نشد؛ جدول‌های Rule خالی‌اند و API مجاز ساخت Rule وجود ندارد؛ بررسی موجودی با `minimum` واقعیِ صفر اجرا شد.
- مسیرهای شکست زیرساختی (Fault Injection)، `CommitOutcomeUnknown`، Rollback ناموفق/میانی و بازیابی پس از Commit نامعلوم در runtime آزمون نشدند؛ فقط در کد پیاده‌سازی شده‌اند.
- کامپایل fakeهای `tests/deposit_orchestration_test.cpp` و `tests/withdrawal_orchestration_test.cpp` پس از افزودن متدهای pure virtual جدید به interfaceها انجام شد: هر دو fake با stub برای متدهای `ITransactionRepository` (`findByIdForUpdate`، `findSuccessfulReversalForTransaction`، `findFeeForTransaction`) و `IJournalRepository` (`readPostedJournalLinesForTransaction`، `createReversalEntries`) تطبیق داده شدند و با پرچم‌های موجود Build تا مرحلهٔ object کامپایل شدند (خروجی `0`)، بدون reconfigure. **لینک و اجرای باینری تست انجام نشد**، چون این فایل‌ها بخشی از `CMakeLists.txt` نیستند و هدف تستی در CMake موجود وجود ندارد.

#### محدودیت‌ها

- دامنه فقط برگشت کامل واریز `COMPLETED` بدون کارمزد؛ واریز دارای کارمزد با `TRANSACTION_HAS_FEES` رد می‌شود (بدون سناریوی آزمون).
- Overdraft فعال نیست و مسیر نیازمند تسویه با `OVERDRAFT_SETTLEMENT_NOT_CONFIGURED` رد می‌شود.
- `available_balance` Cache کهنه‌شونده است و تصمیم مالی برگشت بر آن بنا نشده.
- هم‌زمانی: فقط یک درخواست موفق شد؛ اما رقابت واقعیِ دو تراکنش مستقل PostgreSQL روی قفل ردیف آزمون نشد (سرور تک‌ریسمانی با Connection مشترک است و هم‌پوشانی تراکنشی واقعی را اثبات نمی‌کند).
- DDL/Migration، SQL نوشتنی، Fault Injection و عملیات Git انجام نشد.

### 18.36 هستهٔ داخلی برگشت کامل برداشت (بدون مسیر HTTP) — 2026-11-21

#### منبع شواهد

این گزارش مستقیم از اجرای همین مرحله است؛ گزارش جداگانه‌ای در `opencode-reports/` ساخته نشد.

#### دامنه و مبنا

- SHA مبدأ: `209329ac80d6c0f826c46219399367f6da9da096` (HEAD بدون تغییر؛ درخت قبل از شروع تمیز بود؛ تغییرات commit نشده‌اند).
- فقط برگشت کامل `WITHDRAWAL` در وضعیت `COMPLETED`، بدون کارمزد و بدون مصرف اضافه‌برداشت. طراحی مرجع تأیید تسویه، API جدید، برگشت جزئی و Transfer خارج از دامنه‌اند.
- مسیر HTTP `POST /api/v1/transactions/{id}/reversals` بدون تغییر و همچنان فقط برگشت واریز را می‌پذیرد؛ شاخهٔ داخلی از مسیر HTTP یا پرچم بدنه قابل‌فراخوانی نیست.

#### فایل‌های تغییرکرده

- `src/application/reversalservice.{h,cpp}`: افزودن `reverseWithdrawal(...)` (داخلی) و `reverseInternal(originalId, key, reversingWithdrawal, authorization)`؛ `reverse(...)` به‌عنوان ورودی HTTP فقط واریز باقی ماند. **پیش‌شرط صریح صلاحیت `WithdrawalReversalAuthorization` (شناسهٔ برداشت + granted) از فراخوانندهٔ داخلی دریافت و پیش از هر ثبت مالی بررسی می‌شود.** اعتبارسنجی جهت/مبلغ/توزیع برداشت فقط داخل شاخهٔ برداشت (gate شده با `reversingWithdrawal`) و افزودن helperهای `normalizeDecimal`/`decimalEquals` برای مقایسهٔ NUMERIC بدون floating point. **Fingerprint شاخهٔ برداشت با پیشوند متمایز `REVERSAL_WITHDRAWAL\n` ساخته می‌شود؛ برگشت واریز fingerprint تاریخی `SHA-256("REVERSAL\n" + originalId)` را حفظ می‌کند و نوع `REVERSAL` و دامنهٔ کلید idempotency تغییر نکرده است.**
- `src/application/contracts/ijournalrepository.h`: متد pure virtual جدید `findSettlementLedgerById(ledgerAccountId, currencyId)` → `SettlementLedgerLookupResult`.
- `src/infrastructure/repository/journalrepository.{h,cpp}`: پیاده‌سازی `findSettlementLedgerById` (ASSET + ACTIVE + is_postable + منطبق بر ارز، `FOR SHARE`).
- `tests/reversal_withdrawal_orchestration_test.cpp`: تست سرویس جدید (۱۵ سناریو).
- `tests/deposit_orchestration_test.cpp`، `tests/withdrawal_orchestration_test.cpp`: stub برای متد جدید interface.

#### Build و تست

- `cmake --build /home/it4850/Projects/build-CoreBanking-Desktop-Debug -j2` → موفق (`[100%] Built target CoreBanking`). بدون reconfigure/تغییر Kit/نوع Build.
- تست سرویس جدا از CMake با همان زیرساخت Qt5 لینک و اجرا شد:
  `g++ -std=gnu++17 -g -fPIC $(pkg-config --cflags Qt5Core Qt5Sql Qt5Network) tests/reversal_withdrawal_orchestration_test.cpp src/application/reversalservice.cpp src/application/transactionservice.cpp src/domain/transaction.cpp $(pkg-config --libs Qt5Core Qt5Sql Qt5Network) -o /tmp/opencode/reversal_withdrawal_orchestration_test`
  سپس اجرا: خروجی `All reversal withdrawal orchestration tests passed` و exit `0`.
- object-compile fakeهای واریز/برداشت پس از تغییر interface: هر دو exit `0`.

#### رفتار پیاده‌سازی‌شده (شاخهٔ برداشت)

- **صلاحیت (پیش‌شرط صریح):** فراخوانندهٔ داخلی باید تأیید برگشت کامل را برای همان شناسهٔ برداشت بدهد؛ نبود تأیید با `REVERSAL_NOT_AUTHORIZED` و تأیید برای شناسهٔ دیگر با `REVERSAL_AUTHORIZATION_MISMATCH` پیش از هر ثبت مالی (و پیش از قفل سطر اصل) رد می‌شوند. صلاحیت از `COMPLETED`، مانده یا تنظیمات امروز استنتاج نمی‌شود.
- **اعتبارسنجی حسابداری:** شکل Journal اصلی POSTED (دقیقاً دو قلم، جهت بدهکار بدهی مشتری + بستانکار دارایی تسویه، هر دو برابر مبلغ اصل در ارز تراکنش، حساب مشتری و سرفصل‌های متمایز) با NUMERIC نرمال‌شده بدون floating point بررسی می‌شود؛ اما این شکل **مدرک عدم مصرف اضافه‌برداشت نیست** و جای تأیید صلاحیت را نمی‌گیرد.
- سرفصل تسویه از Journal تاریخی با `findSettlementLedgerById` تأیید می‌شود (نه تنظیمات امروز)؛ عدم تطابق با `SETTLEMENT_LEDGER_NOT_POSTABLE` رد و شکست lookup با `SETTLEMENT_LEDGER_LOOKUP_FAILED`.
- اثر: Journal معکوس (درآوردن جابه‌جایی بدهکار/بستانکار)، قلم تراکنش `DESTINATION`، افزایش ماندهٔ دفتری با `applyDepositIncrement` و `applyLedgerDeltas` (بدهکار تسویه / بستانکار مشتری). Hold تغییر نمی‌کند و کنترل کف مانده/کفایت وجه روی این ثبت افزایشی اجرا نمی‌شود.
- همان ترتیب قفل/ثبت در همان UnitOfWork: قفل کلید → replay → تأیید صلاحیت → قفل اصل → حساب/مانده → Holdها → ماندهٔ سرفصل‌ها به ترتیب شناسه. همان کلید+اصل نتیجهٔ قبلی را برمی‌گرداند حتی اگر اصل اکنون `REVERSED` باشد (بدون احراز دوبارهٔ صلاحیت)؛ همان کلید+اصل دیگر conflict؛ کلید تازه روی اصل `REVERSED` بدون ثبت دوم رد می‌شود. اصل پس از تکمیل REVERSAL و پیش از Commit به `REVERSED` می‌رود و مبلغ/Journal اصلی دست‌نخورده می‌ماند. رفتار برگشت واریز (شاخهٔ `reverse`) تغییر نکرده است.
- **مرز HTTP در replay:** چون fingerprint برداشت از fingerprint واریز متمایز است، فراخوانی `reverse(...)` (ورودی HTTP فقط‌واریز) با همان شناسهٔ برداشت و همان کلیدی که یک برگشت برداشت با آن ثبت شده، دیگر نتیجهٔ برداشت را بازپخش نمی‌کند؛ مقایسهٔ fingerprint در `TransactionService` واقعی به `IDEMPOTENCY_KEY_REUSED` می‌رسد (بدون بازگشت نتیجهٔ برداشت، بدون ثبت مالی دوم و بدون Commit دوم). Replay داخلی `reverseWithdrawal` با همان کلید/برداشت بدون تأیید مجدد همچنان موفق است و برگشت واریزِ دارای fingerprint تاریخی `REVERSAL\n` همان‌طور بازپخش می‌شود.

#### سناریوهای تست اجراشده (fake UoW، ۱۵ مورد، exit 0)

- برگشت موفق برداشت 100: افزایش دقیق 100 (`applyDepositIncrement`)، جهت Journal معکوس (بدهکار دارایی/بستانکار بدهی)، DESTINATION (نه SOURCE)، `applyLedgerDeltas` (بدهکار تسویه=4/بستانکار مشتری=1)، عدم تغییر Hold، عدم اجرای `checkWithdrawalFunds`، وضعیت REVERSAL `INITIATED→PROCESSING→COMPLETED` و اصلی `REVERSED`، و Commit.
- Replay همان کلید/اصل (اصل اکنون `REVERSED`) بدون تأیید صلاحیت نتیجهٔ ثبت‌شده را برمی‌گرداند؛ conflict کلید یکسان برای اصل دیگر؛ رد کلید دوم روی اصل `REVERSED`؛ برداشت کارمزددار (`TRANSACTION_HAS_FEES`)؛ Journal جهت اشتباه (`ORIGINAL_JOURNAL_INVALID`)؛ Journal چندگانه (`ORIGINAL_JOURNAL_INVALID`)؛ سرفصل تسویه غیرقابل ثبت (`SETTLEMENT_LEDGER_NOT_POSTABLE`)؛ ورودی برداشت روی اصل واریز (`TRANSACTION_NOT_REVERSIBLE`)؛ ورودی HTTP (`reverse`) روی اصل برداشت (`TRANSACTION_NOT_REVERSIBLE`)؛ حفظ برگشت واریز بدون رگرسیون (decrement/SOURCE فاند-check/`applyWithdrawalLedgerDeltas`).
- **بدون تأیید** → رد `REVERSAL_NOT_AUTHORIZED` و **تأیید برای شناسهٔ دیگر** → رد `REVERSAL_AUTHORIZATION_MISMATCH`؛ در هر دو، هیچ ثبت مالی انجام نمی‌شود (بدون قفل سطر اصل، بدون تراکنش/Journal/تغییر مانده، اصل دست‌نخورده و rollback تمیز).
- **مرز HTTP در replay:** ثبت داخلی برگشت برداشت با تأیید معتبر (تأیید stamp شدن fingerprint متمایز روی رکورد ساخته‌شده) و سپس `reverse(...)` با همان شناسه/کلید → `IDEMPOTENCY_KEY_REUSED` از مقایسهٔ fingerprint در `TransactionService` واقعی، بدون بازگشت نتیجهٔ برداشت و بدون ثبت مالی/Commit دوم. **Replay واریز با fingerprint تاریخی `REVERSAL\n`** → همچنان Completed بدون تراکنش/Journal جدید.

#### اجرانشده‌ها و محدودیت‌ها

- این تغییر فقط **پیش‌شرط صلاحیت قرارداد داخلی** را صریح می‌کند؛ شاهد تاریخی تازه‌ای برای «مصرف/عدم مصرف اضافه‌برداشت» ایجاد نمی‌کند و هیچ ذخیره‌سازی جدیدی ندارد. مرجع صدور تأیید در محیط تولید و فعال‌سازی HTTP خارج از دامنه‌اند.
- هیچ درخواست HTTP مالی، SQL نوشتنی، DDL/Migration، تغییر دادهٔ موجود یا عملیات Git انجام نشد؛ دیتابیس دست‌نخورده است.
- تست fake تأیید PostgreSQL، رقابت قفل‌ها یا آمادگی انتشار نیست؛ بازیابی Commit نامعلوم و Fault Injection اجرا نشد.
- مسیر HTTP برگشت برداشت فعال نشده است؛ برگشت واریز دارای کارمزد، برگشت انتقال و برگشت جزئی باقی‌مانده‌اند.

### 18.37 استعلام خواندنی یک تراکنش (هستهٔ داخلی، بدون مسیر HTTP) — 2026-11-22

#### دامنه و مبنا

- SHA مبدأ: `a707abd85149fd53ff35a3cb55ccbc8a5b041e1f` (HEAD تمیز؛ تغییرات commit نشده‌اند).
- فقط «استعلام خواندنی یک تراکنش با شناسه». صورتحساب، استعلام سند (Journal)، دفتر کل، تراز آزمایشی و هر تغییر در Reversal خارج از دامنه‌اند.
- مسیر `POST /api/v1/transactions/{id}/reversals` دست‌نخورده ماند؛ هیچ route جدیدی ثبت نشد.

#### مانع HTTP (کنترل دسترسی)

- در پروژه هیچ لایهٔ احراز هویت/مجوز وجود ندارد (Router بدون middleware، همهٔ GETها بازند، `HttpServer` روی `Any` گوش می‌دهد)؛ مستند `HOLD_API_DESIGN.md` صراحتاً «لایه احراز هویت/مجوز در پروژه وجود ندارد» را ثبت کرده است. شناسهٔ تراکنش مجوز دسترسی نیست و هیچ سازوکار قابل اتکایی برای کنترل دسترسی در سطح تراکنش یا مالکیت حساب وجود ندارد.
- بنابراین طبق rule مصوب، **GET ثبت نشد**؛ سیاست دسترسی جدید یا bypass آزمایشی ساخته نشد. فقط هستهٔ خواندنی داخلی پیاده و آزمون شد. فعال‌سازی `GET /api/v1/transactions/{id}` به طراحی/تأیید مستقل لایهٔ دسترسی موکول است.

#### فایل‌های تغییرکرده

- `src/application/transactionqueryservice.{h,cpp}` (جدید): `TransactionQueryService::queryById(id)` روی `ITransactionRepository&`؛ استفادهٔ مجدد از `findById` موجود (SELECT پارامتری بدون `FOR UPDATE` و بدون مسیر idempotency مالی). خروجی `TransactionQueryResult` فقط شامل فیلدهای مجاز است: `id`, `transactionNumber`, `type`, `status`, `amount`, `currencyId`, `reversesTransactionId` (فقط برای REVERSAL) و زمان‌های `initiatedAt`/`completedAt`/`createdAt`/`updatedAt`. `idempotency_key`، `request_fingerprint`، `result_code`/`result_message`، `description`، `reference_number`، `channel` و جزئیات حساب طرف مقابل افشا نمی‌شوند. وضعیت `REVERSED` اصل همان‌طور که ثبت شده برمی‌گردد و با رکورد مستقل `REVERSAL` یکی نمی‌شود.
- `tests/transaction_query_service_test.cpp` (جدید): تست سرویس با fake `ITransactionRepository` (۶ سناریو).
- `CMakeLists.txt` (تغییریافته): ثبت `src/application/transactionqueryservice.h` و `src/application/transactionqueryservice.cpp` در `add_executable(CoreBanking ...)` (بلافاصله پس از `src/application/transactionservice.cpp`). این تنها تغییر build است؛ سرویس همچنان از `main.cpp`/Router تزریق نمی‌شود (کد در باینری بدون استفاده، اما واقعاً کامپایل و لینک می‌شود).

#### شاهد ۱ — Build برنامه (target اصلی، با کامپایل و لینک سرویس جدید)

- `cmake --build /home/it4850/Projects/build-CoreBanking-Desktop-Debug -j2` → `Configuring done`، `Generating done`، `Building CXX object .../src/application/transactionqueryservice.cpp.o`، `Linking CXX executable CoreBanking`، `[100%] Built target CoreBanking`. بازتولید خودکار CMake صرفاً به‌خاطر همین ثبت در `CMakeLists.txt` و طبق مجوز این مرحله انجام شد؛ `cmake -S` یا دایرکتوری جدید استفاده نشد.
- **تأیید کامپایل و لینک فایل جدید:** object فایل `CMakeFiles/CoreBanking.dir/src/application/transactionqueryservice.cpp.o` ساخته شد (`-rw-r--r--`, 648496 بایت) و نماد `TransactionQueryService::queryById(long long)` با نوع `T` در باینری `CoreBanking` وجود دارد (`nm -C CoreBanking`).

#### شاهد ۲ — تست مستقل سرویس با fake Repository (کامپایل و اجرای مستقل)

- لینک مستقل (فقط Qt5Core؛ خارج از target اصلی):
  `g++ -std=gnu++17 -g -fPIC $(pkg-config --cflags Qt5Core) tests/transaction_query_service_test.cpp src/application/transactionqueryservice.cpp src/domain/transaction.cpp $(pkg-config --libs Qt5Core) -o /tmp/opencode/transaction_query_service_test`
- اجرا: خروجی `All transaction query service tests passed` و exit `0` (۶ سناریو).
- سناریوها (fake `ITransactionRepository`، ۶ مورد):
  - شناسهٔ نامعتبر (`0` و منفی) → `Invalid` با `INVALID_TRANSACTION_ID` و **بدون فراخوانی Repository**.
  - رکورد ناموجود → `NotFound` با `TRANSACTION_NOT_FOUND`.
  - خطای Repository → `Failed` با `TRANSACTION_LOOKUP_FAILED` و پیام خطا؛ بدون افشای فیلدهای تراکنش.
  - نگاشت فیلدهای واریز کامل (id/شماره/نوع/وضعیت/مبلغ/ارز/زمان‌ها)، `reversesTransactionId==0`، و عدم سطح‌سازی `result_code`/`result_message`/fingerprint/idempotency.
  - اصل `REVERSED` → وضعیت `REVERSED` همان‌طور ثبت‌شده برمی‌گردد (`type` خودش، بدون ادغام با REVERSAL).
  - رکورد `REVERSAL` → `type==REVERSAL` و `reversesTransactionId` برابر شناسهٔ اصل، با شناسهٔ خودش.

#### شاهد ۳ — SELECT مستقیم read-only (نقش `corebanking_reader`)

- `SELECT` روی `public.transaction` (فیلدهای whitelist) برای سه نمونهٔ موجود: تراکنش عادی `id=1` (`DEPOSIT/COMPLETED`, مبلغ 1000, `reverses=NULL`)؛ اصل برگشت‌خورده `id=8` (`DEPOSIT/REVERSED`, مبلغ 120, `reverses=NULL`)؛ و رکورد مستقل `REVERSAL` `id=9` (`REVERSAL/COMPLETED`, مبلغ 120, `reverses=8`). این داده‌ها تأیید می‌کنند اصل `REVERSED` ردیف جداگانه‌ای است و `reverses_transaction_id` فقط روی ردیف `REVERSAL` است؛ منطبق با نگاشت سرویس.
- هیچ fixture با درخواست مالی ساخته نشد؛ فقط دادهٔ موجود خوانده شد.

#### اجرانشده‌ها و محدودیت‌ها

- مسیر HTTP `GET /api/v1/transactions/{id}` پیاده/فعال نشده (به‌دلیل نبود لایهٔ کنترل دسترسی). هیچ GET مجاز/غیرمجاز روی localhost اجرا نشد.
- صورتحساب، استعلام سند، دفتر کل و تراز آزمایشی همچنان وجود ندارند و شروع نشده‌اند.
- هیچ SQL نوشتنی، DDL/Migration، تغییر داده، fault injection، درخواست HTTP مالی یا Git write انجام نشد.
- تست fake تأیید PostgreSQL یا آمادگی انتشار نیست؛ رفتار سرویس واقعی روی QPSQL با دسترسی HTTP آزمون نشده است.

### 18.38 صورتحساب خواندنی یک حساب (هستهٔ داخلی، بدون مسیر HTTP) — 2026-11-22

#### دامنه و مبنا

- SHA مبدأ: `b8c11b2caa1527144ac50f0a53f03bd362c0a760` (HEAD تمیز در آغاز؛ تغییرات commit نشده‌اند).
- فقط «صورتحساب خواندنی یک حساب». استعلام سند (Journal)، دفتر کل، تراز آزمایشی، تغییر Reversal و فعال‌سازی HTTP خارج از دامنه‌اند.
- قرارداد هستهٔ داخلی: `AccountStatementService::query(accountId, from, to)` با بازهٔ نیمه‌باز `[from,to)` روی `completed_at` و اعتبارسنجی `accountId` مثبت، تاریخ معتبر و `from < to`.
- خروجی = **گردش خواندنی** (turnover)، نه بازسازی ماندهٔ تاریخی: `openingBalance`/`closingBalance` صریحاً `unavailable` و خالی‌اند (هرگز جعل نمی‌شوند) و `balanceAfter` هیچ‌گاه تولید نمی‌شود؛ `account_balance` فقط ماندهٔ جاری است و برای تاریخ قابل استفاده نیست. مجموع‌ها (`totalCredits`/`totalDebits`) روی ردیف‌های گنجانده‌شده جمع می‌شوند.

#### تصمیمات قرارداد (استخراج‌شده از کد واقعی)

- **معنای direction اثبات شد** (نه حدس SOURCE/DESTINATION): از منطق واقعی `depositservice` (`appendDestinationEntry` + `applyDepositIncrement`)، `withdrawalservice` (`appendSourceEntry` + `applyWithdrawalDecrement`)، `reversalservice` (برگشت برداشت → `DESTINATION`/increment؛ برگشت واریز → `SOURCE`/decrement) و `transferservice` (مبدأ `SOURCE`، مقصد `DESTINATION`). پس `DESTINATION` = ورود وجه (Credit) و `SOURCE` = خروج وجه (Debit).
- **فیلتر وضعیت/نوع:** فقط وضعیت‌های دارای اثر مالی ثبت‌شده گنجانده می‌شوند: `COMPLETED` و اصل `REVERSED` (که پیش از برگشت `COMPLETED` بوده و اثر مالی خود را ثبت کرده است). `INITIATED`, `PROCESSING`, `FAILED`, `REJECTED`, `CANCELLED` (بدون اثر ثبت‌شده) و `FEE` صریحاً مستثنا هستند. `REVERSAL` و اصل `REVERSED` دو ردیف مستقل‌اند و هرکدام دقیقاً یک‌بار با زمان تکمیل خودشان شمرده می‌شوند؛ اصل حذف یا با برگشت ادغام/خالص نمی‌شود. وضعیت سطح خروجی، وضعیت جاری تراکنش است (`REVERSED` برای اصل) ولی مبلغ/جهت/زمان/ردیف تغییر نمی‌کنند.
- **پیش‌شرط ثبت مالی اصل REVERSED (تأیید از مسیر Reversal بدون تغییر آن):** `reversalservice` فقط وقتی ادامه می‌دهد که اصل `COMPLETED` باشد (نگهبان `original.getStatus() != COMPLETED` → `TRANSACTION_NOT_COMPLETED`، «Only a COMPLETED deposit can be reversed») و در پایان گذار `COMPLETED → REVERSED` را با `expectedStatus == COMPLETED` انجام می‌دهد. `TransactionRepository::updateStatus` مقدار `setCompletedAt` را فقط برای `COMPLETED/REJECTED/FAILED/CANCELLED` فعال می‌کند و برای `REVERSED` `completed_at` را دست‌نخورده نگه می‌دارد؛ بنابراین `completed_at` اصل همان زمان تکمیل اصلی است و به‌عنوان زمان اثر مالی اصل معتبر است.
- **عدم افشا:** ردیف فقط `transactionId`, `transactionNumber`, `transactionType`, `status`, `amount`, `currencyId`, `occurredAt`, `direction` را دارد. `idempotency_key`, `request_fingerprint`, `result_code`/`result_message`, `description`/`reference_number`/`channel` و جزئیات طرف مقابل ساختاراً در `AccountEntryRow`/`AccountStatementRow` نیستند.
- **چندارز:** هر entry گنجانده‌شده با ارز متفاوت از حساب → `CURRENCY_MISMATCH` صریح (وضعیت `CurrencyMismatch`) بدون ردیف.
- **مسیر فقط‌خواندنی:** SELECT پارامتری بدون `FOR UPDATE`؛ بدون مسیر idempotency، تغییر داده یا قفل. جمع‌بندی مبالغ با scale ثابت 1e8 درون‌سرویس انجام شد (بدون float/decimal و بدون تغییر Schema).

#### فایل‌های تغییرکرده

- `src/application/accountstatementservice.{h,cpp}` (جدید): `AccountStatementService::query` با وابستگی به `IAccountStateRepository` (وجود حساب + ارز از طریق `findCurrencyById`) و `ITransactionRepository`. منطق کسب‌وکار: اعتبارسنجی، بازهٔ نیمه‌باز (بازفیلتر در سرویس مستقل از pushdown)، فیلتر وضعیت/نوع، direction، جمع scale ثابت و رد چندارز.
- `src/application/contracts/itransactionrepository.h` (تغییریافته): افزودن `AccountEntryRow`, `AccountEntryListResult` و متد pure-virtual `findAccountEntries(accountId, from, to)` (فقط whitelist؛ بدون فیلد حساس).
- `src/infrastructure/repository/transactionrepository.{h,cpp}` (تغییریافته): پیاده‌سازی `findAccountEntries` با JOIN پارامتری `transaction_entry`→`transaction`، فیلتر `account_id` و `completed_at` در `[from,to)`، مرتب‌سازی `completed_at, id, sequence_no`، بدون `FOR UPDATE`.
- `tests/deposit_orchestration_test.cpp`, `tests/withdrawal_orchestration_test.cpp`, `tests/reversal_withdrawal_orchestration_test.cpp`, `tests/transaction_query_service_test.cpp` (تغییریافته): افزودن override جدید `findAccountEntries` به چهار fake موجود `ITransactionRepository` (برای سازگاری با قرارداد افزوده‌شده).
- `tests/account_statement_service_test.cpp` (جدید): تست سرویس با fake (۱۴ تابع آزمون).
- `CMakeLists.txt` (تغییریافته): ثبت `src/application/accountstatementservice.h` و `src/application/accountstatementservice.cpp` در `add_executable(CoreBanking ...)` (بلافاصله پس از `src/application/transactionqueryservice.cpp`). تنها تغییر build است؛ سرویس از `main.cpp`/Router تزریق نمی‌شود (بدون مسیر HTTP).

#### شاهد ۱ — Build برنامه (target اصلی، با کامپایل و لینک سرویس جدید)

- `cmake --build /home/it4850/Projects/build-CoreBanking-Desktop-Debug -j2` → `Configuring done`، `Generating done`، `Building CXX object .../src/application/accountstatementservice.cpp.o`، بازکامپایل `transactionrepository.cpp.o`، `Linking CXX executable CoreBanking`، `[100%] Built target CoreBanking`. بازتولید خودکار CMake صرفاً به‌خاطر ثبت در `CMakeLists.txt` انجام شد؛ `cmake -S` یا دایرکتوری build جدید استفاده نشد و خروجی پیکربندی به همان دایرکتوری موجود منتقل شد.

#### شاهد ۲ — تست مستقل سرویس با fake Repository (کامپایل و اجرای مستقل)

- لینک مستقل (فقط Qt5Core؛ خارج از target اصلی):
  `g++ -std=gnu++17 -g -fPIC $(pkg-config --cflags Qt5Core) tests/account_statement_service_test.cpp src/application/accountstatementservice.cpp $(pkg-config --libs Qt5Core) -o /tmp/opencode/account_statement_service_test`
- اجرا: خروجی `All account statement service tests passed` و exit `0` (۱۴ تابع آزمون).
- سناریوها (fake `IAccountStateRepository` و `ITransactionRepository`):
  ۱) `accountId` نامعتبر (`0`/منفی) → `InvalidInput` بدون رسیدن به Repository؛ ۲) بازهٔ نامعتبر/فارغ و `from >= to`/`from == to`؛ ۳) حساب ناموجود → `NotFound`ٔ `ACCOUNT_NOT_FOUND`؛ ۴) خطای lookup حساب → `ACCOUNT_LOOKUP_FAILED` و خطای Repository → `STATEMENT_LOOKUP_FAILED` با پیام خطا؛ ۵) بازهٔ خالی → `Ok` با صفر؛ ۶) مرتب‌سازی پایدار (time, id) و فیلتر بازهٔ نیمه‌باز؛ ۷) حذف `INITIATED/PROCESSING/FAILED/REJECTED/CANCELLED/FEE`؛ ۸) direction صحیح برای Deposit/Withdrawal/Transfer؛ ۹) اصل `REVERSED` + `REVERSAL` به‌صورت دو ردیف مستقل و هرکدام دقیقاً یک‌بار (credit ۱۲۰ + debit ۱۲۰، بدون حذف/خالص‌کردن)؛ ۱۰) **رگرسیون مرز دوره:** واریز ۱۲۰ در دورهٔ اول و برگشت دقیقاً روی مرز شروع دورهٔ دوم — قبل و بعد از برگشت، دورهٔ اول فقط بستانکار ۱۲۰، دورهٔ دوم فقط بدهکار ۱۲۰، و بازهٔ شامل هر دو دو ردیف مستقل با بستانکار ۱۲۰ و بدهکار ۱۲۰؛ ۱۱) چندارز/ناسازگاری ارز → `CURRENCY_MISMATCH`؛ ۱۲) whitelist بدون افشای فیلدهای حساس؛ ۱۳) ماندهٔ unavailable و جمع decimal مقیاس‌دار `120.50`/`5.12345678`.

#### شاهد ۳ — SELECT مستقیم read-only (نقش `corebanking_reader`)

- `SELECT` JOIN پارامتری‌شکل (بدون `FOR UPDATE`) روی `transaction_entry`→`transaction` با پنجرهٔ `2026-01-01` تا `2027-01-01` برای حساب `5` (`account_number 1000000000060`، `currency_id 1`): ۵ ردیف برگشت — `tx8` DEPOSIT/REVERSED/DESTINATION/120؛ `tx9` REVERSAL/COMPLETED/SOURCE/120 (`reverses=8`)؛ `tx10` DEPOSIT/REVERSED/DESTINATION/50؛ `tx11` DEPOSIT/COMPLETED/DESTINATION/80؛ `tx12` REVERSAL/COMPLETED/SOURCE/50 (`reverses=10`). اعمال قواعد سرویس → **۵ ردیف** (`tx8` Credit 120، `tx9` Debit 120، `tx10` Credit 50، `tx11` Credit 80، `tx12` Debit 50)، `totalCredits=250`، `totalDebits=170`. شاهد نگهداری زمان اصل: `completed_at` اصل‌های REVERSED (`tx8`=08:36:33، `tx10`=08:37:49) با زمان تکمیل خودشان است و با زمان REVERSAL (08:36:55 و 08:59:42) یکی نمی‌شود.
- این `SELECT` فقط شاهد read-only دادهٔ موجود است، نه آزمون یکپارچهٔ سرویس روی PostgreSQL و نه شاهد آمادگی انتشار.

#### اجرانشده‌ها و محدودیت‌ها

- مسیر HTTP برای صورتحساب پیاده/فعال نشده (نبود لایهٔ کنترل دسترسی؛ مطابق تصمیم 18.37). Schema/Database تغییر نکرده و هیچ DML/DDL اجرا نشده است.
- ماندهٔ تاریخی (`opening/closing/balanceAfter`) به‌صورت ساختاری بازسازی نمی‌شود و `unavailable` می‌ماند؛ این محدودیت در مستندات ثبت شد.
- استعلام سند، دفتر کل و تراز آزمایشی همچنان وجود ندارند و شروع نشده‌اند.
- هیچ SQL نوشتنی، تغییر داده، درخواست HTTP مالی یا Git write انجام نشد. تست fake تأیید PostgreSQL نیست؛ رفتار سرویس واقعی روی QPSQL با HTTP آزمون نشده است.

### 18.39 صورتحساب خواندنی یک حساب — تکمیل مسیر HTTP برای کلاینت (2026-11-23)

#### دامنه و مبنا

- SHA مبدأ: `7e33b59231a48f010329a53840cc70842d5731a7` (HEAD و درخت کاری تمیز در آغاز؛ تغییرات commit نشده‌اند).
- فقط فعال‌سازی HTTP صورتحساب خواندنی حساب بر پایهٔ هستهٔ موجود `AccountStatementService` (18.38). قواعد مالی هسته در HTTP تکرار یا تغییر داده نشدند؛ مسیر HTTP استعلام تراکنش و سایر سرویس‌ها دست‌نخورده باقی ماندند.
- بدون احراز هویت/مجوز، بدون DDL/Migration، بدون SQL نوشتنی، بدون تغییر داده و بدون درخواست مالی؛ آزمون فقط روی سرور توسعهٔ محلی `http://localhost:8080` و با دادهٔ موجود، و بازرسی دیتابیس فقط با نقش read-only `corebanking_reader`.

#### قرارداد HTTP تصویب‌شده (مستخرج از کد واقعی)

- `GET /api/v1/accounts/{accountId}/statement?from=...&to=...`
- `accountId`: عدد صحیح مثبت؛ در غیر این صورت `400` با `INVALID_ACCOUNT_ID`.
- `from`/`to`: هرکدام دقیقاً یک‌بار و الزامی (شمارش دستی از روی `QUrlQuery::queryItems(QUrl::FullyDecoded)` به‌دلیل نبود `queryItems(key)` در Qt 5.15). فرمت `YYYY-MM-DDTHH:mm:ss` با بخش ثانیهٔ اختیاری تا ۳ رقم (میلی‌ثانیه)، بدون offset یا `Z` و بدون جداکنندهٔ فاصله — چون ستون `completed_at` از نوع `timestamp without time zone` است و زمان خروجی نباید به‌اشتباه UTC معرفی شود. بازهٔ نیمه‌باز `[from,to)` و `from < to` الزامی است؛ نبود/تکرار/فرمت نامعتبر/`from >= to` → `400` با `INVALID_PERIOD` (یا `MISSING_FROM`/`MISSING_TO`).
- پاسخ‌ها با قالب `ApiResponse`: موفق `{"success":true,"data":{...}}`؛ خطا `{"success":false,"error":{"code":...,"message":...}}`.
- `200` برای حساب موجود حتی با `rows` خالی (مجموع‌ها `"0"`)؛ `404` برای حساب ناموجود (`ACCOUNT_NOT_FOUND`)؛ `500` برای خطای Repository یا ناسازگاری داده با پیام عمومی `Internal server error` (کد پایدار مثل `STATEMENT_LOOKUP_FAILED`/`CURRENCY_MISMATCH`؛ متن SQL هرگز افشا نمی‌شود).
- بدنهٔ موفق: `accountId`, `currencyId`, `from`, `to`, `totalCredits`, `totalDebits` (رشتهٔ اعشاری، نه JSON float), `rows`, و `openingBalance`/`closingBalance` برابر `null` با پرچم‌های `false` (`openingBalanceAvailable`/`closingBalanceAvailable`). هر ردیف فقط `transactionId`, `transactionNumber`, `transactionType`, `status`, `amount` (رشته), `currencyId`, `occurredAt` (زمان بدون timezone، خروجی `yyyy-MM-ddTHH:mm:ss` + `.SSS` فقط وقتی ms≠0) و `direction` (`"Credit"`/`"Debit"`). `balanceAfter` و فیلدهای داخلی/حساس منتشر نمی‌شوند.

#### فایل‌های تغییرکرده

- `src/web/accountstatementcontroller.{h,cpp}` (جدید): `AccountStatementController::getStatement(accountId, query)` با parsing strict زمان (regex)، شمارش پارامترها، نگاشت وضعیت سرویس به HTTP و نگاشت JSON (با `typeToString`/`statusToString` محلی، چون نمونه‌های Repository در فضای نام ناشناس فایل‌محور و غیرقابل استفادهٔ مجددند).
- `src/web/httprouter.{h,cpp}` (تغییریافته): افزودن setter/عضو/شامل `AccountStatementController`؛ مسیر `GET .../statement` داخل بلوک پیشوند `/api/v1/accounts/` و **پیش از** PATCH-status و GET بامشخصهٔ حساب، تا مسیر عمومی آن را نگیرد؛ null-guard مسیر بدون سرویس با `503 STATEMENT_SERVICE_UNAVAILABLE`.
- `src/main.cpp` (تغییریافته): سیم‌کشی `AccountStateRepository(db)` + `TransactionRepository(db)` → `AccountStatementService` → `AccountStatementController` و `router.setAccountStatementController(&...)`؛ لاگ endpoint نمونه.
- `CMakeLists.txt` (تغییریافته): ثبت `src/web/accountstatementcontroller.{h,cpp}` در target.

#### شاهد ۱ — Build برنامه (target اصلی)

- `cmake --build /home/it4850/Projects/build-CoreBanking-Desktop-Debug -j2` → بدون reconfigure دستی؛ کامپایل `accountstatementcontroller.cpp.o`، لینک `CoreBanking` و `[100%] Built target CoreBanking`. (دو خطای میانی `queryItems(QString)`/`items(...)` به `queryItems(QUrl::FullyDecoded)` تصحیح شد.)

#### شاهد ۲ — تست مستقل هسته با fake (اجرای مجدد)

- `g++ -std=c++17 -fPIC tests/account_statement_service_test.cpp src/application/accountstatementservice.cpp $(pkg-config --cflags --libs Qt5Core Qt5Sql) -o /tmp/opencode/account_statement_service_test` → خروجی `All account statement service tests passed` و exit `0` (۱۴ سناریو)؛ بدون رگرسیون روی هستهٔ 18.38.

#### شاهد ۳ — آزمون واقعی HTTP با curl (سرور محلی 8080، دادهٔ موجود حساب 5)

- اجرای سرور از target ساخته‌شده؛ برای هر درخواست HTTP، پاسخ واقعی با `curl` بررسی شد:
  - **موفق:** `curl 'http://localhost:8080/api/v1/accounts/5/statement?from=2026-11-21T00:00:00&to=2026-11-22T00:00:00'` → `200` با `totalCredits="250"`, `totalDebits="170"` و ۵ ردیف؛ اصل `DEPOSIT/REVERSED` (tx8 Credit 120 در 08:36:33.742) و `REVERSAL/COMPLETED` (tx9 Debit 120 در 08:36:55.996) به‌صورت دو ردیف مستقل در زمان‌های خودشان؛ `openingBalance`/`closingBalance = null` با پرچم `false`؛ مبلغ‌ها/جمع‌ها رشته‌ای؛ بدون `balanceAfter`.
  - **بازهٔ خالی:** `from=2026-11-20T00:00:00&to=2026-11-21T00:00:00` → `200` با `rows:[]`، `totalCredits="0"`، `totalDebits="0"`.
  - **ناقص/تکراری:** بدون `from` → `400 MISSING_FROM`؛ بدون `to` → `400 MISSING_TO`؛ دوبار `from`/`to` → `400 INVALID_PERIOD`.
  - **نامعتبر/نیمه‌باز:** `from` با `Z`، با جداکنندهٔ فاصله یا متنی → `400 INVALID_PERIOD`؛ `from > to` و `from == to` → `400 INVALID_PERIOD` («from must be strictly earlier than to»).
  - **حساب ناموجود:** `accounts/999999/statement` → `404 ACCOUNT_NOT_FOUND`.
  - **accountId نامعتبر:** `0`، `-5` و غیرعدد → `400 INVALID_ACCOUNT_ID`.
  - **میلی‌ثانیه:** `from=...T00:00:00.000` پذیرفته شد و خروجی `from` بدون `.000` برگشت (ms=0).
  - **فیلتر نیمه‌باز روی دادهٔ واقعی:** پنجره‌ی `[08:37:00, 08:59:00)` فقط tx10+tx11 را برگرداند (`totalCredits="130"`, `totalDebits="0"`)، بدون tx9/tx12.
- بازرسی read-only (`corebanking_reader`) پیش/پس از آزمون: حساب 5 (`currency_id 1`) دارای ۵ entry در تاریخ مربوط است و `COUNT` تراکنش‌ها (۱۳) و entryها (۱۳) پس از آزمون بدون تغییر ماند؛ endpoint فقط SELECT انجام می‌دهد و هیچ نوشتن داده‌ای ایجاد نشد.

#### اجرانشده‌ها و محدودیت‌ها

- بدون احراز هویت/مجوز؛ endpoint صرفاً برای محیط توسعهٔ محلی/ایزوله قابل استفاده است و آمادهٔ انتشار عمومی نیست؛ تنظیم شبکهٔ سراسری برنامه تغییر نکرده است.
- خطای واقعی Repository/ناسازگاری ارز (`500`) در HTTP با ابتکار تزریق خطا آزمون نشده و فقط نگاشت کد، در سرویس/controller و با fake در هسته پوشش داده شده است.
- مسیر HTTP استعلام تراکنش و سایر گزارش‌ها (Journal/GL/Trial Balance) فعال نشده‌اند و ماندهٔ تاریخی همچنان `unavailable` است.
- هیچ SQL نوشتنی، DDL/Migration، تغییر داده یا Git write انجام نشد؛ تغییرات بدون stage/commit باقی مانده‌اند.

### 18.40 استعلام خواندنی یک سند حسابداری با شناسه — هستهٔ داخلی بدون HTTP (2026-11-24)

#### دامنه و مبنا

- SHA مبدأ: `63d475e79e76d60e55e07bb30eef68516497b700` (HEAD و درخت کاری تمیز در آغاز؛ تغییرات commit نشده‌اند و هیچ تعارضی با کارهای قبلی وجود نداشت چون آن‌ها در همین SHA گنجانده شده‌اند).
- فقط هستهٔ داخلی «استعلام یک سند حسابداری با شناسه»: `JournalQueryService::queryById(journalId)`. بدون Controller/Router/endpoint، بدون لایهٔ احراز هویت/مجوز، بدون DDL/Migration، بدون SQL نوشتنی، بدون تغییر داده و بدون درخواست مالی؛ بازرسی دیتابیس فقط با نقش read-only `corebanking_reader`.
- `IJournalRepository` مالی، مسیر Reversal و هر مسیر نوشتن دست‌نخورده باقی ماندند.

#### قرارداد

- `JournalQueryService::queryById(qint64)` روی قرارداد خواندنی مستقل `IJournalQueryRepository` (جدای از `IJournalRepository` مالی)؛ پیاده‌سازی QPSQL `JournalQueryRepository`.
- `id <= 0` → `InvalidInput`/`INVALID_JOURNAL_ID` بدون فراخوانی Repository؛ شناسهٔ ناموجود → `NotFound`/`JOURNAL_NOT_FOUND`؛ خطای prepare/exec/خواندن → `Failed`/`JOURNAL_LOOKUP_FAILED` با پیام عمومی ثابت («Journal lookup failed») بدون متن SQL/درایور و بدون نتیجهٔ ناقص.
- خروجی موفق فقط سربرگ `id`، `transactionId`، `status` (وضعیت ذخیره‌شدهٔ خود سند بدون فیلتر: DRAFT/POSTED/REVERSED؛ از وضعیت تراکنش استنتاج نمی‌شود)، `postingDate`، `valueDate` و فهرست `lines`؛ هر آرتیکل فقط `sequenceNo`، `ledgerAccountId`، `accountId` اختیاری (NULL حساب صفر نمی‌شود؛ با `hasAccountId==false` تمایز می‌یابد)، `currencyId`، `debitAmount` و `creditAmount` (NUMERIC با `CAST(... AS TEXT)`، بدون float/گردکردن).
- `description` و فیلدهای داخلی تراکنش برنگردانده می‌شوند؛ نبود سربرگ (NotFound) از سند موجود با lines خالی تفکیک می‌شود و ردیف NULL حاصل از LEFT JOIN آرتیکل به‌حساب نمی‌آید. اصل و سند معکوس فقط با شناسهٔ خودشان مستقل خوانده می‌شوند؛ جمع‌زنی/مانده‌سازی/اعتبار توازن جزو سرویس نیست.
- SQL: یک SELECT پارامتری با `LEFT JOIN journal j → journal_entry je ON je.journal_id = j.id`، فیلتر `WHERE j.id = :journal_id` و `ORDER BY je.sequence_no`؛ بدون قفل و بدون UoW مالی.

#### فایل‌های تغییرکرده

- `src/application/contracts/ijournalqueryrepository.h` (جدید): قرارداد خواندنی + ساختارهای `JournalQueryLine` و `JournalQueryLookupResult` (سه‌حالتی Found/NotFound/Failed).
- `src/application/journalqueryservice.{h,cpp}` (جدید): `JournalQueryService::queryById` با نگاشت وضعیت‌ها/کدهای خطا و نگاشت فقط فیلدهای مجاز.
- `src/infrastructure/repository/journalqueryrepository.{h,cpp}` (جدید): پیاده‌سازی QPSQL با یک SELECT پارامتری؛ تشخیص ردیف NULL، حفظ NULL حساب، تعداد مبلغ از text.
- `tests/journal_query_service_test.cpp` (جدید): تست مستقل با fake Repository (بدون دیتابیس).
- `CMakeLists.txt` (تغییریافته): ثبت سه فایل سرویس/قرارداد و دو فایل Repository در target اصلی؛ بدون Controller/Router/endpoint.

#### شاهد ۱ — Build برنامه (target اصلی)

- `cmake --build /home/it4850/Projects/build-CoreBanking-Desktop-Debug -j2` → کامپایل `journalqueryservice.cpp.o` و `journalqueryrepository.cpp.o`، لینک `CoreBanking` و `[100%] Built target CoreBanking` (بدون reconfigure دستی).

#### شاهد ۲ — تست مستقل هسته با fake

- `g++ -std=c++17 -fPIC tests/journal_query_service_test.cpp src/application/journalqueryservice.cpp $(pkg-config --cflags --libs Qt5Core) -o /tmp/opencode/journal_query_service_test` → خروجی `All journal query service tests passed` و exit `0`؛ ۷ تابع: id=0/منفی InvalidInput بدون فراخوانی Repository؛ NotFound؛ Failed با پیام عمومی و بدون افشای متن خطا/بدون نتیجهٔ ناقص؛ سند با دو آرتیکل (حفظ NULL حساب و مبلغ اعشاری دقیق `120.50`)؛ سند با lines خالی (Ok و متمایز از NotFound)؛ حفظ وضعیت `REVERSED` ذخیره‌شده؛ خواندن مستقل اصل و سند معکوس با جهت بدهکار/بستانکار خودشان.

#### شاهد ۳ — بازرسی read-only با `corebanking_reader` (SELECT فقط)

- سند ۴ (tx 4): سربرگ POSTED با دو آرتیکل به ترتیب sequence 1/2؛ مبلغ `5.12345678` بدهکار/بستانکار دقیقاً نگه‌داری می‌شود (رشتهٔ decimal بدون گردکردن)؛ `account_id` 1 و 2 (non-NULL).
- سندهای ۷/۸ (اصل و معکوس): سند ۷ (tx 8) آرتیکل‌ها `seq1` (ledger 1، account NULL، بدهکار 120) و `seq2` (ledger 2، account 5، بستانکار 120)؛ سند ۸ (tx 9) جهت معکوس `seq1` (بستانکار 120) و `seq2` (بدهکار 120) — نمونهٔ اصل و معکوس جهت بدهکار/بستانکار یکدیگر را معکوس نگه می‌دارد.
- شناسهٔ ناموجود `999999` → صفر ردیف سربرگ (مسیر NotFound).
- هیچ سندی با صفر آرتیکل در دیتابیس موجود نیست (پوشش سندِ بدون آرتیکل فقط با fake انجام شد)؛ توزیع وضعیت فقط `POSTED` (۱۱ ردیف) است، بنابراین DRAFT/REVERSED صرفاً با fake پوشش داده شد.

#### اجرانشده‌ها و محدودیت‌ها

- harness واقعی QPSQL روی اتصال برنامه اجرا نشد (نقش/اعتبار اتصال برنامه در اختیار نبود)؛ شکل SQL با همان SELECT به‌صورت read-only از طریق `corebanking_reader` بازتولید شد. این مرحله تأیید اتصال/Driver واقعی برنامه نیست و صرفاً هسته + شکل پرس‌وجو اعتبارسنجی شده است.
- بدون احراز هویت/مجوز؛ خروجی سند برای مصرف داخلی/محلی است و آمادهٔ انتشار عمومی نیست.
- مسیرهای HTTP Journal/GL/Trial Balance فعال نشده‌اند و ماندهٔ تاریخی همچنان `unavailable` است.
- هیچ SQL نوشتنی، DDL/Migration، تغییر داده یا Git write انجام نشد؛ تغییرات بدون stage/commit باقی مانده‌اند.

### 18.41 استعلام خواندنی یک سند حسابداری — فعال‌سازی مسیر HTTP (2026-11-24)

#### دامنه و مبنا

- SHA مبدأ: `a2626a7b4531777947559e1ca230b938f02cc426` (HEAD؛ درخت کاری دارای تغییرات همین مرحله — ادامهٔ هستهٔ 18.40 که در این SHA commit شده است).
- فقط فعال‌سازی HTTP خواندنی `GET /api/v1/journals/{journalId}` بر پایهٔ هستهٔ موجود `JournalQueryService` (مسیر 18.40). SQL و قواعد هسته در Controller تکرار یا تغییر نشد. بدون احراز هویت/مجوز، بدون DDL/Migration، بدون SQL نوشتنی، بدون تغییر داده و بدون درخواست مالی؛ اتصال عادی برنامهٔ `corebanking` و تنظیمات شبکهٔ موجود (bind/پورت/کاربر/مجوزها) تغییر نکرد.

#### قرارداد HTTP

- `GET /api/v1/journals/{journalId}` با قالب `ApiResponse`: موفق `{"success":true,"data":{...}}`؛ خطا `{"success":false,"error":{"code":...,"message":...}}`.
- شناسهٔ عدد صحیح مثبت در بازهٔ qint64 معتبر است؛ صفر/منفی/غیرعددی/سرریز → `400 INVALID_JOURNAL_ID` (با `parsePositiveId` روتر + گارد `id <= 0` سرویس). ناموجود → `404 JOURNAL_NOT_FOUND`. خطای خواندن → `500 JOURNAL_LOOKUP_FAILED` با پیام عمومی (`Internal server error`)؛ بدون متن خام SQL/درایور و بدون نتیجهٔ ناقص.
- پاسخ ۲۰۰ فقط سربرگ `id`, `transactionId`, `status` (وضعیت ذخیره‌شدهٔ خود سند), `postingDate`, `valueDate` و `lines`؛ هر آرتیکل فقط `sequenceNo` (عدد), `ledgerAccountId`, `accountId`, `currencyId`, `debitAmount`, `creditAmount`. شناسه‌های qint64 و مبلغ‌ها رشته (بدون افت دقت)، `accountId` به‌صورت JSON `null` هنگام NULL، تاریخ‌ها `YYYY-MM-DD` و فهرست بدون آرتیکل `[]`.

#### فایل‌های تغییرکرده

- `src/web/journalquerycontroller.{h,cpp}` (جدید): نگاشت وضعیت سرویس→HTTP و JSON (رشته‌ای کردن شناسه‌های qint64 و مبلغ‌ها، JSON null برای `accountId` اختیاری، تاریخ `Qt::ISODate`).
- `src/web/httprouter.{h,cpp}` (تغییریافته): setter/عضو/شامل `JournalQueryController`؛ مسیر `GET /api/v1/journals/{journalId}` داخل بلوک پیشوند `/api/v1/journals/`؛ null-guard مسیر بدون سرویس با `503 JOURNAL_QUERY_SERVICE_UNAVAILABLE`؛ اعتبارسنجی با `parsePositiveId` (صفر/منفی/غیرعددی/سرریز → `400 INVALID_JOURNAL_ID`).
- `src/main.cpp` (تغییریافته): سیم‌کشی `JournalQueryRepository(db)` → `JournalQueryService` → `JournalQueryController` و `router.setJournalQueryController(&...)`؛ ثبت مسیر در لاگ شروع برنامه.
- `CMakeLists.txt` (تغییریافته): ثبت `src/web/journalquerycontroller.{h,cpp}` در target.

#### شاهد ۱ — Build برنامه (target اصلی)

- `cmake --build /home/it4850/Projects/build-CoreBanking-Desktop-Debug -j2` → بدون reconfigure دستی؛ کامپایل `main.cpp.o`، `httprouter.cpp.o` و `journalquerycontroller.cpp.o`، لینک `CoreBanking` و `[100%] Built target CoreBanking`.

#### شاهد ۲ — آزمون واقعی API (سرور محلی 8080، باینری جدید)

- پیش از اجرا، `ss -ltnp` هیچ شنونده‌ای روی پورت 8080 نشان نداد و هیچ فرایند قدیمی CoreBanking وجود نداشت؛ نسخهٔ جدید از target ساخته‌شده اجرا و پاسخ‌ها با `curl` از همین نسخه دریافت شد (log سرور پایان‌نقطهٔ `/api/v1/journals/{journalId}` را ثبت کرد).
- `GET /api/v1/journals/4` → `200`؛ `id="4"`, `transactionId="4"`, `status="POSTED"`, `postingDate/valueDate="2026-11-18"`؛ دو آرتیکل به ترتیب `sequenceNo` 1/2 با `debitAmount="5.12345678"`/`creditAmount="5.12345678"` دقیق (رشته) و `accountId="1"/"2"`.
- `GET /api/v1/journals/7` (اصل، tx 8) → `200`؛ آرتیکل ۱ `sequenceNo=1`, `ledgerAccountId="1"`, `accountId=null` (JSON null), `debitAmount="120"`, `creditAmount="0"`؛ آرتیکل ۲ `ledgerAccountId="2"`, `accountId="5"`, `debitAmount="0"`, `creditAmount="120"`.
- `GET /api/v1/journals/8` (معکوس، tx 9) → `200`؛ جهت معکوس نسبت به سند ۷: آرتیکل ۱ `creditAmount="120"`, `debitAmount="0"` و آرتیکل ۲ `debitAmount="120"`, `creditAmount="0"` — اصل و معکوس جداگانه با جهت بدهکار/بستانکار معکوس هم برگشتند.
- ترتیب آرتیکل‌ها مطابق `sequence_no` حفظ شد و هیچ فیلد اضافه‌ای (مانند `description`) در خروجی نبود.
- `0`, `-5`, `abc`, `9223372036854775808` → `400 INVALID_JOURNAL_ID` («Invalid journal ID»).
- `999999` → `404 JOURNAL_NOT_FOUND` («Journal was not found»).

#### اجرانشده‌ها و محدودیت‌ها

- `500` واقعی (خطای خواندن) و سندِ بدون آرتیکل از API واقعی آزمون نشدند، چون بدون دستکاری دیتابیس یا تزریق خرابی در اجرای عادی قابل آزمون نبودند؛ آن دو مسیر در هسته با fake آزمون شده‌اند (18.40).
- آزمون از طریق API روی سرور محلی انجام شد. مسیر احراز هویت یا کنترل مجوز ندارد، روی listener موجود برنامه ثبت شده و آمادهٔ انتشار عمومی نیست. تنظیمات شبکهٔ برنامه تغییر نکرد.
- مسیر HTTP استعلام تراکنش، GL Inquiry و Trial Balance فعال نشده‌اند.
- هیچ SQL نوشتنی، DDL/Migration، تغییر داده یا Git write انجام نشد؛ تغییرات بدون stage/commit باقی مانده‌اند.

### 18.42 استعلام خواندنی یک تراکنش — فعال‌سازی مسیر HTTP (2026-11-24)

#### دامنه و مبنا

- SHA مبدأ: `c01babd0a744677e517c0d75a717801479a779d6` (HEAD تمیز؛ همهٔ تغییرها فقط همین مرحله).
- فعال‌سازی HTTP خواندنی `GET /api/v1/transactions/{transactionId}` بر پایهٔ هستهٔ موجود `TransactionQueryService::queryById` (مسیر 18.37). Controller فقط اعتبارسنجی ورودی، نگاشت نتیجه به HTTP و سریال‌سازی فیلدهای مجاز DTO را انجام می‌دهد؛ SQL یا قواعد هسته تکرار نشد. مسیر موجود `POST /api/v1/transactions/{id}/reversals` دست‌نخورده ماند (فقط بلوک GET مستقل اضافه شد). بدون DDL/Migration، بدون SQL نوشتنی، بدون تغییر داده و بدون درخواست مالی؛ اتصال عادی برنامهٔ `corebanking` و تنظیمات شبکهٔ موجود (bind/پورت/کاربر/مجوزها) تغییر نکرد.

#### قرارداد HTTP

- `GET /api/v1/transactions/{transactionId}` با قالب `ApiResponse`. شناسهٔ عدد صحیح مثبت در بازهٔ qint64 معتبر است؛ صفر/منفی/غیرعددی/سرریز → `400 INVALID_TRANSACTION_ID` (با `parsePositiveId` روتر + گارد `id <= 0` سرویس). تراکنش ناموجود → `404 TRANSACTION_NOT_FOUND`. خطای خواندن → `500 TRANSACTION_LOOKUP_FAILED` با پیام عمومی (`Internal server error`)؛ بدون متن خام SQL/درایور و بدون نتیجهٔ ناقص.
- پاسخ ۲۰۰ فقط فیلدهای مجاز: `id`, `transactionNumber`, `type`, `status`, `amount`, `currencyId`, `reversesTransactionId` (فقط برای REVERSAL) و زمان‌های `initiatedAt`/`completedAt`/`createdAt`/`updatedAt`. شناسه‌های qint64 و مبلغ `amount` رشته‌اند (هرگز double)؛ زمان‌ها بدون منطقهٔ زمانی به شکل `yyyy-MM-ddTHH:mm:ss[.mmm]` (میلی‌ثانیهٔ اختیاری، بدون Z/offset) و `completedAt` نامعتبر JSON `null`. `idempotency_key`، `request_fingerprint`، `result_code`/`result_message`، `description`، `reference_number`، `channel` و جزئیات طرف مقابل افشا نمی‌شوند.

#### فایل‌های تغییرکرده

- `src/web/transactionquerycontroller.{h,cpp}` (جدید): `TransactionQueryController::getTransactionById(qint64)` با نگاشت وضعیت سرویس→HTTP و JSON (رشته‌ای کردن شناسه‌های qint64 و مبلغ، `reversesTransactionId` فقط برای `REVERSAL`، زمان بدون منطقهٔ زمانی، JSON null برای `completedAt` نامعتبر).
- `src/web/httprouter.{h,cpp}` (تغییریافته): setter/عضو/شامل `TransactionQueryController`؛ بلوک `GET /api/v1/transactions/{transactionId}` پس از بلوک reversals و پیش از بلوک Journal؛ null-guard با `503 TRANSACTION_QUERY_SERVICE_UNAVAILABLE`؛ اعتبارسنجی با `parsePositiveId` (صفر/منفی/غیرعددی/سرریز → `400 INVALID_TRANSACTION_ID`). بلوک POST reversals بدون تغییر.
- `src/main.cpp` (تغییریافته): سیم‌کشی `TransactionQueryService(transactionRepository)` → `TransactionQueryController` و `router.setTransactionQueryController(&...)`؛ ثبت مسیر در لاگ شروع برنامه.
- `CMakeLists.txt` (تغییریافته): ثبت `src/web/transactionquerycontroller.{h,cpp}` در target (بلافاصله پس از JournalQueryController).

#### شاهد ۱ — Build برنامه (target اصلی)

- `cmake --build /home/it4850/Projects/build-CoreBanking-Desktop-Debug -j2` → کامپایل `main.cpp.o`، `httprouter.cpp.o` و `transactionquerycontroller.cpp.o`، لینک `CoreBanking` و `[100%] Built target CoreBanking`. بازتولید خودکار CMake فقط به‌خاطر همین ثبت در `CMakeLists.txt`.

#### شاهد ۲ — آزمون واقعی API (سرور محلی 8080، باینری جدید)

- پیش از اجرا، هیچ شنونده‌ای روی 8080 و هیچ فرایند قدیمی CoreBanking نبود؛ باینری تازه از target اجرا شد و log شروع برنامه، endpoint `GET /api/v1/transactions/{transactionId}` را ثبت کرد.
- `GET /api/v1/transactions/1` → `200`؛ `type="DEPOSIT"`, `status="COMPLETED"`, `amount="1000"` (رشته)، `currencyId="1"`، بدون `reversesTransactionId`، زمان‌ها `2026-11-18T11:48:07.184`.
- `GET /api/v1/transactions/4` → `200`؛ `type="TRANSFER"`, `amount="5.12345678"` — دقت هشت‌اعشار NUMERIC بدون تبدیل به double حفظ شد.
- `GET /api/v1/transactions/9` → `200`؛ `type="REVERSAL"`, `status="COMPLETED"`, `amount="120"`, `reversesTransactionId="8"` (فقط برای REVERSAL).
- `GET /api/v1/transactions/8` → `200`؛ اصل برگشت‌خورده: `type="DEPOSIT"`, `status="REVERSED"` همان‌طور ثبت‌شده، بدون `reversesTransactionId` و بدون ادغام با رکورد REVERSAL.
- هیچ فیلد اضافه‌ای (idempotencyKey/fingerprint/description/channel/resultCode و …) در خروجی نبود.
- `0`, `-5`, `abc`, `9223372036854775808` → `400 INVALID_TRANSACTION_ID` («Invalid transaction ID»).
- `999999` → `404 TRANSACTION_NOT_FOUND` («Transaction was not found»).
- عدم تداخل با مسیر برگشت: `GET /api/v1/transactions/8/reversals` → `404 ROUTE_NOT_FOUND` (بلوک POST reversals دست‌نخورده)؛ `GET /api/v1/journals/4` همچنان `200` (بدون پسرفت).

#### شاهد ۳ — SELECT مکمل read-only (نقش `corebanking_reader`)

- `SELECT id, transaction_number, transaction_type, status, amount, currency_id, reverses_transaction_id, initiated_at::text, completed_at::text FROM public.transaction ORDER BY id` → منطبق با خروجی API: تراکنش ۱ (`DEPOSIT/COMPLETED/1000`, reverses NULL)، ۴ (`TRANSFER/COMPLETED/5.12345678`)، ۸ (`DEPOSIT/REVERSED/120`)، ۹ (`REVERSAL/COMPLETED/120`, reverses=8). این SELECT صرفاً مکمل است، نه جایگزین آزمون API.

#### اجرانشده‌ها و محدودیت‌ها

- `500` واقعی (خطای خواندن) از API واقعی آزمون نشد، چون بدون دستکاری دیتابیس/تنظیمات اتصال قابل آزمون نبود؛ نگاشت آن در controller ساده است و مسیر خطای هسته با fake در 18.37 پوشش دارد (پوشش fake فقط مربوط به هستهٔ 18.37 است).
- مسیر `completedAt` = JSON `null` (تراکنش‌های INITIATED/PROCESSING با `completed_at` NULL) از API واقعی آزمون نشد؛ در دیتابیس فعلی هیچ ردیف با `completed_at` NULL وجود ندارد (هر ۱۳ تراکنش دارای زمان تکمیل هستند).
- مسیر HTTP با `parsePositiveId` روتر و گارد سرویس، مسیر موجود POST reversals و تنظیمات اتصال/شبکه تغییر نکردند.
- آزمون از طریق API روی سرور محلی انجام شد. مسیر احراز هویت یا کنترل مجوز ندارد، روی listener موجود برنامه ثبت شده و آمادهٔ انتشار عمومی نیست. تنظیمات شبکهٔ برنامه تغییر نکرد.
- هیچ SQL نوشتنی، DDL/Migration، تغییر داده، درخواست مالی یا Git write انجام نشد؛ تغییرات بدون stage/commit باقی مانده‌اند.

### 18.43 استعلام خواندنی دفتر کل (GL Inquiry) — هستهٔ داخلی + فعال‌سازی مسیر HTTP (2026-11-25)

#### دامنه و مبنا

- SHA مبدأ: `b9c94ed09ccec32e9f951184fcfac6d8ddbb4066` (HEAD تمیز؛ همهٔ تغییرها فقط همین مرحله).
- پیاده‌سازی خواندنی و صفحه‌بندی‌شدهٔ آرتیکل‌های دفتر کل یک سرفصل (`ledger_account`) از هسته تا مسیر HTTP، طبق الگوی Journal Query (18.40/18.41) و Transaction Query (18.42): قرارداد خواندنی مستقل + سرویس + Repository QPSQL + Controller. بدون DDL/Migration، بدون SQL نوشتنی، بدون تغییر داده و بدون درخواست مالی؛ اتصال عادی برنامهٔ `corebanking` و تنظیمات شبکهٔ موجود (bind/پورت/کاربر/مجوزها) تغییر نکرد. مسیرهای موجود `GET /api/v1/ledger-accounts/{id}` و سایر routeها دست‌نخورده ماندند.

#### قرارداد HTTP

- `GET /api/v1/ledger-accounts/{ledgerAccountId}/entries?from=YYYY-MM-DD&to=YYYY-MM-DD&limit=&afterPostingDate=&afterEntryId=` با قالب `ApiResponse`.
- `ledgerAccountId` عدد صحیح مثبت (qint64)؛ صفر/منفی/غیرعددی/سرریز/قطعهٔ nested → `400 LEDGER_ACCOUNT_INVALID_ID`.
- `from`/`to` هرکدام دقیقاً یک‌بار و الزامی؛ فرمت سخت‌گیرانهٔ `YYYY-MM-DD` (بدون زمان/منطقهٔ زمانی، regex)؛ `from < to`؛ بازهٔ حداکثر ۳۶۶ روز → وگرنه `400` با `MISSING_FROM`/`MISSING_TO`/`INVALID_PERIOD`.
- `limit` اختیاری، پیش‌فرض ۵۰، بازهٔ ۱..۱۰۰ → وگرنه `400 INVALID_LIMIT`.
- مکان‌نما `afterPostingDate`+`afterEntryId` هر دو یا هیچ‌کدام (یکی‌تنها → `400 INVALID_CURSOR`)؛ تاریخ داخل بازهٔ `[from,to)` و `afterEntryId` مثبت → وگرنه `400 INVALID_CURSOR`.
- سرفصل ناموجود → `404 LEDGER_ACCOUNT_NOT_FOUND`؛ سرفصل موجود بدون آرتیکل منطبق یا مکان‌نمای پس از آخرین صفحه → `200` با `rows=[]`.
- خطای prepare/exec/read یا ناسازگاری ارز هر ردیف خوانده‌شده (از جمله probe) با ارز سرفصل → `500 LEDGER_INQUIRY_FAILED` با پیام عمومی («Internal server error»)؛ بدون متن خام SQL/درایور و بدون نتیجهٔ ناقص.
- `data` فقط `ledgerAccountId`, `currencyId`, `from`, `to`, `rows`, `nextCursor`. `nextCursor` یا `null` است یا `{afterPostingDate, afterEntryId}` که از آخرین ردیف بازگشتی ساخته می‌شود (نه از probe). هر ردیف فقط `entryId`, `journalId`, `transactionId`, `sequenceNo`, `postingDate`, `valueDate`, `currencyId`, `debitAmount`, `creditAmount`؛ شناسه‌های qint64 و مبلغ‌های NUMERIC رشته (بدون double/گردکردن)؛ `sequenceNo` عدد. `accountId`/description/جزئیات مشتری/فیلدهای داخلی افشا نمی‌شوند؛ اصل و معکوس مستقل با جهت خودشان خوانده می‌شوند (بدون ادغام/خالص‌سازی و بدون جمع/مانده/Trial Balance).

#### فایل‌های تغییرکرده

- `src/application/contracts/iledgerinquiryrepository.h` (جدید): `LedgerInquiryRow` (فیلدهای whitelist) و `ILedgerInquiryRepository::queryEntries(...)` و `LedgerInquiryLookupResult` با تمایز `Found`/`NotFound`/`Failed` و `hasMore`.
- `src/application/ledgerinquiryservice.{h,cpp}` (جدید): اعتبارسنجی `id > 0`، بازهٔ معتبر/۳۶۶ روز، `limit` ۱..۱۰۰، اعتبار مکان‌نما (هر دو/هیچ‌کدام، تاریخ داخل بازه، entryId مثبت) پیش از Repository؛ نگاشت `NotFound`/`Failed` به کدهای قرارداد؛ بازتأیید دفاعی ناسازگاری ارز ردیف‌های بازگشتی → `Failed` بدون نتیجهٔ ناقص.
- `src/infrastructure/repository/ledgerinquiryrepository.{h,cpp}` (جدید): SELECT پارامتری existence/currency سرفصل + SELECT پارامتری `journal_entry → journal` با فیلتر `ledger_account_id`، `journal.status = 'POSTED'` و `posting_date` در `[from,to)` با ترتیب `(posting_date, id)` و `LIMIT limit+1`؛ درج شرط مکان‌نما `(posting_date > :cursor_date OR (posting_date = :cursor_date AND id > :cursor_entry_id))`؛ بررسی ناسازگاری ارز روی همهٔ ردیف‌ها از جمله probe؛ بریدن probe و set کردن `hasMore`؛ بدون قفل و UoW مالی.
- `src/web/ledgerinquirycontroller.{h,cpp}` (جدید): پارس/اعتبار HTTP (وجود/تکرار `from`/`to`، `parseStrictIsoDate`، `limit`، دوگانهٔ مکان‌نما)، نگاشت سرویس→HTTP و سریال‌سازی `data`/`rows`/`nextCursor`؛ بدون SQL و بدون تکرار قواعد هسته.
- `src/web/httprouter.{h,cpp}` (تغییریافته): setter/عضو/شامل `LedgerInquiryController`؛ بلوک `GET /api/v1/ledger-accounts/{id}/entries` پس از `GET /api/v1/ledger-accounts/{id}` (ابتدا فقط یک قطعهٔ id، سپس پسوند `/entries`)؛ اعتبارسنجی id با `parsePositiveId` → `400 LEDGER_ACCOUNT_INVALID_ID`.
- `src/main.cpp` (تغییریافته): سیم‌کشی `LedgerInquiryRepository(db)` → `LedgerInquiryService` → `LedgerInquiryController` و `router.setLedgerInquiryController(&...)`.
- `CMakeLists.txt` (تغییریافته): ثبت `src/application/ledgerinquiryservice.{h,cpp}`، `src/application/contracts/iledgerinquiryrepository.h`، `src/infrastructure/repository/ledgerinquiryrepository.{h,cpp}` و `src/web/ledgerinquirycontroller.{h,cpp}` در target.
- `tests/ledger_inquiry_service_test.cpp` (جدید): تست مستقل سرویس با fake Repository (۱۰ تابع آزمون).

#### شاهد ۱ — Build برنامه (target اصلی)

- `cmake --build /home/it4850/Projects/build-CoreBanking-Desktop-Debug -j2` → کامپایل `main.cpp.o`، `httprouter.cpp.o`، `ledgerinquiryservice.cpp.o`، `ledgerinquiryrepository.cpp.o` و `ledgerinquirycontroller.cpp.o`، لینک `CoreBanking` و `[100%] Built target CoreBanking`. بازتولید CMake فقط به‌خاطر همین ثبت‌ها در `CMakeLists.txt`.

#### شاهد ۲ — تست مستقل سرویس با fake Repository (فقط Qt5Core، خارج از target)

- `g++ -std=c++17 -fPIC tests/ledger_inquiry_service_test.cpp src/application/ledgerinquiryservice.cpp $(pkg-config --cflags --libs Qt5Core) -o /tmp/opencode/ledger_inquiry_service_test` → خروجی `All ledger inquiry service tests passed` و exit `0`؛ ۱۰ تابع: id=0/منفی InvalidInput بدون فراخوانی Repository؛ از `from == to`/`from > to`/بازهٔ >۳۶۶ روز و پذیرش مرز دقیق ۳۶۶؛ limit خارج از بازه؛ مکان‌نمای ناقص/تاریخ خارج بازه/entryId غیرمثبت؛ NotFound؛ Failed با پیام عمومی و بدون افشای متن خطا/بدون نتیجهٔ ناقص؛ Ok با دقت دقیق مبلغ؛ رد ناسازگاری ارز ردیف بازگشتی؛ سرفصل موجود با صفحهٔ خالی؛ مکان‌نمای روی `from` پذیرفته و به Repository ارسال می‌شود.
- **حد پوشش این تست:** فقط لایهٔ Service (اعتبارسنجی ورودی، نگاشت نتایج و بازتأیید ارز صنفیِ خدمت) را می‌پوشاند. پرس‌وجوی SQL واقعی Repository — از جمله فیلتر `journal.status = 'POSTED'`، ترتیب `(posting_date, id)`، `LIMIT limit+1` و probe، و بررسی ارز روی ردیف probe — در این fake اجرا/تأیید نمی‌شود؛ آن‌ها فقط با بازبینی کد (`ledgerinquiryrepository.cpp`) پوشش دارند و در HTTP با دادهٔ تک‌ارز و تماماً POSTED فعلی قابل تمایز نبوده‌اند.

#### شاهد ۳ — آزمون واقعی API (سرور محلی 8080، باینری تازه)

- پیش از اجرا هیچ شنونده‌ای روی 8080 و هیچ فرایند قدیمی CoreBanking نبود؛ ساخت مجدد target (بدون بازکامپایل، یعنی باینری هم‌تا با سورس نهایی شامل بررسی ارز در Service) و اجرای باینری تازه انجام شد. **هویت فرایند و نقش اتصال تأیید شد:** `pgrep -x CoreBanking` → PID در حال کار؛ `readlink -f /proc/<pid>/exe` → `/home/it4850/Projects/build-CoreBanking-Desktop-Debug/CoreBanking` (همان باینری آخرین Build با mtime پس از آخرین ویرایش سرویس)؛ log شروع برنامه `Database connected successfully!` — اتصال با نقش عادی `corebanking` (host `localhost`، db `corebanking`، username `corebanking` در `infrastructure/database.cpp`) و بدون هیچ تغییر bind/پورت/اعتبار؛ پاسخ‌های `curl` از همین فرایند واحد دریافت شد.
- `GET .../ledger-accounts/2/entries?from=2026-11-01&to=2026-12-01&limit=100` → `200`؛ ۱۳ ردیف؛ `entryId=7` (`debitAmount="5.12345678"`) و `entryId=8` (`creditAmount="5.12345678"`) — دقت هشت‌اعشار NUMERIC به‌صورت رشته حفظ شد؛ ترتیب `(posting_date, id)` و `nextCursor=null`.
- `GET .../ledger-accounts/1/entries?from=2026-11-01&to=2026-12-01&limit=100` → `200`؛ اصل/معکوس در سرفصل مشترک: `entryId=13` (journal 7/tx 8) `debit=120` و `entryId=15` (journal 8/tx 9) `credit=120` — جهت مخالف، بدون ادغام یا خالص‌سازی.
- مرز half-open: `from=2026-11-18&to=2026-11-19` → فقط تاریخ 2026-11-18 (۸ ردیف)؛ `from=2026-11-21&to=2026-11-22` → فقط 2026-11-21 (۵ ردیف).
- بازهٔ خالی برای سرفصل موجود (`2025-01-01..2025-02-01`) → `200` با `rows=[]` و `nextCursor=null` و `currencyId="1"`.
- صفحه‌بندی `limit=1` روی تاریخ 2026-11-18 سرفصل ۲: هشت صفحهٔ متوالی بدون تکرار/پرش (entryId‌های `2,4,5,6,7,8,10,12`)؛ `nextCursor` هر صفحه از آخرین ردیف بازگشتی ساخته شد و صفحهٔ آخر `nextCursor=null`.
- `400`: `MISSING_FROM` (فقط `to`)، `MISSING_TO` (فقط `from`)، `INVALID_PERIOD` (`from` تکراری، فرمت `2026/11/18`، `2026-11-18T00:00:00`، `from>=to`، بازهٔ >۳۶۶ روز)، `INVALID_LIMIT` (`0`/`101`/`abc`)، `INVALID_CURSOR` (فقط `afterPostingDate`، فقط `afterEntryId`، تاریخ خارج بازه، `afterEntryId=0`/`abc`).
- `404`: `ledger-accounts/999999/entries` → `LEDGER_ACCOUNT_NOT_FOUND`؛ `0`/`-5`/`abc` → `400 LEDGER_ACCOUNT_INVALID_ID`؛ قطعهٔ اضافه `.../2/entries/extra` → `404 ROUTE_NOT_FOUND`.
- **پسرفت‌ها (regression) با وضعیت HTTP صریح، روی همان فرایند تازه:** `GET /api/v1/ledger-accounts/1` → `200` (`id=1`, `code="10100101"`, `name="Test Cash Settlement IRR"`, `currencyId=1`, `status="ACTIVE"`)؛ `GET /api/v1/ledger-accounts/2` → `200` (`id=2`, `code="20100101"`, `name="Test Customer Deposit Liability IRR"`, `currencyId=1`, `status="ACTIVE"`)؛ `GET /api/v1/ledger-accounts` → `200` (فهرست ۲ سرفصل)؛ `GET /api/v1/journals/4` → `200` (`id="4"`, `transactionId="4"`, `status="POSTED"`, دو خط)؛ `GET /api/v1/journals/7` → `200` (دو خط: `seq=1 ledgerAccountId="1" accountId=null debit=120` و `seq=2 ledgerAccountId="2" accountId="5" credit=120`)؛ `GET /api/v1/transactions/4` → `200`؛ مسیر statement دست‌نخورده (اعتبارسنجی خودش را اجرا می‌کند، نه ROUTE_NOT_FOUND).

#### شاهد ۴ — SELECT مکمل read-only (نقش `corebanking_reader`)

- `SELECT id, code, name, currency_id, status FROM public.ledger_account ORDER BY id` → دو سرفصل ۱/۲ با `currency_id=1`.
- `SELECT status, count(*) FROM public.journal GROUP BY status` → فقط `POSTED` (۱۱ سند)؛ بنابراین مسیر non-POSTED با دادهٔ واقعی قابل تمرین نیست.
- `SELECT je.id, je.journal_id, j.transaction_id, je.debit_amount::text, je.credit_amount::text, j.posting_date FROM public.journal_entry je JOIN public.journal j ... WHERE je.ledger_account_id=1 AND je.journal_id IN (7,8) AND j.status='POSTED'` → آرتیکل ۱۳ (`journal 7`/tx 8، بدهکار 120) و آرتیکل ۱۵ (`journal 8`/tx 9، بستانکار 120) — مطابق خروجی API. این SELECT صرفاً مکمل است، نه جایگزین آزمون API.

#### اجرانشده‌ها و محدودیت‌ها

- مسیر `500` واقعی (خطای خواندن/ناسازگاری ارز) از API واقعی آزمون نشد، چون بدون دستکاری دیتابیس/اتصال قابل تمرین نیست. **تفکیک پوشش:** بازتأیید ناسازگاری ارز در لایهٔ Service با fake آزمون شد؛ بررسی ارز روی ردیف probe در Repository، و فیلتر `journal.status = 'POSTED'`، ترتیب و `LIMIT limit+1` **فقط با بازبینی کد** پوشش دارند و در HTTP قابل تمایز نبودند (دیتابیس فعلی تک‌ارز است و همهٔ سندها `POSTED`اند).
- فیلتر `journal.status = 'POSTED'` فقط روی داده‌های POSTED مشاهده شد؛ رفتار با DRAFT/REVERSED با دادهٔ واقعی آزمون نشد (SQL صریحاً فقط POSTED را برمی‌گرداند).
- آزمون از طریق API روی سرور محلی انجام شد. مسیر احراز هویت یا کنترل مجوز ندارد، روی listener موجود برنامه ثبت شده و آمادهٔ انتشار عمومی نیست؛ تنظیمات شبکه/اتصال برنامه تغییر نکرد.
- مسیرهای HTTP استعلام تراکنش/سند/صورتحساب و Trial Balance دست‌نخورده؛ Trial Balance (مرحلهٔ بعدی) آغاز نشده است.
- هیچ SQL نوشتنی، DDL/Migration، تغییر داده، درخواست مالی یا Git write انجام نشد؛ تغییرات بدون stage/commit باقی مانده‌اند.

### 18.44 تراز آزمایشی خواندنی (Trial Balance) — هستهٔ داخلی + مسیر HTTP (2026-11-25)

#### دامنه و مبنا

- SHA مبدأ: `830b578b181b4d02828d920d4b0b22ff54d8db36` (HEAD تمیز؛ همهٔ تغییرها فقط همین مرحله).
- پیاده‌سازی read-only گزارش تراز آزمایشی تک‌ارزی از هسته تا مسیر HTTP، طبق الگوی مراحل 18.40–18.43 (قرارداد خواندنی مستقل + Service + Repository QPSQL + Controller). بدون DDL/Migration، بدون SQL نوشتنی، بدون تغییر داده و بدون درخواست مالی؛ فقط SELECT پارامتری خواندنی. اتصال عادی برنامهٔ `corebanking` و تنظیمات شبکهٔ موجود (bind/پورت/کاربر/مجوزها) تغییر نکرد؛ مسیرهای موجود دست‌نخورده ماندند.

#### قرارداد HTTP

- `GET /api/v1/trial-balance?currencyId=&from=&to=` با قالب `ApiResponse`؛ فقط GET و فقط این path دقیق.
- `currencyId`/`from`/`to` هر سه الزامی و دقیقاً یک‌بار؛ `currencyId` عدد صحیح مثبت qint64 (صفر/منفی/غیرعددی/سرریز → `400 INVALID_CURRENCY_ID`)؛ تاریخ سخت‌گیرانهٔ `YYYY-MM-DD` (بدون زمان/منطقهٔ زمانی؛ regex)، `from < to`، بازهٔ حداکثر ۳۶۶ روز → وگرنه `400 INVALID_PERIOD`.
- نبودِ هر پارامتر → `400` با `MISSING_CURRENCY_ID`/`MISSING_FROM`/`MISSING_TO`؛ پارامتر تکراری → `400 INVALID_CURRENCY_ID` (currencyId) یا `INVALID_PERIOD` (from/to).
- ارز موجود (حتی بدون ردیف منطبق) → `200` با `rows=[]` و `totals` صفر و `isBalanced=true`؛ ارز ناموجود → `404 CURRENCY_NOT_FOUND`.
- خطای prepare/exec/read یا دادهٔ نامعتبرِ درون‌دامنه → `500 TRIAL_BALANCE_FAILED` با پیام عمومی («Internal server error»)، بدون متن خام SQL/درایور و بدون نتیجهٔ ناقص؛ گزارش نامتوازن ولی قابل‌محاسبه خطای فنی نیست → `200` با `isBalanced=false`.
- `data` فقط `currencyId` (رشته)، `from`، `to`، `rows`، `totals`، `isBalanced`. هر ردیف فقط `ledgerAccountId` (رشته)، `code`، `name` و شش مبلغ `openingDebit`/`openingCredit`/`periodDebit`/`periodCredit`/`closingDebit`/`closingCredit` (رشتهٔ NUMERIC، بدون float/گردکردن/محدودکردن scale)؛ `totals` همان شش ستونِ جمع‌شده. بدون صفحه‌بندی/LIMIT و بدون فیلد مشتری/حساب بانکی/تراکنش/شرح.

#### معماری و حسابداری (یک snapshot + guard درون‌دامنه)

- **یک SELECT پارامتری واحد**: CTE `flags` (وجود ارز + شمارش ناسازگاری ارزِ درون‌دامنه + شمارش مبلغ غیرمتناهیِ درون‌دامنه) و CTE گزارش در همان snapshot اجرا می‌شوند؛ `LEFT JOIN split ON TRUE` تضمین می‌کند همیشه حداقل یک ردیف برگردد، بنابراین «ارز ناموجود» از «ارز موجود با گزارش خالی» بدون query دوم تمیز داده می‌شود.
- `openingNet = SUM(debit−credit)` روی `posting_date < from` از ابتدای تاریخچه (نامحدود؛ سقف ۳۶۶ روز فقط روی گردش دوره است)؛ گردش بدهکار/بستانکار جداگانه در بازهٔ نیمه‌باز `[from,to)` (یعنی `from` شامل و `to` خارج)؛ `closingNet = openingNet + periodDebit − periodCredit`؛ شکستن علامت هر مبلغ از علامت واقعی خالص با `GREATEST(\u00b1net, 0)` (نه از `account_category`). همه در NUMERIC PostgreSQL؛ CAST به TEXT فقط در خروجی.
- کلید ارز از `je.currency_id` و `la.currency_id`؛ `journal.status = 'POSTED'`؛ بدون فیلتر وضعیت تراکنش، بدون roll-up والد/فرزند، بدون UoW/قفل مالی و بدون خواندن `ledger_account_balance`/`account_balance`. سرفصل فقط اگر opening یا گردش دوره غیرصفر باشد برمی‌گردد؛ گردش بدهکار و بستانکارِ برابر دلیل حذف ردیف نیست؛ اصل و معکوس هرکدام با جهت ثبت‌شدهٔ خود در تاریخ خود وارد می‌شوند (بدون خالص‌سازی).
- `totals` جمع همان شش ستون پس از محاسبهٔ ستون‌ها در SQL (نه خالص‌کردن کل دفتر)؛ `isBalanced` با برابری NUMERIC در هر سه جفت ستون (اول دوره/گردش/پایان) محاسبه می‌شود و فقط توازن گزارش را نشان می‌دهد، نه صحت تک‌تک اسناد.
- **guard ناسازگاری ارز فقط درون‌دامنه است**: آرتیکل POSTED با `je.currency_id = :currency_id` که سرفصل خودش واحد دیگری دارد (وگرنه بی‌صدا از گزارش حذف می‌شد) → شکست کل گزارش؛ ناسازگاری ارزِ خارج از این گزارش (سمت آرتیکل در واحد پول دیگری) این گزارش را از کار نمی‌اندازد. مبلغ NaN/±Infinity درون‌دامنه → شکست کل گزارش.

#### فایل‌های تغییرکرده

- `src/application/contracts/itrialbalancerepository.h` (جدید): `TrialBalanceRow` (هشت فیلد whitelist)، `TrialBalanceTotals` (شش مبلغ)، `TrialBalanceLookupResult` با تمایز `Found`/`NotFound`/`Failed` و `isBalanced`؛ قرارداد `ITrialBalanceRepository::queryTrialBalance(...)` جدا از Repositoryهای مالی و از `ledger_account_balance`/GL Inquiry.
- `src/application/trialbalanceservice.{h,cpp}` (جدید): اعتبارسنجی `currencyId > 0`، بازهٔ معتبر و `from < to` و سقف ۳۶۶ روز پیش از Repository؛ نگاشت `NotFound`→`CURRENCY_NOT_FOUND`، `Failed`→`TRIAL_BALANCE_FAILED` با پیام عمومی ثابت؛ عبور بدون‌تغییر `rows`/`totals`/`isBalanced` (گزارش نامتوازن خطا نمی‌شود).
- `src/infrastructure/repository/trialbalancerepository.{h,cpp}` (جدید): SELECT پارامتری واحد (یک snapshot) با CTEهای `entry_agg → eligible → computed → split` و CTE `flags`؛ `SUM() OVER ()` برای جمع ستون‌ها و `isBalanced`؛ تمایز ردیف فقط-flag (id NULL)؛ مقادیر NUMERIC فقط با CAST به TEXT به خروجی می‌رسند.
- `src/web/trialbalancecontroller.{h,cpp}` (جدید): شمارش/تکرار/پارس پارامترها (`parseStrictIsoDate`، `parsePositiveId`)، نگاشت سرویس→HTTP و سریال‌سازی `data`/`rows`/`totals`/`isBalanced`؛ بدون SQL و بدون تکرار قواعد هسته.
- `src/web/httprouter.{h,cpp}`، `src/main.cpp`، `CMakeLists.txt` (اصلاح): ثبت route `GET /api/v1/trial-balance`، setter نگه‌دارنده، سیم‌کشی و ثبت sourceها و لاگ endpoint.
- `tests/trial_balance_service_test.cpp` (جدید): تست مستقل سرویس با fake Repository (۷ تابع).
- `docs/PROJECT_CONTEXT.md` و `docs/PROJECT_HISTORY.md` (اصلاح): ثبت وضعیت و شواهد و محدودیت‌ها.

#### شواهد (جدا از هم)

- **Build:** `cmake --build /home/it4850/Projects/build-CoreBanking-Desktop-Debug -j2` موفق؛ target اصلی `CoreBanking` کامپایل/لینک شد (فایل‌های جدید در target ثبت‌شده‌اند).
- **تست Service با fake:** `tests/trial_balance_service_test.cpp` با `g++ -std=c++17 -fPIC ... Qt5Core` کامپایل و اجرا شد؛ ۷ تابع (اعتبار currencyId/بازه/سقف، نگاشت NotFound، Failed بدون درز متن خطا و بدون نتیجهٔ ناقص، عبور Ok از جمله دقت `1935.12345678`، گزارش نامتوازن `isBalanced=false` بدون خطا، گزارش خالی با جمع صفر و متوازن)؛ خروجی ۰.
- **SELECT خواندنی مستقل (`corebanking_reader`) از خود SQL گزارش** (متن کامل CTE با literals درج‌شده): (۱) بازهٔ کامل `[2026-11-01, 2026-12-01)` → دو ردیف مطابق محاسبهٔ مستقل: سرفصل ۱ (`od=0, oc=0, pd=1750, pc=170, cd=1580, cc=0`) و سرفصل ۲ (`od=0, oc=0, pd=185.12345678, pc=1765.12345678, cd=0, cc=1580.00000000`)؛ جمع‌ها `tot_od=0, tot_oc=0, tot_pd=1935.12345678, tot_pc=1935.12345678, tot_cd=1580, tot_cc=1580.00000000`؛ `is_balanced=t`؛ `currency_found=1`، `currency_mismatches=0`، `nonfinite_count=0`. (۲) مرز `[2026-11-21, 2026-11-22)` → opening منتقل‌شده 1500/1500 و گردش بدهکار/بستانکار دوره شامل جفت اصل/معکوس هم‌تاریخ (250/170 و 170/250) و بستن 1580/1580. (۳) بازهٔ قبل از اولین ثبت → فقط یک ردیف flag با `id=NULL, currency_found=1`. (۴) ارز 999999 → `currency_found=0, currency_mismatches=0, nonfinite_count=0`. (۵) تشخیص scoped در برابر global: با دادهٔ فعلی هر دو ۰ و ۲۲ آرتیکل POSTED درون‌دامنه وجود دارد؛ scoping ناسازگاری به `je.currency_id = :currency_id` با بازبینی کد تأیید می‌شود (نمی‌توان با دادهٔ واقعی تک‌ارز ناسازگاری غیرصفر ساخت، چون بدون write مجاز نیست).
- **HTTP پایان‌به‌پایان با curl روی باینری نهایی (اجرای موقت تأییدشده، 2026-11-25):** باینری `.../build-CoreBanking-Desktop-Debug/CoreBanking` با اتصال عادی/نقش `corebanking` اجرا شد؛ فرایند پاسخ‌دهندهٔ `*:8080` با `pgrep -x CoreBanking` → pid 13158 و `readlink /proc/13158/exe` همان باینری مبدأ ثبت شد و پس از آزمون با SIGTERM متوقف شد (exit 143؛ شنوندهٔ 8080 حذف شد). نتایج: ۲۰۰ غیرخالی بازهٔ کامل (سرفصل ۱ `od=0,oc=0,pd=1750,pc=170,cd=1580,cc=0`؛ سرفصل ۲ `od=0,oc=0,pd=185.12345678,pc=1765.12345678,cd=0,cc=1580.00000000`؛ جمع‌ها `tot_od=0,tot_oc=0,tot_pd=1935.12345678,tot_pc=1935.12345678,tot_cd=1580,tot_cc=1580.00000000`؛ `isBalanced=true`)؛ مرز `from` شامل/`to` خارج (`[11-18,11-19)` و `[11-21,11-22)` با opening منتقل 1500/1500 و گردش 420/420)؛ ماندهٔ منتقل‌شده 1580/1580 با گردش صفر در `[2026-12-01,2026-12-02)`؛ بازهٔ قبل از اولین ثبت `rows=[]` با جمع صفر و `isBalanced=true`؛ ماتریس 400 (ناقص/تکراری/سرریز/بازهٔ نامعتبر) و 404 ارز 999999 (`CURRENCY_NOT_FOUND`)؛ عدم پسرفت `GET /api/v1/ledger-accounts/2/entries` (۸ ردیف، حاوی `5.12345678`) و `GET /api/v1/journals/4|7|8` (همه 200). تطبیق شش ستون و جمع‌ها با SELECT مستقل (فرمول FILTER) دقیق بود؛ سند ۴ (بدهکار/بستانکار `5.12345678` روی سرفصل ۲) در گردش بازهٔ 11-18 وارد شد و سندهای ۷ (120) و ۸ (120) هر دو وارد گردش همان روز 2026-11-21 شدند (نه جداسازی بین‌دوره‌ای).

#### اجرانشده‌ها و محدودیت‌ها

- **ایزولاسیون شبکه و صدور مجوز اجرا:** bind برنامه `QHostAddress::Any` (شنوندهٔ `*:8080`) و کارت `enp2s0` با IP `192.168.2.17/24` و default route (`via 192.168.2.1`) فعال است و فایروال میزبان بدون دسترسی root قابل بازرسی نیست؛ در گام نخست به همین دلیل سرور روشن نشد. سپس **اجرای موقت برای آزمون محلی روی همین کامپیوتر تأیید شد** و آزمون HTTP با curl روی `localhost:8080` روی همان فرایند (pid ثبت‌شده) انجام و فرایند پس از پایان خاموش شد. هیچ تغییری در bind/پورت/اتصال/نقش/فایروال/داده انجام نشد.
- مسیر `500` واقعی، گزارش چندارزی، فیلتر non-POSTED و گزارش نامتوازن واقعی با دادهٔ فعلی (تک‌ارز و همهٔ سندها `POSTED`) قابل تمرین نبودند؛ رد ناسازگاری ارز/مبلغ غیرمتناهی و تمایز خالی/ناموجود با SELECT خواندنی و بازبینی کد پوشش داده شد.
- مسیر HTTP بدون احراز هویت/مجوز است، روی listener موجود برنامه ثبت شده و آمادهٔ انتشار عمومی نیست؛ تنظیمات شبکه/اتصال برنامه تغییر نکرد.
- گزارش در لحظهٔ خواندن از آرتیکل‌های `journal_entry` موجود (`status='POSTED'`) محاسبه می‌شود و «snapshot» در این مرحله فقط read snapshotِ واحد همان SELECT پارامتری است (تصویر نقطه‌ای از اسناد موجود)، نه snapshot تاریخیِ قفل‌شده/آرشیوشدهٔ مبالغ؛ هر تغییر بعدیِ اسناد در گزارش‌های بعدی منعکس می‌شود.
- هیچ SQL نوشتنی، DDL/Migration، تغییر داده، درخواست مالی یا Git write انجام نشد؛ گزارش api موجود و جدول `currency` دست‌نخورده؛ همهٔ تغییرات بدون stage/commit باقی مانده‌اند.

### 18.45 اضافه‌برداشت در Withdrawal — هستهٔ داخلی (2026-11-28)

#### دامنه و مبنا

- SHA مبدأ: `3f254818709b428ee68bfd8b27975c4f3978b68c` (HEAD تمیز؛ همهٔ تغییرها فقط همین مرحله).
- دامنه فقط `POST /api/v1/withdrawals`. رفتار Transfer، Deposit و Reversal تغییر نکرد؛ در مسیرهای مشترک فقط یک متد جدید به قرارداد `IJournalRepository` اضافه شد و هیچ کوئری/ترتیب/قاعدهٔ موجود تغییر نکرد.
- بدهی = ماندهٔ منفی همان `account_balance.ledger_balance` حساب مشتری. گردش `SOURCE` و سند دوآرتیکلی روی همان سرفصل سپردهٔ مشتری (LIABILITY) حفظ شد؛ هیچ حساب/سرفصل بدهی یا مطالبات جدا ساخته نشد.
- هیچ Migration/DDL، SQL نوشتنی، تغییر داده، درخواست مالی یا Git write انجام نشد. تنها SQL اجراشده read-only با `corebanking_reader` بود.

#### تغییرات پیاده‌سازی

- `src/application/contracts/ijournalrepository.h`: افزودن `WithdrawalLedgerCapacityResult` با وضعیت‌های `WithinLimit`/`WouldCrossZero`/`NotFound`/`Failed` و متد `checkWithdrawalLedgerCapacity(customerLedgerAccountId, amount)`.
- `src/infrastructure/repository/journalrepository.{h,cpp}`: پیاده‌سازی متد با یک SELECT پارامتری روی `ledger_account_balance` که تصمیم را در PostgreSQL و NUMERIC می‌گیرد: `((debit_total + CAST(:amount AS NUMERIC)) - credit_total) <= 0`. هیچ تبدیل float یا اتکا به `available_balance` وجود ندارد. فرض: ردیف سرفصل پیش‌تر با `ensureLedgerBalanceRows` ساخته و با `lockLedgerBalanceRows` قفل شده است.
- `src/application/withdrawalservice.cpp`:
  - شاخهٔ `WithdrawalFundsStatus::WithinOverdraftCapacity` دیگر `OVERDRAFT_SETTLEMENT_NOT_CONFIGURED` برنمی‌گرداند و اجازهٔ ادامه می‌گیرد. شاخهٔ `Insufficient` و سایر اعتبارسنجی‌ها دست‌نخورده‌اند.
  - پس از `lockLedgerBalanceRows` و پیش از `appendSourceEntry`/`createDraft`/`applyWithdrawalDecrement`/`applyWithdrawalLedgerDeltas`، متد جدید صدا زده می‌شود. `WouldCrossZero` → `rejectAndCommit("OVERDRAFT_LEDGER_ZERO_CROSSING", ...)` که فقط تراکنش `REJECTED` را ثبت می‌کند و هیچ اثر مالی ندارد؛ `Failed`/`NotFound` → `rollbackFailure("LEDGER_CAPACITY_CHECK_FAILED", ...)`.
  - `checkWithdrawalFunds` بدون تغییر باقی ماند و همچنان از `ledger_balance`، Hold فعال، حداقل مانده و سقف مؤثر اضافه‌برداشت (که در snapshot زیر قفل خوانده می‌شوند) استفاده می‌کند؛ `available_balance` ذخیره‌شده مبنای تصمیم نیست.
- `tests/withdrawal_orchestration_test.cpp`: fake جدید برای متد قرارداد، تبدیل سناریوی «Overdraft رد می‌شود» به «Overdraft مجاز است»، و افزودن سناریوی `OVERDRAFT_LEDGER_ZERO_CROSSING` با بررسی نبود `appendSourceEntry`/`createDraft`/`applyWithdrawal`/`applyWithdrawalLedgerDeltas` و ثبت `REJECTED` + Commit. ترتیب فراخوانی‌ها با `journals.checkWithdrawalCapacity` به‌روز شد.
- `tests/deposit_orchestration_test.cpp` و `tests/reversal_withdrawal_orchestration_test.cpp`: فقط stub برای متد جدید interface (بدون تغییر سناریو یا رفتار).
- `docs/PROJECT_CONTEXT.md` و همین سند.

#### Build

```bash
cmake --build /home/it4850/Projects/build-CoreBanking-Desktop-Debug -j2
```

خروجی واقعی (انتهای Build):

```text
[  6%] Building CXX object CMakeFiles/CoreBanking.dir/src/infrastructure/repository/journalrepository.cpp.o
[  7%] Building CXX object CMakeFiles/CoreBanking.dir/src/infrastructure/unitofwork.cpp.o
[  8%] Linking CXX executable CoreBanking
[100%] Built target CoreBanking
```

نتیجه: موفق؛ بدون reconfigure و بدون build directory جدید.

#### آزمون‌های اجراشده (fake، بدون دیتابیس)

```bash
g++ -std=c++17 -fPIC -I. tests/withdrawal_orchestration_test.cpp \
  src/application/withdrawalservice.cpp src/application/transactionservice.cpp \
  src/domain/transaction.cpp src/web/withdrawalcontroller.cpp \
  src/web/apiresponse.cpp $(pkg-config --cflags --libs Qt5Core) \
  -o /tmp/opencode/withdrawal_orchestration_test
/tmp/opencode/withdrawal_orchestration_test
```

نتیجهٔ واقعی: `All withdrawal orchestration tests passed`.

```bash
g++ -std=c++17 -fPIC -I. tests/deposit_orchestration_test.cpp \
  src/application/depositservice.cpp src/application/transactionservice.cpp \
  src/domain/transaction.cpp src/web/depositcontroller.cpp \
  src/web/apiresponse.cpp $(pkg-config --cflags --libs Qt5Core) \
  -o /tmp/opencode/deposit_orchestration_test
/tmp/opencode/deposit_orchestration_test
```

نتیجهٔ واقعی: `All deposit orchestration tests passed`.

```bash
g++ -std=c++17 -fPIC -I. tests/reversal_withdrawal_orchestration_test.cpp \
  src/application/reversalservice.cpp src/application/transactionservice.cpp \
  src/domain/transaction.cpp $(pkg-config --cflags --libs Qt5Core) \
  -o /tmp/opencode/reversal_withdrawal_orchestration_test
/tmp/opencode/reversal_withdrawal_orchestration_test
```

نتیجهٔ واقعی: `All reversal withdrawal orchestration tests passed`.

این آزمون‌ها fake/QSQLITE-مانند هستند و جایگزین PostgreSQL، قفل واقعی، هم‌زمانی یا HTTP نیستند.

#### بررسی NUMERIC روی PostgreSQL واقعی — فقط read-only

Harness موقت خارج از مخزن (`/tmp/opencode/ledger_capacity_check.cpp`) با نقش `corebanking_reader` و فقط SELECT، متد واقعی `JournalRepository::checkWithdrawalLedgerCapacity` را روی سرفصل ۲ (سپردهٔ مشتری مشترک، ماندهٔ جاری `debit_total - credit_total = -1580`) اجرا کرد:

```text
ledger=2 amount=1000 current=-1580 status=WithinLimit
ledger=2 amount=1580 current=-1580 status=WithinLimit
ledger=2 amount=1580.00000001 current=-1580 status=WouldCrossZero
ledger=2 amount=2000 current=-1580 status=WouldCrossZero
ledger=999999 amount=1 current= status=NotFound
LEDGER_CAPACITY_READ_ONLY_CHECKS_PASSED
```

مرز دقیق صفر (`1580`) پذیرفته و یک واحد در آخرین رقم اعشار (`1580.00000001`) رد شد؛ این نشان می‌دهد مقایسه در NUMERIC و بدون گردکردن float انجام می‌شود. هیچ نوشتنی انجام نشد.

پیش‌نیاز Schema نیز read-only تأیید شد: `SELECT conname FROM pg_constraint WHERE conrelid='public.account_balance'::regclass` فقط `account_balance_pkey` و `fk_account_balance_account` را برگرداند؛ یعنی `ck_account_balance_ledger` (که `ledger_balance >= 0` را الزام می‌کرد) در دیتابیس فعلی وجود ندارد و ماندهٔ منفی حساب قابل ذخیره است. این تغییر Schema پیش‌تر توسط کاربر اعمال شده بود و در snapshot `3f25481` ثبت است؛ این مرحله هیچ DDL اجرا نکرد.

#### تکرار درخواست و هم‌زمانی — استدلال و محدودیت

- **Replay:** مسیر idempotency پیش از هر خواندن وضعیت متغیر حساب اجرا می‌شود؛ Replay همان کلید/فingerprint نتیجهٔ ذخیره‌شده (موفق یا `REJECTED`) را برمی‌گرداند و به قفل/مانده/ژورنال دست نمی‌زند. سناریوی Replay در تست fake پاس شد.
- **هم‌زمانی روی سرفصل مشترک:** هر سه نویسندهٔ `ledger_account_balance` (Deposit/Withdrawal/Reversal) پیش از نوشتن، `lockLedgerBalanceRows` را با `FOR UPDATE` صدا می‌زنند. بررسی `checkWithdrawalLedgerCapacity` پس از همین قفل اجرا می‌شود، بنابراین دو برداشت هم‌زمان از دو حساب با سرفصل مشترک سریال می‌شوند و دومی ماندهٔ به‌روزشدهٔ اولی را می‌بیند. Transfer به `ledger_account_balance` نمی‌نویسد و در این قفل شریک نیست؛ دامنهٔ این تضمین فقط Deposit/Withdrawal/Reversal است.
- **قواعد مؤثر و درج Override جدید:** `withdraw` ابتدا `lockAccountRow` را با `FOR UPDATE` می‌گیرد و سپس snapshot قواعد را می‌خواند. درج ردیف جدید در `account_balance_rule_override` به‌خاطر FK به `account` یک قفل `FOR KEY SHARE` روی همان ردیف حساب می‌گیرد که با `FOR UPDATE` تعارض دارد؛ بنابراین درج Override تا commit/rollback برداشت متوقف می‌شود. **این استدلال فقط برای INSERT معتبر است**؛ UPDATE/DELETE روی Override و همهٔ نوشتن‌های `product_balance_rule` با این مسیر سریال نمی‌شوند. تحلیل تفصیلی و طرح اصلاح در بخش 18.46 آمده است.
- **محدودیت:** هیچ آزمون هم‌زمانی واقعی (دو اتصال/دو درخواست) اجرا نشد؛ استدلال بالا از ترتیب قفل‌ها و مدل قفل PostgreSQL است، نه شاهد اجرایی.

#### HTTP و داده

- **آزمون HTTP مالی اجرا نشد.** طبق دستور صریح، بدون تأیید جداگانه هیچ درخواست مالی روی `corebanking` ارسال نشد. علاوه بر آن، جدول‌های `product_balance_rule` و `account_balance_rule_override` در حال حاضر صفر ردیف‌اند؛ سقف مؤثر اضافه‌برداشت هر حساب صفر است و بدون Rule مجاز، مسیر `WithinOverdraftCapacity` از طریق API قابل تمرین نیست.
- هیچ شناسهٔ کسب‌وکاری جدیدی ساخته نشد. دادهٔ موجود (۵ حساب، ۲ سرفصل، ماندهٔ سرفصل ۲ برابر `-1580`) دست‌نخورده ماند.

#### محدودیت‌ها و اجرانشده‌ها

- آزمون HTTP واقعی اضافه‌برداشت و `422 OVERDRAFT_LEDGER_ZERO_CROSSING` روی دیتابیس اصلی اجرا نشده است (نیازمند تأیید جداگانه + Rule اضافه‌برداشت).
- هم‌زمانی واقعی، Fault Injection، Rollback/Commit نامشخص و رفتار با Rule سطح محصولِ هم‌زمان آزمون نشده‌اند.
- ناوردای `debit - credit <= 0` بر پایهٔ `ledger_account_balance` نگهداری‌شده است، نه بازمحاسبهٔ مستقیم از `journal_entry`؛ در صورت drift تاریخی بین این دو، بررسی ممکن است با Trial Balance اختلاف داشته باشد.
- سقف مؤثر همچنان سیاست فعلی snapshot را دارد (فعال‌بودن اضافه‌برداشت محصول و Override و `LEAST` سقف‌ها)؛ این مرحله سیاست Rule را بازتعریف نکرد.
- تسویه/بازپرداخت بدهی اضافه‌برداشت، برگشت برداشتِ مصرف‌کنندهٔ اضافه‌برداشت و مسیر Transfer نیازمند تسویه همچنان خارج از دامنه‌اند.

### 18.46 بازبینی مرحلهٔ اضافه‌برداشت — Savepoint مسیر رد و تحلیل هم‌زمانی قواعد (2026-11-28)

#### دامنه

- مبنا همان `3f25481` و تغییرهای uncommitted مرحلهٔ 18.45 است. فقط `POST /api/v1/withdrawals` بازبینی/اصلاح شد.
- Transfer، Deposit، Reversal و Schema تغییر نکردند. هیچ Git write، DDL، SQL نوشتنی یا درخواست مالی اجرا نشد. تنها SQL اجراشده read-only با `corebanking_reader` بود.

#### ۱) مسیر `ensureLedgerBalanceRows → lockLedgerBalanceRows → checkWithdrawalLedgerCapacity → rejectAndCommit` و اصلاح نقص

**مسیر فعلی (پس از اصلاح):**

- `src/application/withdrawalservice.cpp:466` — `beginWithdrawalLedgerSavepoint` (SAVEPOINT `withdrawal_ledger_guard`).
- `src/application/withdrawalservice.cpp:479` — `ensureLedgerBalanceRows` (ممکن است ردیف‌های `ledger_account_balance` را بسازد).
- `src/application/withdrawalservice.cpp:493` — `lockLedgerBalanceRows` (`FOR UPDATE` روی ردیف‌های سرفصل).
- `src/application/withdrawalservice.cpp:521` — `checkWithdrawalLedgerCapacity` (مقایسهٔ NUMERIC روی همان ردیف قفل‌شده).
- `src/application/withdrawalservice.cpp:537` — در حالت `WouldCrossZero`، `rollbackWithdrawalLedgerSavepoint` (یعنی `ROLLBACK TO SAVEPOINT` + `RELEASE`).
- `src/application/withdrawalservice.cpp:546` — سپس `rejectAndCommit("OVERDRAFT_LEDGER_ZERO_CROSSING", ...)`.
- `src/application/withdrawalservice.cpp:557` — در مسیر موفق، `releaseWithdrawalLedgerSavepoint` پیش از هر نوشتن مالی.
- پیاده‌سازی: `src/infrastructure/repository/journalrepository.cpp:225/239/265`.

**نقصی که پیش از این اصلاح وجود داشت:** `ensureLedgerBalanceRows` پیش از بررسی ظرفیت اجرا می‌شد. اگر ردیف `ledger_account_balance` برای یکی از دو سرفصل وجود نداشت، همان‌جا INSERT می‌شد؛ سپس اگر بررسی ظرفیت `WouldCrossZero` برمی‌گرداند، `rejectAndCommit` کل تراکنش را commit می‌کرد و در نتیجه یک `422` می‌توانست ردیف GL جدید (با مقدار صفر) باقی بگذارد. این خلاف قرارداد «رد فقط وضعیت `REJECTED`» بود.

**رفتار پس از اصلاح:** در حالت `OVERDRAFT_LEDGER_ZERO_CROSSING`، Savepoint به عقب برمی‌گردد و هر ردیف `ledger_account_balance` که در همین تلاش ساخته شده باشد حذف می‌شود؛ سپس `rejectAndCommit` اجرا می‌شود. تنها چیزی که commit می‌شود ردیف `transaction` است که **پیش از** Savepoint ساخته شده و با `transactionService.reject` به `REJECTED` + `result_code`/`result_message` می‌رسد. هیچ `journal`، `journal_entry`، تغییر `account_balance`، و هیچ ردیف/تغییر `ledger_account_balance` جدیدی commit نمی‌شود. اگر `ensure` یا `lock` یا بررسی ظرفیت با خطای واقعی شکست بخورد، مسیر `rollbackFailure` کل تراکنش را rollback می‌کند (Savepoint هم با آن از بین می‌رود).

**تست رگرسیون:** در `tests/withdrawal_orchestration_test.cpp`، سناریوی `testLedgerZeroCrossingIsRejectedWithoutFinancialEffect` علاوه بر نبود `appendSourceEntry`/`createDraft`/`applyWithdrawal`/`applyWithdrawalLedgerDeltas` و ثبت `REJECTED` + commit، اکنون بررسی می‌کند `journals.rollbackLedgerSavepoint` صدا زده شده و `journals.releaseLedgerSavepoint` صدا زده نشده است. تست ترتیب موفق نیز `beginLedgerSavepoint` را پیش از `ensureLedger` و `releaseLedgerSavepoint` را پس از `checkWithdrawalCapacity` و پیش از `appendSourceEntry` تأیید می‌کند.

**محدودیت:** این تست fake فقط ترتیب/فراخوانی قرارداد را اثبات می‌کند، نه رفتار واقعی `SAVEPOINT`/`ROLLBACK TO` در PostgreSQL. رفتار واقعی دیتابیس در این مرحله با HTTP آزمون نشد.

#### ۲) هم‌زمانی `product_balance_rule` و `account_balance_rule_override` — INSERT/UPDATE/DELETE جداگانه

**زمان خواندن قواعد:** `withdraw` ابتدا در `src/application/withdrawalservice.cpp:335` ردیف حساب را با `SELECT ... FROM account ... FOR UPDATE` قفل می‌کند (`src/infrastructure/repository/accountstaterepository.cpp:43`). سپس در `src/application/withdrawalservice.cpp:373` تابع `loadLockedAccountSnapshot` را صدا می‌زند که در `src/infrastructure/repository/balancerepository.cpp:56` با `FOR UPDATE OF a, b` ردیف حساب و مانده را قفل می‌کند، اما زیرکوئری‌های `product_balance_rule` و `account_balance_rule_override` در همان SELECT **بدون هیچ قفل ردیفی** خوانده می‌شوند. یعنی قواعد در یک snapshot خوانده می‌شوند که با `FOR UPDATE` حساب/مانده محافظت می‌شود، نه با قفل ردیف‌های قاعده.

**Schema (read-only):** هر دو جدول FK به والد دارند (`account_balance_rule_override.account_id → account(id) ON DELETE RESTRICT` و `product_balance_rule.product_id → product(id) ON DELETE RESTRICT`) و EXCLUDE gist روی بازهٔ زمانی. این EXCLUDE فقط نوشتن‌های هم‌پوشانِ همان جدول را با هم تعارض می‌دهد، نه خواندن Withdrawal را.

**نتیجهٔ بررسی جداگانه:**

| عملیات نویسنده | قفل والد | آیا با `withdraw` سریال می‌شود؟ |
|---|---|---|
| INSERT `account_balance_rule_override` | FK یک `FOR KEY SHARE` روی ردیف `account` می‌گیرد | **بله** — با `FOR UPDATE` حساب تعارض دارد و تا commit/rollback برداشت بلوکه می‌شود |
| UPDATE `account_balance_rule_override` (بدون تغییر `account_id`) | FK دوباره بررسی نمی‌شود؛ قفل والد گرفته نمی‌شود | **خیر** — می‌تواند هم‌زمان commit شود و snapshot مقدار قدیمی را ببیند |
| UPDATE `account_balance_rule_override` با تغییر `account_id` | فقط والد جدید بررسی می‌شود؛ والد قدیمی قفل نمی‌شود | **خیر** (قابل اتکا نیست) |
| DELETE `account_balance_rule_override` | حذف فرزند نیازی به قفل والد ندارد | **خیر** |
| INSERT / UPDATE / DELETE `product_balance_rule` | FK یک `FOR KEY SHARE` روی ردیف `product` می‌گیرد، اما `withdraw` ردیف `product` را قفل نمی‌کند | **خیر** |

بنابراین ادعای قبلی که «FK درج Override را پوشش می‌دهد» فقط برای **INSERT** معتبر است و به UPDATE/DELETE یا `product_balance_rule` تعمیم داده نمی‌شود. در سطح READ COMMITTED، snapshot قواعد می‌تواند مقدار قبل از یک UPDATE/DELETE هم‌زمان را ببیند و تصمیم سقف اضافه‌برداشت با قاعدهٔ commit‌شدهٔ جدید هم‌راستا نباشد.

**طرح پیشنهادی (اجرا نشد؛ نیازمند تأیید):**

- **قرارداد نویسندهٔ قواعد (بدون DDL):**
  - هر نویسندهٔ `account_balance_rule_override` (INSERT/UPDATE/DELETE) در همان تراکنش ابتدا `SELECT id FROM account WHERE id = :account_id FOR UPDATE` (یا `FOR NO KEY UPDATE`) بگیرد.
  - هر نویسندهٔ `product_balance_rule` (INSERT/UPDATE/DELETE) در همان تراکنش ابتدا `SELECT id FROM product WHERE id = :product_id FOR UPDATE` بگیرد.
- **تغییر لازم در Withdrawal (در دامنه):** پس از `lockAccountRow` و پیش از `loadLockedAccountSnapshot`، یک `SELECT id FROM product WHERE id = :product_id FOR SHARE` اضافه شود. `FOR SHARE` با `FOR UPDATE` نویسنده تعارض دارد و با سایر خواننده‌ها سازگار است.
- **ترتیب قفل الزامی برای جلوگیری از Deadlock:** `account → product → account_balance → holds`. نویسندهٔ Override فقط `account`، نویسندهٔ Product Rule فقط `product`، و Withdrawal هر دو را به همین ترتیب می‌گیرد.
- **محدودیت این طرح:** قرارداد نویسندهٔ قواعد یک مسیر خارج از دامنهٔ فعلی است (هرچند امروز هیچ API/کد نویسندهٔ Rule وجود ندارد و جدول‌ها خالی‌اند) و افزودن قفل `product` رفتار قفل Withdrawal را تغییر می‌دهد. طبق دستور، پیش از اجرا توقف و تأیید گرفته می‌شود.

**گزینه‌های نیازمند DDL/تغییر خارج از دامنه (اجرا نشد):** افزودن ستون نسخه + Trigger روی جدول‌های Rule و بازخوانی/Retry در Withdrawal، یا استفاده از isolation سطح `SERIALIZABLE` و Retry در `UnitOfWork` مشترک. هیچ‌کدام بدون تأیید پیاده نشدند.

**آزمون هم‌زمانی واقعی:** اجرا نشد. تحلیل بالا از مدل قفل PostgreSQL و متن کوئری‌هاست، نه شاهد اجرایی.

#### ۳) Build و تست‌های این بازبینی

```bash
cmake --build /home/it4850/Projects/build-CoreBanking-Desktop-Debug -j2
```

نتیجهٔ واقعی: `[100%] Built target CoreBanking`.

```bash
/tmp/opencode/withdrawal_orchestration_test
```

نتیجهٔ واقعی: `All withdrawal orchestration tests passed`.

```bash
/tmp/opencode/deposit_orchestration_test
```

نتیجهٔ واقعی: `All deposit orchestration tests passed`.

```bash
/tmp/opencode/reversal_withdrawal_orchestration_test
```

نتیجهٔ واقعی: `All reversal withdrawal orchestration tests passed`.

هر سه فایل تست پس از افزودن سه متد Savepoint به fakeها دوباره کامپایل و اجرا شدند. این‌ها fake هستند و جایگزین PostgreSQL/قفل/هم‌زمانی/HTTP نیستند.

#### ۴) طرح آزمون واقعی با باینری تازه (اجرا نشده)

**پیش‌نیازها (همه نیازمند تأیید جداگانه؛ هیچ‌کدام اجرا نشد):**

1. ساخت Rule با SQL دستی توسط کاربر (مدل مجاز به نوشتن نیست): یک `product_balance_rule` برای محصول حساب آزمایشی با `overdraft_enabled = TRUE`، `overdraft_limit >= 1580`، `minimum_balance = 0`، `effective_from` در گذشته و `effective_to = NULL`. در صورت نیاز به آزمون Override، یک `account_balance_rule_override` با `overdraft_enabled = TRUE` و سقف مشخص.
2. انتخاب/ساخت حساب آزمایشی با `ledger_account_id = 2` و `ledger_balance` معلوم. توجه: هر ۵ حساب فعلی روی سرفصل ۲ هستند و ماندهٔ خالص GL آن `-1580` است؛ ظرفیت مشترک فعلی ۱۵۸۰ واحد است.
3. ثبت مقادیر پایه با SELECT: `account_balance` حساب‌ها، `ledger_account_balance` سرفصل ۲، و شمارش `journal`/`journal_entry`.

**سناریوها:**

- **A — برداشت موفق تا سقف:** با سقف مؤثر ۱۰۰، برداشت `100` → انتظار موفقیت، کاهش ۱۰۰ از `account_balance`، افزایش ۱۰۰ در `debit_total` سرفصل ۲.
- **B — رد یک واحد بالاتر از سقف:** برداشت `100.00000001` → انتظار `422` با کد موجودی/سقف (نه Zero-Crossing)، بدون Journal/Entry و بدون تغییر مانده.
- **C — پذیرش در صفر GL:** با سقف مؤثر حداقل برابر ظرفیت باقی‌ماندهٔ سرفصل (`R = -(debit_total - credit_total)` فعلی)، برداشت دقیقاً `R` → انتظار موفقیت و رسیدن `debit_total - credit_total` به `0`.
- **D — رد عبور از صفر GL:** پس از C، برداشت `0.00000001` → انتظار `422 OVERDRAFT_LEDGER_ZERO_CROSSING`، فقط تراکنش `REJECTED`، بدون ردیف GL/Journal/Entry جدید.
- **E — Replay:** تکرار درخواست موفق A با همان `idempotencyKey` و همان payload → انتظار همان نتیجهٔ ذخیره‌شده، بدون Journal دوم و بدون تغییر مالی جدید.
- **F — رقابت دو حساب روی سرفصل مشترک:** دو برداشت هم‌زمان از دو حساب با مجموع بیشتر از ظرفیت باقی‌مانده → انتظار موفقیت یکی و `422` دیگری. **هشدار:** سرور محلی تک‌ریسمانی/با Connection مشترک است؛ برای هم‌پوشانی واقعی دو تراکنش PostgreSQL باید دو Connection مستقل یا Harness جدا استفاده شود، وگرنه این سناریو فقط ترتیب سریال را نشان می‌دهد.

**SELECTهای تأیید پیشنهادی:**

```sql
SELECT account_id, ledger_balance, available_balance
FROM public.account_balance WHERE account_id IN (:a, :b);

SELECT ledger_account_id, debit_total, credit_total,
       debit_total - credit_total AS net
FROM public.ledger_account_balance WHERE ledger_account_id = 2;

SELECT id, status, result_code, result_message
FROM public.transaction WHERE idempotency_key = :key;

SELECT j.id, j.status, je.sequence_no, je.ledger_account_id,
       je.debit_amount, je.credit_amount
FROM public.journal j
JOIN public.journal_entry je ON je.journal_id = j.id
WHERE j.transaction_id = :transaction_id;

SELECT count(*) FROM public.journal WHERE transaction_id = :transaction_id;
```

برای سناریوی D باید `count(*)` ژورنال صفر باشد و هیچ ردیف `ledger_account_balance` جدیدی (نسبت به قبل) اضافه نشده باشد.

**وضعیت:** هیچ‌یک از سناریوهای HTTP اجرا نشد؛ نه Rule ساخته شد و نه درخواست مالی ارسال شد. اجرای آن‌ها نیازمند تأیید جداگانه است.

#### ۵) محدودیت‌های باقی‌مانده

- آزمون HTTP مالی اضافه‌برداشت، `422 OVERDRAFT_LEDGER_ZERO_CROSSING`، Replay واقعی و رقابت دو حساب اجرا نشده است.
- رفتار واقعی `SAVEPOINT`/`ROLLBACK TO` در رد برداشت فقط با fake بررسی شده، نه با PostgreSQL واقعی.
- هم‌زمانی UPDATE/DELETE روی Override و همهٔ نوشتن‌های `product_balance_rule` تضمین نشده و طرح اصلاح آن نیازمند تأیید است.
- ناوردای `debit - credit <= 0` بر پایهٔ `ledger_account_balance` نگهداری‌شده است، نه بازمحاسبهٔ مستقیم از `journal_entry`.
- تسویه/بازپرداخت بدهی، برگشت برداشتِ مصرف‌کنندهٔ اضافه‌برداشت و مسیر Transfer نیازمند تسویه همچنان خارج از دامنه‌اند.

### 18.47 آماده‌سازی حساب پس‌انداز `03` روی سرفصل `20600101` — فقط از API (2026-11-29)

#### محدوده و پیش‌شرط

- تأیید صریح کاربر برای ساخت چهار رکورد پیکربندی و افتتاح دقیقاً یک حساب در دیتابیس موجود `corebanking`. هیچ دیتابیس جدیدی ساخته نشد.
- اتصال API بررسی شد: `src/infrastructure/database.cpp` به `localhost:5432/corebanking` با کاربر `corebanking` وصل می‌شود. سرور محلی از Build موجود (`/home/it4850/Projects/build-CoreBanking-Desktop-Debug/CoreBanking`) اجرا شد و `GET /api/v1/health` پاسخ `200` داد. مقایسهٔ پاسخ `GET /api/v1/ledger-accounts`، `/account-types`، `/currencies` و `/products` با `SELECT`های read-only تطابق کامل داشت (۲ سرفصل، ۱ نوع حساب `10`، ارز `IRR` id=1، ۱ محصول).
- پیش‌بررسی read-only با `corebanking_reader`: ارز IRR (id=1) ACTIVE، شعبهٔ id=1 ACTIVE، مشتریان 1..4 ACTIVE، و کد سرفصل `20600101` و کد نوع حساب `03` هر دو غایب (count=0). محیط با گزارش قبلی یکسان بود.

#### رکوردهای ساخته‌شده از API

| موجودیت | شناسه | جزئیات | پاسخ |
|---|---|---|---|
| سرفصل `ledger_account` | 3 | code=`20600101`، LIABILITY، currencyId=1، isPostable=true، ACTIVE | `201` |
| نوع حساب `account_type` | 2 | code=`03`، currencyId=1، ACTIVE | `201` |
| محصول `product` | 2 | code=`SAV-03-IRR`، accountTypeId=2، currencyId=1، ACTIVE، effectiveFrom=2026-01-01، effectiveTo=null | `201` |
| نگاشت `product_ledger_mapping` | 2 | productId=2، accountTypeId=2، currencyId=1، ledgerAccountId=3، ACTIVE، effectiveFrom=2026-01-01، effectiveTo=null | `201` |

هیچ POST نتیجهٔ مبهم نداشت؛ همه `201` با بدنهٔ کامل برگرداندند و نیازی به Retry نبود.

#### پیش‌بررسی پیش از افتتاح

- کوئری read-only با همان JOIN/شرط‌های `AccountOpeningService` نشان داد دقیقاً **یک** نگاشت مؤثر (id=2) برای محصول 2 وجود دارد.
- `ledger_account_balance` برای سرفصل 3 صفر ردیف بود.

#### افتتاح حساب

`POST /api/v1/accounts` با `{"productId":2,"openingBranchId":1,"ownerCustomerIds":[1]}` → `201 Created`:

- account id=6، accountNumber=`0300000000019` (تولیدشده توسط API)، accountTypeId=2، productId=2، currencyId=1، openingBranchId=1، ledgerAccountId=3، productLedgerMappingId=2، status=ACTIVE.

#### تأیید read-only پس از افتتاح

- پیشوند شماره حساب `03` است.
- حساب ACTIVE و مالکیت مشتری 1 ACTIVE ثبت شده است.
- `account_balance`: `ledger_balance=0`، `available_balance=0`.
- `account_hold` برای حساب 6 صفر ردیف (و `account_hold_status` فعال صفر).
- `account.ledger_account_id=3` که کد آن `20600101` است.
- `ledger_account_balance` برای سرفصل 3 همچنان صفر ردیف.
- تعداد حساب‌های محصول 2 دقیقاً ۱ است.

#### محدودیت‌ها

- این مرحله فقط آماده‌سازی حساب است؛ آزمون Savepoint/`OVERDRAFT_LEDGER_ZERO_CROSSING` مسیر رد برداشت جزو این اجرا نبود.
- هیچ Rule اضافه‌برداشت، درخواست مالی، SQL نوشتنی/DDL، تغییر کد یا Git انجام نشد. سرور محلی پس از آزمون متوقف شد.

### 18.48 پیاده‌سازی سیاست اضافه‌برداشت فقط‌برداشت — Migration 019 + اتصال Withdrawal (2026-11-30)

#### دامنه و مرز اجرا

- فقط ویرایش فایل. Migration اعمال نشد، هیچ DDL/SQL نوشتنی، Build، تست، درخواست مالی یا Git write اجرا نشد. تنها SQL اجراشده read-only با `corebanking_reader` برای تأیید immutability و نصب `btree_gist` بود.
- مبنای طراحی: گزارش نهایی مرحلهٔ بازبینی (سه اصلاح: ابطال/تاریخچه، قفل/دسترسی، مبلغ/`available_balance`) و تصمیم مالک پروژه: هر سه جدول مالک `corebanking` هستند؛ نقش جدید/privilege/`SECURITY DEFINER`/اعتبارنامه/مسیر ادمین اضافه نشد؛ bypass نوشتن مستقیم ریسک باقی‌ماندهٔ پذیرفته‌شده و defer‌شده است.
- Deposit، Transfer، Reversal و قواعد مشترک (`product_balance_rule`, `account_balance_rule_override`) تغییر نکردند.

#### فایل‌های تغییرکرده

- `database/schema/019_withdrawal_overdraft_policy.sql` (جدید؛ DRAFT، اعمال‌نشده).
- `src/application/contracts/ibalancerepository.h`: افزودن `WithdrawalOverdraftLimitResult` و سه متد `lockWithdrawalProductGate`/`captureWithdrawalDecisionTimestamp`/`readWithdrawalOverdraftLimit`.
- `src/infrastructure/repository/balancerepository.{h,cpp}`: پیاده‌سازی گیت محصول (`SELECT ... FOR SHARE OF p`)، گرفتن `decision_ts` با دقت میکروثانیه (`to_char(statement_timestamp() AT TIME ZONE 'UTC', '...US') || '+00'`)، و خواندن سیاست با `LEFT JOIN` و `::text` برای حفظ دقت NUMERIC.
- `src/application/withdrawalservice.cpp`: گیت محصول پس از قفل حساب و پیش از قفل مانده/Hold، گرفتن یک `decision_ts` در دستور جدا، خواندن سیاست در دستور جدا، و استفادهٔ همان `effectiveLimit` در `checkWithdrawalFunds` و `applyWithdrawalDecrement`.
- `tests/withdrawal_orchestration_test.cpp`: fake سه متد جدید، ترتیب فراخوانی جدید، و سناریوهای سقف دقیق/fallback صفر/خطای خواندن سیاست/خطای گیت/خطای timestamp؛ جداسازی صریح fake از توالی واقعی Savepoint.
- `tests/deposit_orchestration_test.cpp` و `tests/reversal_withdrawal_orchestration_test.cpp`: فقط stub سه متد جدید interface.
- `tests/withdrawal_overdraft_race_test.cpp` (جدید؛ آماده، اجرانشده): harness هم‌زمانی واقعی PostgreSQL برای race فعال‌سازی اول؛ assert شناسهٔ واقعی activation و cap حتی وقتی Grant وجود ندارد.
- `tests/withdrawal_overdraft_acceptance.sh` (جدید؛ آماده، اجرانشده): آزمون واقعی HTTP/PostgreSQL مسیر رد Savepoint.
- `docs/PROJECT_CONTEXT.md` و همین سند.

#### Migration 019 — تصمیم‌های DDL

- `product_overdraft_activation`: `effective_from = created_at` (شروع فوری)، `effective_to` اصلی immutable، ابطال جداگانه در `revoked_at` و ترمینال؛ EXCLUDE gist روی `tstzrange(effective_from, LEAST(effective_to, revoked_at), '[)')` نگه داشته شد (نه Trigger-only). یک active به‌ازای محصول با ایندکس یکتا.
- `product_overdraft_policy`: نسخه‌های append-only؛ ویرایش سقف = supersede ردیف جاری + درج ردیف جدید با همان `activation_id`؛ `limit_amount` با scale ≤ 8 و غیرمنفی/متناهی.
- `account_overdraft_grant`: یک Grant جاری به‌ازای `(account_id, activation_id)`؛ ابطال و جانشینی ترمینال و در ستون‌های جدا؛ فعال‌سازی مجدد با `activation_id` جدید هرگز Grant قدیمی را احیا نمی‌کند.
- Triggerها: رد DELETE، رد تغییر فیلدهای هویتی/دوره/حسابرسی، رد `created_at`/`revoked_at`/`superseded_at` آینده، رد ابطال/جانشینی پیش از ایجاد، و رد Grant خارج از دوره/محصول activation. هیچ `GRANT`/`REVOKE`/`SECURITY DEFINER` در فایل نیست.

#### قرارداد مبلغ

- ورودی Withdrawal بدون تغییر: رشتهٔ اعشاری مطابق `^(?:0|[1-9][0-9]*)(?:\.[0-9]{1,8})?$` با حداقل یک رقم غیرصفر؛ مسیر JSON Number همچنان با round-trip هشت‌رقمی کنترل می‌شود.
- سقف‌های جدید و `effective_limit` فقط به‌صورت رشتهٔ اعشاری دقیق و `NUMERIC` منتقل می‌شوند؛ هیچ‌کدام از double عبور نمی‌کنند. کران بالای مسیر JSON Number همان کران دقیق نمایش هشت‌رقمی double است (نه ادعای `2^53`)؛ مسیر رشته فقط با `NUMERIC` PostgreSQL محدود می‌شود.

#### آزمون‌های آماده‌شده (اجرانشده)

- **Fake orchestration** (`tests/withdrawal_orchestration_test.cpp`): ترتیب `accounts.lockRow → balances.lockProductGate → balances.captureDecisionTimestamp → balances.lockRow → holds.lockRows → balances.snapshot → balances.readOverdraftLimit → balances.checkFunds`; استفادهٔ همان `effectiveLimit` در تصمیم و به‌روزرسانی مانده؛ fallback صفر بدون Grant؛ کدهای خطای `OVERDRAFT_POLICY_READ_FAILED`/`PRODUCT_GATE_LOCK_FAILED`/`DECISION_TIMESTAMP_FAILED`. تست Zero-Crossing همچنان rollback را پیش از ثبت `REJECTED` و commit بررسی می‌کند؛ این فقط ترتیب fake است و توالی واقعی `ROLLBACK TO SAVEPOINT` سپس `RELEASE SAVEPOINT` را اثبات نمی‌کند.
- **Race واقعی** (`tests/withdrawal_overdraft_race_test.cpp`): دو اتصال مستقل؛ ابتدا activation+policy (بدون Grant) commit می‌شود، سپس مسیر Withdrawal قفل حساب/گیت/`decision_ts`/خواندن سیاست را اجرا می‌کند و `activationId` واقعی، `productCap` دقیق، `grantId=0` و `effectiveLimit="0"` را assert می‌کند. این harness یک activation+policy آزمایشی می‌نویسد و شناسه‌ها را چاپ می‌کند؛ نیازمند تأیید جداگانه است.
- **HTTP/PostgreSQL واقعی** (`tests/withdrawal_overdraft_acceptance.sh`): `422 OVERDRAFT_LEDGER_ZERO_CROSSING`، دقیقاً یک تراکنش `REJECTED` (یافتن با `idempotency_key`)، نبود `journal`/`journal_entry`، عدم تغییر `account_balance`، و نبود ردیف `ledger_account_balance` مقصد قبل و بعد. این اسکریپت درخواست مالی ارسال می‌کند و فقط پس از تأیید و با fixtureهای آماده اجرا می‌شود.

#### اجرانشده‌ها / گام بعد

- Migration 019 اعمال نشده؛ بنابراین هیچ آزمون واقعی روی سه جدول جدید ممکن نبوده است.
- Build و هیچ تست fake/واقعی/هم‌زمانی/HTTP اجرا نشده است. این‌ها verification gap هستند، نه ادعای پاس‌شدن.
- مسیرهای ادمین برای ساخت activation/policy/grant همچنان ثبت‌نشده‌اند؛ fixtureهای آزمون واقعی باید با تأیید جداگانه ساخته شوند.
- bypass نوشتن مستقیم با نقش مالک، ریسک باقی‌ماندهٔ پذیرفته‌شده و defer‌شده به بازبینی امنیتی آینده است.

### 18.49 عملیات نوشتنی داخلی سیاست اضافه‌برداشت — فعال‌سازی/فعال‌سازی مجدد/ابطال/ویرایش سقف/Grant (2026-11-30)

#### دامنه و مرز اجرا

- فقط ویرایش فایل. Migration 019 اعمال نشد؛ هیچ DDL/SQL نوشتنی، Build، تست، درخواست مالی یا Git write اجرا نشد.
- هیچ مسیر HTTP ادمین، احراز هویت، نقش، privilege، `SECURITY DEFINER` یا اعتبارنامه اضافه نشد. هر سه جدول همچنان مالک `corebanking` هستند.
- Deposit، Transfer، Reversal و قواعد مشترک (`product_balance_rule`, `account_balance_rule_override`) تغییر نکردند.
- تصمیم معماری: به‌جای گسترش `ITransactionUnitOfWork` (که سه fake موجود را می‌شکست و مسیر مالی را دست می‌زد)، یک UnitOfWork/Repository اختصاصی برای این سطح داخلی ساخته شد.

#### فایل‌های تغییرکرده

- `src/application/contracts/ioverdraftpolicyrepository.h` (جدید): رکوردهای خواندنی (`OverdraftActivationRecord`/`OverdraftCapRecord`/`OverdraftGrantRecord`) با timestamp متن دقیق میکروثانیه و limit متن اعشاری دقیق، و متدهای قفل/خواندن/نوشتن.
- `src/application/contracts/ioverdraftpolicyunitofwork.h` (جدید): `IOverdraftPolicyUnitOfWork` + `IOverdraftPolicyUnitOfWorkFactory` اختصاصی.
- `src/application/overdraftpolicyservice.{h,cpp}` (جدید): هفت عملیات نوشتنی داخلی.
- `src/infrastructure/repository/overdraftpolicyrepository.{h,cpp}` (جدید): پیاده‌سازی QPSQL با `CAST(... AS TIMESTAMPTZ)`/`CAST(... AS NUMERIC)`؛ timestamp با `to_char(statement_timestamp() AT TIME ZONE 'UTC', 'YYYY-MM-DD HH24:MI:SS.US') || '+00'` و بدون گذر از double.
- `src/infrastructure/overdraftpolicyunitofwork.{h,cpp}` (جدید): بستهٔ تراکنش با همان state machine ایمن `UnitOfWork` موجود (شامل `CommitOutcomeUnknown`/`RollbackFailed` و بستن اتصال در حالت نامعلوم).
- `tests/overdraft_policy_orchestration_test.cpp` (جدید؛ آماده، اجرانشده): fake orchestration.
- `tests/overdraft_policy_postgres_test.cpp` (جدید؛ آماده، اجرانشده): harness واقعی PostgreSQL.
- `CMakeLists.txt`: افزودن شش منبع جدید به target اصلی.
- `docs/PROJECT_CONTEXT.md` و همین سند.

#### عملیات و ترتیب قفل

- `activateProduct`: قفل محصول `FOR UPDATE` → گرفتن timestamp → خواندن activation فعال در دستور جدا → رد اگر هر ردیف ACTIVE وجود دارد (حتی منقضی طبیعی) → درج activation + سقف اولیه. یک تراکنش.
- `reactivateProduct`: قفل محصول `FOR UPDATE` → timestamp → خواندن activation فعال → رد اگر وجود ندارد/بدون انقضا/هنوز منقضی نشده → بستن ردیف منقضی **بدون تغییر `effective_to`** → درج activation جدید با شناسهٔ جدید + سقف اولیه. یک تراکنش؛ شکست پس از بستن، کل عملیات را rollback می‌کند.
- `revokeActivation`: `findActivationProduct` (پیش‌قفل) → قفل محصول `FOR UPDATE` → timestamp → خواندن activation → فقط ACTIVE → ابطال؛ `effective_to` بازنویسی نمی‌شود.
- `editCap`: `findActivationProduct` → قفل محصول `FOR UPDATE` → timestamp → خواندن activation → فقط ACTIVE → خواندن سقف جاری → supersede سقف جاری → درج سقف جدید **با همان `activation_id`**. شکست پس از supersede کل عملیات را rollback می‌کند.
- `createGrant`/`replaceGrant`/`revokeGrant`: قفل حساب `FOR UPDATE` → خواندن محصول حساب → قفل محصول `FOR SHARE` → timestamp → خواندن activation → تطبیق محصول/ACTIVE/عدم انقضای طبیعی → خواندن Grant جاری → درج/جانشینی/ابطال. Grant جدید همیشه به `activation_id` درخواستی گره می‌خورد و انقضای آن از انقضای activation بیشتر نمی‌شود.
- یک timestamp پس از قفل‌ها گرفته و برای همهٔ نوشتن‌های همان عملیات بازاستفاده می‌شود؛ مقایسهٔ ترتیب زمان‌ها در PostgreSQL (`CAST(... AS TIMESTAMPTZ)`) انجام می‌شود، نه با مقایسهٔ رشته در C++.

#### ناورداهای حفظ‌شده

- ویرایش سقف شناسهٔ activation را تغییر نمی‌دهد و Grantهای قدیمی هرگز در دورهٔ activation جدید معتبر نمی‌شوند (Grant به activation قدیمی گره خورده است).
- فعال‌سازی مجدد فقط برای انقضای طبیعی است؛ activation منقضی‌نشده به‌صورت ضمنی جابه‌جا نمی‌شود.
- هر عملیات یک تراکنش است؛ هر شکست پس از بستن/جانشینی، کل عملیات را rollback می‌کند.

#### آزمون‌های آماده‌شده (اجرانشده)

- **Fake orchestration** (`tests/overdraft_policy_orchestration_test.cpp`): فعال‌سازی مجدد پس از انقضای طبیعی (بستن بدون تغییر `effective_to`، activation جدید، سقف روی activation جدید)؛ رد فعال‌سازی مجدد روی activation منقضی‌نشده (بدون جابه‌جایی)؛ ویرایش سقف با حفظ `activation_id` و supersede سقف جاری؛ rollback کامل روی شکست جانشینی Grant؛ رد ساخت Grant روی activation ابطال‌شده؛ ترتیب قفل حساب→محصول برای Grant و ترتیب قفل محصول برای عملیات محصول؛ رد ورودی نامعتبر پیش از شروع تراکنش؛ الزام انقضای Grant وقتی activation انقضا دارد.
- **PostgreSQL واقعی** (`tests/overdraft_policy_postgres_test.cpp`): فعال‌سازی + ویرایش سقف + ساخت Grant؛ فعال‌سازی مجدد پس از انقضای طبیعی با fixture منقضی و تأیید اینکه Grant قدیمی معتبر نمی‌شود (`readWithdrawalOverdraftLimit` → `effectiveLimit="0"`, `grantId=0`)؛ rollback روی شکست جانشینی Grant (محدودیت scale نُه‌رقمی) با بازگشت Grant قدیمی به ACTIVE. این harness ردیف fixture می‌نویسد و فقط روی محصول/حساب اختصاصی و پس از تأیید اجرا می‌شود.

#### اجرانشده‌ها / گام بعد

- Migration 019 اعمال نشده؛ هیچ آزمون واقعی روی سه جدول جدید ممکن نیست.
- Build و هیچ تست fake/واقعی اجرا نشده است؛ این‌ها verification gap هستند، نه ادعای پاس‌شدن.
- مسیرهای ادمین برای ساخت activation/policy/grant همچنان ثبت‌نشده‌اند و این سرویس فقط از کد داخلی قابل فراخوانی است.
- bypass نوشتن مستقیم با نقش مالک، ریسک باقی‌ماندهٔ پذیرفته‌شده و defer‌شده است.

#### اصلاح ۱۸.۴۹ — گارد انقضای `editCap` و آزمون‌های تکمیلی (2026-11-30)

- **اصلاح سرویس:** در `editCap` پس از قفل محصول و گرفتن `decisionTimestamp`، اگر activation با وضعیت ACTIVE ولی `effective_to <= decisionTimestamp` باشد، پیش از `readCurrentCap`/`supersedeCap`/`insertCap` با کد `OVERDRAFT_ACTIVATION_EXPIRED` رد می‌شود. مقایسه در PostgreSQL با دقت کامل انجام می‌شود و `effective_to == writer_ts` منقضی محسوب می‌شود.
- **هم‌ترازی Migration 019:** گارد INSERT در `trg_pop_guard` علاوه بر ACTIVE بودن، رد می‌کند اگر `effective_to <= NEW.created_at`؛ یعنی همان writer timestamp سقف جدید. انقضا/ابطال/فعال‌سازی مجدد تغییر نکرد. fixtureهای تاریخی سقف با `created_at` پیش از انقضا همچنان مجازند.
- **Fake:** دو سناریوی جدید برای `editCap` روی activation منقضی (کمتر از writer_ts و دقیقاً برابر) با assert نبود `supersedeCap`/`insertCap`، وجود rollback و نبود commit.
- **PostgreSQL:** مورد `editCap` روی activation منقضی‌ـACTIVE که سقف اصلی را current نگه می‌دارد و نسخهٔ جدید نمی‌سازد؛ مورد `revokeActivation` سپس `activateProduct` با شناسهٔ جدید و عدم احیای Grant قدیمی؛ و مورد `replaceGrant` با ورودی معتبر که یک trigger موقت test-only باعث شکست INSERT پس از supersession می‌شود. در این مورد سرویس خودش rollback می‌کند و harness از یک اتصال مستقل، ACTIVE و بدون‌تغییر ماندن Grant اصلی و نبود Grant جانشین را تأیید می‌کند. مورد rollback دستی قبلی به‌عنوان بررسی سطح دیتابیس حفظ شد.
- **اجرانشده‌ها:** هیچ Build/تست/PostgreSQL/SQL/Git اجرا نشد؛ در آن زمان Migration 019 اعمال‌نشده بود (بعداً توسط اپراتور اعمال و در برابر catalogها تأیید شد). trigger موقت مورد F نیازمند تأیید اپراتور برای اجرا روی دیتابیس توسعه است.

#### آماده‌سازی آزمون‌های واقعی تکمیلی — گارد INSERT سقف، مسابقهٔ معکوس، سخت‌سازی entry point و شواهد runtime (2026-11-30)

- **فایل‌های جدید:**
  - `tests/overdraft_cap_insert_guard_postgres_test.cpp` — آزمون مستقیم گارد INSERT در `trg_pop_guard`، مستقل از `editCap`. fixture منقضی‌ـACTIVE بدون سقف جاری؛ INSERT معتبر با `created_at` برابر `effective_to`؛ انتظار خطای دقیق «cannot set a current cap on a naturally expired activation» و SQLSTATE `P0001`؛ تأیید نبود ردیف سقف پس از `ROLLBACK TO SAVEPOINT` در حالی که fixture فعال است؛ سپس rollback کل تراکنش. تنها اثر باقی‌مانده، پیشروی sequence هویت است (PostgreSQL آن را rollback نمی‌کند) و در خروجی چاپ می‌شود. هیچ DDL انجام نمی‌دهد و هرگز COMMIT نمی‌کند.
  - `tests/withdrawal_overdraft_race_reverse_test.cpp` — ترتیب معکوس مسابقه: reader ابتدا قفل حساب `FOR UPDATE` و گیت محصول `FOR SHARE OF p` را می‌گیرد، یک timestamp می‌گیرد و سیاست را می‌خواند؛ بدون activation/policy/grant و `effectiveLimit="0"`. writer در thread جدا روی `product FOR UPDATE` مسدود می‌شود؛ coordinator با polling محدودِ `pg_locks` (deadline) انتظار واقعی writer را مشاهده می‌کند، نه فقط sleep. سپس reader rollback می‌کند و writer پس از آزادسازی قفل activation+cap را commit می‌کند و coordinator آن‌ها را تأیید می‌کند. ردیف‌های activation+policy کامیت‌شده باقی می‌مانند و id آن‌ها چاپ می‌شود.
  - `docs/WITHDRAWAL_SAVEPOINT_RUNTIME_EVIDENCE.md` — راهنمای جمع‌آوری شواهد runtime برای ترتیب `ROLLBACK TO SAVEPOINT → RELEASE SAVEPOINT` پیش از `COMMIT`: گزینهٔ logging محدود به role/database روی target دورریختنیِ approved (با revert فوری)، یا فیلتر wire-protocol محلی که فقط دستورات transaction-control را ثبت می‌کند. روی دیتابیس اصلی هیچ روش approved نیست؛ بنابراین ادعای ترتیب Savepoint همچنان **UNVERIFIED** است و از source review یا وضعیت نهایی ردیف‌ها استنتاج نمی‌شود.
- **فایل اصلاح‌شده:** `tests/overdraft_policy_postgres_test.cpp` — `--host/--port/--db/--user` و fixtureها الزامی شدند و پیش‌فرض `localhost/corebanking` حذف شد. Case F (trigger/function موقت روی `public.account_overdraft_grant`) فقط با `--enable-case-f` اجرا می‌شود و اگر `--db` برابر `corebanking` باشد صریحاً رد می‌شود؛ در invocation عادی skip می‌شود.
- **تغییرنکرده‌ها:** Migration 019، کد تولیدی، `tests/withdrawal_overdraft_race_test.cpp` و `tests/withdrawal_overdraft_acceptance.sh` دست‌نخورده‌اند. هیچ database object نصب/جایگزین/حذف نشد.
- **اجرانشده‌ها:** هیچ Build، اجرای تست، اتصال به PostgreSQL، SQL، اجرای برنامه، HTTP/مالی یا Git اجرا نشد. همهٔ موارد فوق prepared-not-run هستند.

### 18.50 Closeout مستندات اضافه‌برداشت فقط‌برداشت — 2026-12-01

این بخش یک یادداشت closeout است و رکوردهای مرحله‌های قبلی را بازنویسی نمی‌کند. جمله‌های «اعمال‌نشده» یا «Build/تست اجرا نشد» در بخش‌های 18.48 و 18.49 وضعیت همان مرحله‌ها را ثبت می‌کنند؛ وضعیت نهایی در این بخش آمده است.

- **مبنا:** HEAD `3f254818709b428ee68bfd8b27975c4f3978b68c`؛ در این closeout فقط مستندات به‌روزرسانی شد و هیچ فایل کد، Migration، تست، Seed یا داده تغییر نکرد.
- **Build و تست‌های fake:** Build برنامه و هر چهار مجموعهٔ تست fake (Withdrawal/Deposit/Reversal/OverdraftPolicy) پاس شدند.
- **Migration 019:** روی دیتابیس توسعه اعمال و در برابر catalogها تأیید شد. روی هر target دیگر، Migration 019 باید پیش از استقرار کد خوانندهٔ جدول‌های `product_overdraft_activation`/`product_overdraft_policy`/`account_overdraft_grant` اعمال شود.
- **Harnessهای PostgreSQL:** هر چهار harness (`overdraft_cap_insert_guard_postgres_test`، `overdraft_policy_postgres_test`، `withdrawal_overdraft_race_test`، `withdrawal_overdraft_race_reverse_test`) کامپایل شدند ولی اجرا نشدند.
- **Seed و fixture:** `database/seeds/withdrawal_overdraft_fixtures.sql` آماده شد ولی اعمال نشد؛ هیچ حساب fixture افتتاح نشد. این seed فقط چهار محصول و چهار نگاشت محصول→سرفصل می‌سازد و حساب، مانده، Grant، Rule یا درخواست HTTP نمی‌سازد.
- **HTTP و Savepoint:** HTTP acceptance اجرا نشد. ترتیب واقعی دستورهای Savepoint (`ROLLBACK TO SAVEPOINT` سپس `RELEASE SAVEPOINT` پیش از `COMMIT`) همچنان **UNVERIFIED** است؛ assertionهای وضعیت نهایی ردیف‌ها فقط اثر را نشان می‌دهند و ترتیب دستورها را اثبات نمی‌کنند.
- **Schema snapshot:** `database/CURRENT_SCHEMA.sql` تغییر نکرده و سه جدول Migration 019 را شامل نمی‌شود.
- **مسیرهای به‌تعویق‌افتاده:** `tests/withdrawal_overdraft_race_test.cpp` به‌خاطر target پیش‌فرض نوشتنی (`localhost`/`corebanking`) و `tests/withdrawal_overdraft_acceptance.sh` به‌خاطر `BASE_URL` پیش‌فرض `http://localhost:8080` و ارسال درخواست نوشتنی بدون target صریح و opt-in، دست‌نخورده و خارج از هر دو commit باقی می‌مانند. این فایل‌ها حذف یا جابه‌جا نشدند.

### 18.51 Fee Service v1 — کارمزد ثابت و اختیاری برداشت (2026-12-01)

#### دامنه و مرز اجرا

- در مرحلهٔ پیاده‌سازی فقط ویرایش کد، تست و مستندات انجام شد؛ در آن مرحله Build، اجرای برنامه/تست، اتصال به دیتابیس (حتی read-only)، Migration/DDL، درخواست HTTP و Git write اجرا نشد. نتیجهٔ Build و اجرای تست در closeout 2026-12-02 در بخش «نتیجهٔ Build و اجرای تست» ثبت شده است.
- دامنه فقط Withdrawal است؛ Deposit، Transfer، Reversal، سیاست اضافه‌برداشت و Reconciliation تغییر نکردند.
- هیچ endpoint، فیلد API، سوئیچ محیطی، جدول تعرفه یا مسیر ادمین اضافه نشد. wiring برنامه/HTTP همچنان fee-disabled است.
- هیچ تغییر Schema لازم نیست: `transaction_fee` و `ledger_account.account_category='REVENUE'` از قبل وجود دارند. `database/CURRENT_SCHEMA.sql` در این مرحله تغییر نکرد؛ snapshot فعلی (HEAD `3424a3f`) سه جدول Migration 019 و Trigger/Constraintهای نگهبان آن‌ها را از قبل شامل می‌شود.

#### فایل‌های تغییرکرده

- `src/application/feeservice.{h,cpp}` (جدید): سیاست کارمزد ثابت opt-in با `(currencyId, fixedFeeAmount, revenueLedgerAccountCode)`، اعتبارسنجی مبلغ مثبت/حداکثر ۸ رقم اعشار و کد ۸ رقمی، و `evaluate()` با وضعیت‌های Disabled/Applicable/InvalidConfiguration/CurrencyMismatch.
- `src/application/withdrawalservice.{h,cpp}`: سازندهٔ سه‌آرگومانی با `FeeService`، سازندهٔ دوآرگومانی همچنان fee-disabled؛ ارزیابی کارمزد پس از replay و قبل از نوشتن مالی؛ شاخه‌های fee-bearing برای funds/ledger resolution/ensure/lock/capacity/source entry/fee row/journal/balance decrement/ledger deltas.
- `src/application/contracts/ibalancerepository.h`: `checkWithdrawalFundsWithFee` و `applyWithdrawalDecrementWithFee` با default fail-closed.
- `src/application/contracts/ijournalrepository.h`: `WithdrawalLedgerResolution` و متدهای `resolveWithdrawalLedgersForShare`، `ensureLedgerBalanceRowsForWithdrawal`، `lockLedgerBalanceRowsForWithdrawal`، `checkWithdrawalLedgerCapacityWithFee`، `createWithdrawalEntriesWithFee`، `applyWithdrawalLedgerDeltasWithFee` با default fail-closed.
- `src/application/contracts/itransactionrepository.h`: `appendSourceEntryWithFee` و `appendTransactionFee` با default fail-closed.
- `src/infrastructure/repository/balancerepository.{h,cpp}`: بررسی funds فقط بر پایهٔ سپرده برای اصل+کارمزد و decrement مانده با اصل+کارمزد و حفظ سهم اضافه‌برداشت در `available_balance`.
- `src/infrastructure/repository/journalrepository.{h,cpp}`: resolve و قفل سرفصل تسویه+درآمد در یک statement با `ORDER BY id FOR SHARE`، ensure/lock سه سرفصل، ظرفیت NUMERIC روی اصل+کارمزد، Journal سه‌خطی، و delta سه‌سرفصلی با `ORDER BY ledger_account_id`.
- `src/infrastructure/repository/transactionrepository.{h,cpp}`: `appendSourceEntryWithFee` (مبلغ SOURCE = اصل+کارمزد) و `appendTransactionFee` (درج `transaction_fee`).
- `CMakeLists.txt`: افزودن `feeservice.{h,cpp}` به target اصلی.
- `tests/withdrawal_orchestration_test.cpp`: fakeهای fee-bearing و در مجموع ۱۰ سناریوی fee-bearing (۷ اولیه + ۳ در بازبینی).
- `docs/PROJECT_CONTEXT.md` و همین سند.

#### رفتار مالی و ترتیب

- replay همان کلید/ fingerprint پیش از ارزیابی کارمزد resolve می‌شود؛ نتیجهٔ ذخیره‌شده بازپخش می‌شود و کارمزد دوباره محاسبه/ثبت نمی‌شود. fingerprint تغییر نکرد تا replay با کارمزد جدید دوباره قیمت‌گذاری نشود.
- پیکربندی نامعتبر `FEE_CONFIGURATION_INVALID` و ناسازگاری ارز `FEE_CURRENCY_MISMATCH` پیش از ایجاد تراکنش با rollback fail-closed می‌شوند. سرفصل درآمد نامعتبر `REVENUE_LEDGER_NOT_CONFIGURED` به‌صورت Rejected و بدون اثر مالی ثبت می‌شود.
- برداشت کارمزددار فقط با موجودی سپرده پس از Hold و حداقل مانده (اصل+کارمزد) مجاز است؛ `checkWithdrawalFundsWithFee` ظرفیت اضافه‌برداشت را نمی‌خواند. `applyWithdrawalDecrementWithFee` همان `effectiveOverdraftLimit` را در `available_balance` نگه می‌دارد.
- `transaction.amount` همان اصل است. یک `transaction_entry` از نوع SOURCE با مبلغ اصل+کارمزد، یک ردیف `transaction_fee` با `fee_type='WITHDRAWAL_FEE'`، و Journal سه‌خطی: بدهکار سپردهٔ مشتری (اصل+کارمزد)، بستانکار تسویه (اصل)، بستانکار درآمد (کارمزد). تراکنش `FEE` جدا ساخته نمی‌شود.
- ترتیب قفل/نوشتن: account → product gate → decision timestamp → account_balance → holds → snapshot → overdraft read → funds → resolve settlement+revenue (`FOR SHARE`, `ORDER BY id`) → savepoint → ensure → lock GL (`ORDER BY ledger_account_id`) → capacity (اصل+کارمزد) → release savepoint → source entry → fee row → journal draft → journal entries → balance check → balance decrement → ledger deltas → post → complete → commit.
- Savepoint موجود حفظ شد: ensure/lock/capacity سه سرفصل داخل `withdrawal_ledger_guard` است؛ رد Zero-Crossing ابتدا Savepoint را rollback می‌کند و فقط تراکنش REJECTED را commit می‌کند. هیچ ردیف GL/ژورنال/fee یتیم در مسیر رد باقی نمی‌ماند.

#### آزمون‌های افزوده‌شده

- `testFeeBearingWithdrawalPostsFeeRowAndThreeLineJournal`: ترتیب کامل، مبلغ اصل در `transaction.amount`، SOURCE=اصل+کارمزد، یک fee row، Journal سه‌خطی، ظرفیت روی اصل+کارمزد، و عدم استفاده از متدهای no-fee.
- `testFeeBearingWithdrawalRejectsInsufficientDepositFundsEvenWithOverdraft`: رد با `INSUFFICIENT_AVAILABLE_FUNDS` حتی وقتی سقف اضافه‌برداشت موجود است؛ عدم مشورت با `checkWithdrawalFunds`.
- `testFeeCurrencyMismatchFailsClosedBeforeTransaction` و `testInvalidFeeConfigurationFailsClosedBeforeTransaction`: fail-closed پیش از ایجاد تراکنش.
- `testMissingRevenueLedgerRejectsWithoutFinancialEffect`: `REVENUE_LEDGER_NOT_CONFIGURED` بدون source entry/fee row/journal/balance.
- `testFeeReplayDoesNotRepriceOrCreateAnotherFee`: replay پیش از ارزیابی کارمزد و بدون fee دوم.
- `testFeeBearingZeroCrossingRejectsAndRollsBackSavepoint`: رد Zero-Crossing با rollback Savepoint و بدون نوشتن مالی.
- `testFeePostingFailureRollsBackAfterFinancialWrites`: تزریق شکست در `postIfBalanced` پس از SOURCE entry/fee row/کاهش مانده/GL deltas؛ اثبات ترتیب، rollback کامل UoW، نبود `COMPLETED` و نبود commit.
- `testFeeFundsCheckReceivesLockedSnapshotAndOverdraftStaysCached`: اثبات اینکه بررسی funds کارمزد همان `ledger_balance`/`activeHolds`/`minimumBalance` قفل‌شده را می‌گیرد و سقف مؤثر غیرصفر فقط به به‌روزرسانی ماندهٔ کش‌شده می‌رود، نه به واجدشرایط‌بودن کارمزد.
- `testFeeReplayWithInvalidConfigurationUsesStoredResult`: replay با پیکربندی جاری نامعتبر، نتیجهٔ ذخیره‌شده را برمی‌گرداند و هیچ fee/posting جدیدی تلاش نمی‌شود.
- گارد `TRANSACTION_HAS_FEES` در `tests/reversal_withdrawal_orchestration_test.cpp` (`testWithdrawalWithFeesRejected`) دست‌نخورده باقی ماند و همان fake-based regression موجود است؛ در closeout 2026-12-02 اجرا و پاس شد.
- **placeholderهای SQL:** در چهار متد جدید `BalanceRepository::applyWithdrawalDecrementWithFee` و `JournalRepository::resolveWithdrawalLedgersForShare`/`createWithdrawalEntriesWithFee`/`applyWithdrawalLedgerDeltasWithFee` هر تکرار placeholder یک نام و یک bind مستقل دارد؛ کوئری‌های موجود بازنویسی نشدند.
- **موارد تأیید PostgreSQL در آینده (اثبات‌نشده با fake؛ fakeها محاسبات SQL یا ردیف‌های ذخیره‌شده را نمی‌آزمایند):** برابری دقیق `ledger_balance - holds - minimum == principal + fee` باید واجد شرایط باشد؛ یک واحد کوچک‌ترین (`... == principal + fee - 0.00000001`) باید با `INSUFFICIENT_AVAILABLE_FUNDS` رد شود.

#### نتیجهٔ Build و اجرای تست (closeout 2026-12-02)

- Build برنامه با `cmake --build /home/it4850/Projects/build-CoreBanking-Desktop-Debug -j2` موفق شد (target `CoreBanking`، exit 0). checkout و build directory تأیید شدند: `CMAKE_HOME_DIRECTORY` = `/home/it4850/Projects/CoreBanking`؛ کامپایلر `/usr/bin/g++` GNU 12.2.0 و Qt5Core 5.15.8 با `pkg-config` هم‌خوان بودند.
- سه مجموعهٔ تست fake کامپایل و اجرا شدند و پاس شدند: Withdrawal (`All withdrawal orchestration tests passed`؛ ۲۵ سناریو، شامل ۱۰ سناریوی fee-bearing = ۷ اصلی + ۳ جدید)، Deposit (`All deposit orchestration tests passed`؛ ۹ سناریو)، Reversal (`All reversal withdrawal orchestration tests passed`؛ ۱۵ سناریو).
- سه سناریوی جدید fee (`testFeePostingFailureRollsBackAfterFinancialWrites`، `testFeeFundsCheckReceivesLockedSnapshotAndOverdraftStaysCached`، `testFeeReplayWithInvalidConfigurationUsesStoredResult`) اجرا و پاس شدند.
- رگرسیون گارد `TRANSACTION_HAS_FEES` (`testWithdrawalWithFeesRejected` در مجموعهٔ Reversal) اجرا و پاس شد.
- **تطبیق شمارش سناریو:** گزارش قبلی «۸ سناریوی fee» را ذکر کرده بود، اما شمارش read-only فراخوانی‌های `main()` در `tests/withdrawal_orchestration_test.cpp` ۱۰ سناریوی fee-bearing نشان می‌دهد (۷ اصلی + ۳ جدید). این عدد از فایل‌ها تأیید و مبنا قرار گرفت؛ عدد «۸» گزارش قبلی نادرست بود. هیچ تستی برای شمارش دوباره اجرا نشد.

#### اجرانشده‌ها / گام بعد

- هیچ اتصال DB، Migration، SQL، HTTP یا آزمون واقعی انجام نشد. مسیر fee-bearing در wiring عادی برنامه/HTTP فعال نیست و هیچ fixture/حساب/کارمزدی در دیتابیس ایجاد نشد؛ رفتار PostgreSQL و HTTP همچنان تأییدنشده است. fakeها محاسبات SQL یا ردیف‌های ذخیره‌شده را نمی‌آزمایند.
- موارد تأیید PostgreSQL در آینده (pending؛ مطابق بند «موارد تأیید PostgreSQL» در بخش آزمون‌ها): برابری دقیق `ledger_balance - holds - minimum == principal + fee` باید واجد شرایط باشد؛ یک واحد کوچک‌ترین زیر آستانه (`... == principal + fee - 0.00000001`) باید با `INSUFFICIENT_AVAILABLE_FUNDS` رد شود.
- تصمیم‌های باز پیش از فعال‌سازی: انتخاب ارز/مبلغ ثابت/کد سرفصل درآمد، افشای کارمزد به مشتری، و رفتار برگشت برداشت کارمزددار (در حال حاضر Reversal با `TRANSACTION_HAS_FEES` رد می‌کند).

### 18.52 Internal Reconciliation v1 — گزارش داخلی فقط‌خواندنی یک تراکنش (2026-12-02)

#### دامنه و مرز اجرا

- این مرحله یک گزارش داخلی و فقط‌خواندنی برای یک `transaction_id` مثبت است؛ نه ترمیم داده، نه بررسی مانده‌های projected/balance، نه Job پایان روز یا بستن دوره، و نه endpoint HTTP.
- دامنهٔ بررسی: ورودی‌های تراکنش، Journalها، کارمزد اختیاری برداشت، و برگشت‌های پشتیبانی‌شدهٔ واریز/برداشت. انواع/وضعیت‌های خارج از دامنه (PAYMENT/FEE، TRANSFER+REVERSED، REVERSAL+REVERSED و اصل برگشت غیرواریز/برداشت) به‌صورت Unsupported گزارش می‌شوند، نه Clean.
- تغییرات این مرحله در working tree و commit‌نشده‌اند؛ هیچ commit، push یا deploy انجام نشد. فایل تست `tests/reconciliation_service_test.cpp` توسط `.gitignore` (خط `tests/`) نادیده گرفته می‌شود و stage نشد.

#### فایل‌های تغییرکرده

- `src/application/contracts/ireconciliationrepository.h` (جدید)
- `src/application/reconciliationservice.{h,cpp}` (جدید)
- `src/infrastructure/repository/reconciliationjsonparser.h` (جدید)
- `src/infrastructure/repository/reconciliationrepository.{h,cpp}` (جدید)
- `CMakeLists.txt` (ثبت فایل‌های جدید در target اصلی)
- `tests/reconciliation_service_test.cpp` (جدید ولی ignored؛ خارج از target برنامه)
- `docs/PROJECT_CONTEXT.md` و همین سند

#### رفتار و قواعد

- خواندن snapshot با یک statement پارامتری واحد و aggregateهای مستقل JSON برای هر مجموعه؛ شناسه‌های BIGINT به‌صورت text و با `toLongLong` checked پارس می‌شوند و مبالغ NUMERIC با متن اعشاری دقیق مقایسه/جمع می‌شوند (بدون float).
- خروجی‌ها: InvalidInput، NotFound، Unsupported، ReadFailed، Clean، DiscrepanciesFound. خطای خواندن هرگز به Clean تبدیل نمی‌شود.
- Journal متوازن با مبالغ خط اشتباه همچنان discrepancy می‌دهد؛ تطبیق کارمزد برداشت و تطبیق multiset خطوط برگشت (با حفظ ledger/account/currency و جابه‌جایی debit/credit) پوشش داده شده است.
- برای برگشت COMPLETED، نبود entry اصل مورد انتظار به‌صورت `REVERSAL_ORIGINAL_ENTRY_MISSING` گزارش می‌شود.

#### آزمون‌های افزوده‌شده

- مجموعهٔ fake/parser آفلاین شامل سناریوهای شکل معتبر، مبالغ متوازن اما اشتباه، عدم تطابق/تکرار کارمزد، Journal گمشده/تکراری، هر دو جهت برگشت، اصل خارج از شناسهٔ انتخابی، برگشت linked گمشده/تکراری، اصل کارمزددار، ردیف non-effective با/بدون Journal POSTED، ورودی‌های unsupported، read failure، و اختلاف کوچک‌ترین واحد اعشار.
- تست‌های parser: شناسه‌های `2^53` و `2^53+1` دقیق و متمایز، null صریح برای شناسهٔ nullable، کلید گمشده، نوع اشتباه، شناسهٔ خارج از بازه، متن پولی نامعتبر، ارقام غیرASCII و `1.`.

#### نتیجهٔ Build و اجرای تست (closeout 2026-12-02)

- Build برنامه با `cmake --build /home/it4850/Projects/build-CoreBanking-Desktop-Debug -j2` موفق شد (exit 0).
- مجموعهٔ fake/parser با `g++ -std=c++17 -fPIC tests/reconciliation_service_test.cpp src/application/reconciliationservice.cpp $(pkg-config --cflags --libs Qt5Core) -o /tmp/opencode/reconciliation_service_test` کامپایل شد (exit 0) و اجرا شد (exit 0)؛ خروجی: `All reconciliation service tests passed`.
- این نتیجه اجرای واقعی snapshot SQL یا رفتار PostgreSQL/QPSQL را تأیید نمی‌کند؛ آن بررسی **pending** است.

#### اجرانشده‌ها / گام بعد

- هیچ اتصال DB، Migration، SQL واقعی، HTTP یا اجرای برنامه انجام نشد؛ رفتار QPSQL و صحت SQL snapshot تأییدنشده است.
- Internal Reconciliation v1 آیتم گستردهٔ roadmap برای پایان روز/بستن دوره را کامل نمی‌کند. پذیرش رفتاری اضافه‌برداشت جدا و ناتمام است.
- گام بعد: طراحی/تأیید مستقل برای ادامهٔ دامنه (EOD/بستن دوره و تطبیق گسترده) و اجرای مجاز بررسی SQL/PostgreSQL.

### 18.53 اصلاح خطای خواندن Country در Repository — 2026-12-02

#### دامنه و مبنا

- HEAD در شروع: `98bff1fdab6d7f6905dff20039ebf063134f7565`؛ working tree بدون تغییر.
- دامنه فقط اصلاح مدیریت خطای خواندن Country و مستندسازی بود. `save()`، SQL، ترتیب، Service، Controller، Router، Schema/Migration و سایر سرویس‌ها تغییر نکردند.
- در مرحلهٔ پیاده‌سازی Build، اجرای برنامه/تست، HTTP، اتصال DB، Query، Migration/DDL و Git write اجرا نشد.

#### فایل‌های تغییرکرده

- `src/infrastructure/repository/countryrepository.cpp`
- `docs/PROJECT_CONTEXT.md`
- `docs/PROJECT_HISTORY.md`

#### تغییر رفتار

- `CountryRepository::findById`: اگر `query.next()` ردیفی برنگرداند، `query.lastError()` بررسی می‌شود؛ خطای معتبر (`isValid()`) با `qDebug` مطابق الگوی موجود ثبت و `FindResult::DatabaseError` برگردانده می‌شود، در غیر این صورت `FindResult::NotFound` حفظ می‌شود.
- `CountryRepository::findAll`: پس از پایان پیمایش، `query.lastError()` بررسی می‌شود؛ در صورت خطای معتبر، ردیف‌های نیمه‌جمع‌آوری‌شده پاک و `ListResult::DatabaseError` برگردانده می‌شود. فهرست واقعاً خالی همچنان `ListResult::Success` است.
- بازبینی منبع تأیید کرد `CountryController::getCountryById` برای `CountryService::FindResult::InternalError` و `getAllCountries` برای `CountryService::ListResult::InternalError` پاسخ `500 Internal Server Error` می‌دهند.

#### وضعیت تأیید

- در مرحلهٔ تأیید جداگانه، Build در مسیر موجود موفق بود؛ `countryrepository.cpp` کامپایل شد و `CoreBanking` لینک شد.
- باینری تازه‌ساخته‌شده به تنها درخواست `GET http://localhost:8080/api/v1/countries/999999999` با HTTP `404` و کد `COUNTRY_NOT_FOUND` پاسخ داد. این آزمون فقط مسیر شناسهٔ ناموجود را تأیید می‌کند.
- پاسخ فهرست خالی (`200` با `count=0` و `items=[]`) و رفتار خطای حین خواندن در QPSQL (`500 INTERNAL_SERVER_ERROR` بدون فهرست جزئی) هنوز آزموده نشده‌اند.
- در مرحلهٔ تأیید هیچ SQL مستقیمی اجرا نشد، هیچ Migration اعمال نشد و هیچ دادهٔ کسب‌وکاری تغییر نکرد.

### 18.54 Province — تفکیک خطای پیمایش و ویرایش جزئی بدون اتصال HTTP — 2026-12-05

#### دامنه و مبنا

- HEAD در شروع: `f7e65a2ce190077e58660187662b8b05212ec8f3` (همان مبنای اعلام‌شده)؛ working tree بدون تغییر و بدون فایل untracked.
- دامنه: اصلاح مدیریت خطای خواندن Province در Repository، افزودن ویرایش جزئی در Repository/Service/handler کنترلر، به‌روزرسانی fake تست، و مستندسازی.
- خارج از دامنهٔ تغییر کد اصلی: تغییر Router/لایهٔ HTTP عمومی، تغییر Schema/Migration، ستون کاربر، حسابرسی، Keycloak/APISIX. در checkout اصلی مسیر `PATCH` فعال نشد. آزمون یکپارچه در یک کپی موقت بیرون از مخزن و روی دیتابیس توسعه انجام شد (جزئیات در «وضعیت تأیید»).

#### فایل‌های تغییرکرده

- `src/infrastructure/repository/iprovincerepository.h`
- `src/infrastructure/repository/provincerepository.h`
- `src/infrastructure/repository/provincerepository.cpp`
- `src/application/provinceservice.h`
- `src/application/provinceservice.cpp`
- `src/web/provincecontroller.h`
- `src/web/provincecontroller.cpp`
- `tests/statement_http_500_test.cpp` (به‌روزرسانی fake برای قرارداد جدید Repository)
- `docs/PROJECT_CONTEXT.md`
- `docs/PROJECT_HISTORY.md`

#### تغییر رفتار

- `ProvinceRepository::findById`: اگر `query.next()` ردیفی برنگرداند، `query.lastError()` بررسی می‌شود؛ خطای معتبر با `qDebug` ثبت و `FindResult::DatabaseError` برگردانده می‌شود، در غیر این صورت `FindResult::NotFound` حفظ می‌شود.
- `ProvinceRepository::findAll`: پس از پایان پیمایش، `query.lastError()` بررسی می‌شود؛ در صورت خطای معتبر، ردیف‌های نیمه‌جمع‌آوری‌شده پاک و `ListResult::DatabaseError` برگردانده می‌شود. فهرست واقعاً خالی همچنان `ListResult::Success` است.
- قرارداد جدید `IProvinceRepository::update(id, optional code, optional name, Province&)` با `UpdateResult { Success, NotFound, Conflict, DatabaseError }`: فقط ستون‌های ارسال‌شده در یک `UPDATE province SET ... WHERE id = :id RETURNING ...` پارامتری تغییر می‌کنند؛ هیچ خواندن پیش از نوشتن یا بازنویسی هر دو ستون انجام نمی‌شود. نبود ردیف از نبود ردیفِ `RETURNING` (بدون خطا) `NotFound`، خطای `23505` روی `uq_province_country_code` `Conflict` و سایر خطاها `DatabaseError` است.
- **نکتهٔ شناخته‌شدهٔ نگاشت خطا (بدون تغییر منطق):** کد فعلی `ProvinceRepository::update` هر خطای با SQLSTATE `23505` را به `UpdateResult::Conflict` نگاشت می‌کند و **نام constraint را بررسی نمی‌کند**. یعنی در صورت افزودن هر قید یکتای دیگر روی جدول `province` در آینده، نقض آن هم به‌اشتباه `Conflict` (و در HTTP به `409 PROVINCE_DUPLICATE`) نگاشت می‌شود. این رفتار در این مرحله عمداً اصلاح نشد و منطق Repository تغییر نکرد.
- `ProvinceService::updateProvince`: `id <= 0` → `NotFound`؛ حداقل یکی از `code`/`name` الزامی؛ `trim`، غیرخالی و سقف طول (code ≤ 20، name ≤ 100) مطابق ایجاد؛ نگاشت `NotFound`/`Conflict`/`DatabaseError`.
- `ProvinceController::updateProvince`: بدنهٔ نامعتبر `400 INVALID_JSON`/`INVALID_JSON_OBJECT`؛ بدنهٔ خالی `400 PROVINCE_REQUIRED_FIELDS`؛ فیلد ناشناخته (شامل `countryId` و `userId`) `400 PROVINCE_UNKNOWN_FIELD`؛ `null`/غیررشته‌ای/خالی/بیش‌ازحد `400 PROVINCE_INVALID_DATA`؛ موفق `200` با اطلاعات به‌روز؛ `404 PROVINCE_NOT_FOUND`؛ `409 PROVINCE_DUPLICATE`؛ `500 INTERNAL_SERVER_ERROR`.
- `FakeProvinceRepository` در `tests/statement_http_500_test.cpp` فقط برای ارضای قرارداد جدید متد `update` را با `UpdateResult::NotFound` اضافه کرد.

#### عدم اتصال مسیر PATCH

- `src/web/httprouter.cpp` و `src/web/httprouter.h` و `src/main.cpp` تغییر نکردند. جست‌وجوی ایستا برای `updateProvince`/`PATCH` مرتبط با province در Router هیچ نتیجه‌ای نداد؛ بنابراین هیچ مسیر HTTP جدیدی ثبت نشده و قرارداد مسیرهای موجود (ایجاد/فهرست/خواندن با شناسه) دست‌نخورده است. `ProvinceController` در `main.cpp` همچنان فقط برای همان سه عملیات ساخته می‌شود.
- در آزمون یکپارچه، `PATCH /api/v1/provinces/{id}` **فقط در کپی موقت** به handler موجود وصل شد و سرور موقت روی loopback اجرا شد؛ checkout اصلی بدون تغییر و PATCH در آن غیرفعال ماند.

#### وضعیت تأیید

- **بازبینی ایستا و Build:** `git diff --check` بدون خطا. `src/web/httprouter.cpp`، `src/web/httprouter.h`، `src/main.cpp`، `CMakeLists.txt` و `database/` نسبت به `f7e65a2` بدون تغییر؛ جست‌وجوی ایستا هیچ ثبت مسیر `PATCH`/`updateProvince` در Router اصلی نشان نداد. Build برنامه در مسیر موجود `/home/it4850/Projects/build-CoreBanking-Desktop-Debug` با `cmake --build ... -j2` موفق بود (`[100%] Built target CoreBanking`). هدف تستی حاوی `FakeProvinceRepository` (`tests/statement_http_500_test.cpp`) نیز آفلاین با `g++ -std=c++17 -fPIC` و Qt5Core/Qt5Sql/Qt5Network کامپایل و لینک شد (exit 0)؛ این کامپایل فقط سازگاری قرارداد جدید Repository را بررسی می‌کند.
- **آزمون یکپارچهٔ PATCH — 2026-12-05 (موفق):** از checkout یک کپی موقت بیرون از مخزن ساخته شد و فقط در آن کپی مسیر `PATCH /api/v1/provinces/{id}` به handler موجود وصل شد. سرور فقط روی loopback و پورت جدا (`127.0.0.1:18081`) اجرا شد و به PostgreSQL/QPSQL محلی دیتابیس توسعهٔ `corebanking` متصل بود. پیش از اولین درخواست نوشتنی، مقصد اتصال تأیید شد؛ رمز اتصال ثبت یا افشا نشد.
- **سناریوهای پوشش‌داده‌شده:** ویرایش فقط `name`، فقط `code` و هر دو → `200` با مقادیر درست در پاسخ؛ GET ماندگاری تغییر و حفظ فیلد ارسال‌نشده و ثابت‌ماندن `countryId` را تأیید کرد. ورودی نامعتبر (بدنهٔ خالی، `countryId`/`userId`، `null`/غیررشته‌ای، خالی/بیش‌ازحد) → `400`؛ شناسهٔ ناموجود (که GET نبودنش را تأیید کرده بود) → `404 PROVINCE_NOT_FOUND`؛ کد تکراری در همان کشور → `409 PROVINCE_DUPLICATE`. پس از درخواست‌های ردشده، GET عدم تغییر رکورد هدف را تأیید کرد.
- **داده‌های ساختگی (حذف نشدند):** کشور `id=2` با کد `997`؛ استان `id=2` با کد `PATCH-A-1205-FINAL`؛ استان `id=3` با کد `PATCH-B-1205`. سرور موقت در پایان متوقف شد.
- **آزموده‌نشده:** خطای واقعی `500`، خطای پیمایش QPSQL در `findById`/`findAll` (دیتابیس عمداً مختل نشد) و هم‌زمانی/رقابت PATCH. نگاشت `23505` به constraint غیر از `uq_province_country_code` نیز آزموده نشد.
- هیچ Migration/تغییر Schema، درخواست مالی، حذف دادهٔ تستی یا نوشتن Git انجام نشد.

### 18.55 هویت، مجوز و حسابرسی — قراردادها بدون اتصال تولید

- مبنا: `951078b0c88aad55b52d6efd5ed29c0622505962`. فایل‌ها: `actorcontext.h`، `iauthorizationdecider.h`، `auditevent.h` و `iauditeventrepository.h` در `src/application/contracts/`؛ تست مستقل `tests/authorization_audit_contracts_test.cpp` و دو سند پروژه.
- تست Fake، عبور هویت و محدودهٔ انتقال، تفکیک رد از عدم دسترسی، و انتقال نتیجهٔ درج حسابرسی را بررسی می‌کند. آزمون تراکنش واقعی، احراز هویت، rollback یا enforcement روی مسیرهای فعال نیست.
- پچ روی snapshot مبنا از نظر قابلیت اعمال بررسی شد (`git apply --check --whitespace=error-all` موفق) و فقط در یک کپی موقت از `951078b` اعمال شد؛ checkout کاری تغییر نکرد. در آن کپی موقت، Configure و Build پروژه با CMake/Unix Makefiles/Debug و Qt 5.15.8 و g++ 12.2.0 موفق بود، تست `tests/authorization_audit_contracts_test.cpp` جداگانه با C++17 و Qt5Core کامپایل شد و باینری آن اجرا شد؛ هر ۸ بررسی پاس شد. این نتیجه فقط قراردادهای Fake را تأیید می‌کند و احراز هویت واقعی، اعمال مجوز روی API یا rollback تراکنشی را تأیید نمی‌کند و به checkout کاری نسبت داده نمی‌شود. هیچ API یا دیتابیس فراخوانی نشد، شناسهٔ کسب‌وکاری تولید نشد و Schema، Router و عملیات مالی تغییری نکردند. `PATCH Province` همچنان غیرفعال است.

### 18.56 Migrationهای 020 و 021 — عامل تراکنش و رویداد حسابرسی — 2026-12-06

#### دامنه و مبنا

- دو فایل Migration از پیش‌نویس‌های تأییدشده ساخته و سپس توسط کاربر روی دیتابیس توسعهٔ محلی `corebanking` اعمال شدند. این بخش فقط ثبت نتیجه و به‌روزرسانی مستندات است؛ در این مرحله هیچ SQL یا Migration اجرا نشد و هیچ اتصال دیتابیسی برقرار نشد.
- فایل‌های Migration: `database/schema/020_transaction_actor.sql` و `database/schema/021_audit_event.sql`.
- تغییر کاربر (پیش از ویرایش مستندات): `database/CURRENT_SCHEMA.sql` پس از اجرای Migrationها از دیتابیس واقعی دوباره دامپ شده بود. این تغییر حفظ شد و در این مرحله بازنویسی نشد.

#### تغییر Schema

- Migration 020: افزودن سه ستون `actor_identity_namespace`، `actor_kind` و `actor_id` (هر سه `text` و nullable) به `public."transaction"` بدون backfill. دو قید: `transaction_actor_all_or_none_chk` (یا هر سه NULL یا هر سه غیرNULL) و `transaction_actor_values_chk` (مقدار غیرفضای‌سفید و `actor_kind IN ('PERSON','SERVICE')`).
- Migration 021: ساخت جدول `public.audit_event` با ستون‌های هویت عامل، سرویس فراخوان، action/resource/outcome، `correlation_id` و `changes jsonb`؛ Sequence هویت `audit_event_id_seq` (`GENERATED ALWAYS AS IDENTITY`)، کلید اصلی `audit_event_pkey` و ایندکس `audit_event_resource_history_idx` روی `(resource_type, resource_id, occurred_at, id)`. تعریف Migration همهٔ قیدهای CHECK مربوط را مشخص می‌کند.

#### تطبیق snapshot با تعریف Migrationها (جدا از تأیید وضعیت دیتابیس)

- این تطبیق جدا از تأیید وضعیت دیتابیس است و فقط هم‌خوانی متن `database/CURRENT_SCHEMA.sql` با تعریف هر دو Migration را نشان می‌دهد؛ نه تأیید مالکیت و نه تأیید مجوزها.
- `database/CURRENT_SCHEMA.sql` با محتوای هر دو Migration تطبیق داده شد: ستون‌های عامل تراکنش (بدون NOT NULL)، دو قید عامل، جدول `audit_event`، Sequence هویت، کلید اصلی و ایندکس همه حاضرند.
- تفاوت‌های دیگر snapshot فقط توکن‌های `\restrict`/`\unrestrict` دامپ و یک ویرگول انتهایی در فهرست قیدهای `transaction` بودند که پیامد طبیعی دامپ مجدد است؛ هیچ تغییر نامرتبط یا شیء خارج از دامنهٔ 020/021 دیده نشد.
- snapshot مالک و ACL را ثبت نمی‌کند (دامپ با `Owner: -` و بدون بخش GRANT/REVOKE)؛ بنابراین مالکیت و مجوزها از بررسی فقط‌خواندنی پس از اجرا می‌آید، نه از این تطبیق.

#### وضعیت تأیید

- اجرای هر دو Migration روی `corebanking` با `COMMIT` موفق، طبق تأیید کاربر.
- بررسی پس از اجرا با پرس‌وجوهای فقط‌خواندنی: ستون‌های `actor_identity_namespace`/`actor_kind`/`actor_id` در `public."transaction"` موجود و هر سه nullable‌اند؛ داده‌های تاریخی backfill نشده‌اند. جدول `public.audit_event` و ایندکس `audit_event_resource_history_idx` موجودند.
- مالک `audit_event` نقش `corebanking` است و در مجوزهای مستقیم جدول، `corebanking_reader` فقط `SELECT` دارد.
- **مورد باز:** `REVOKE` دسترسی از `PUBLIC` دسترسی نقش مالک `corebanking` را به `INSERT` محدود نمی‌کند. پیش از فعال‌سازی نوشتن حسابرسی از برنامه، نقش اجرایی نویسنده باید غیرمالک باشد و روی `audit_event` فقط مجوز مؤثر `INSERT` داشته باشد؛ این شرط هنوز برآورده نشده است.
- عامل `test` هنوز پیاده‌سازی نشده و `PATCH Province` تا تکمیل احراز هویت، مجوز، ثبت اتمیک تغییر و رویداد حسابرسی، و آزمون rollback غیرفعال می‌ماند. آزمون‌های درج عامل، replay و rollback هنوز انجام نشده‌اند.

#### فایل‌های مستندات تغییرکرده

- `docs/PROJECT_CONTEXT.md`
- `docs/PROJECT_HISTORY.md`

هیچ فایل Migration، snapshot یا کد در این مرحله ویرایش نشد و هیچ staging/commit/push انجام نشد.

### 18.57 آداپتور هویت آزمایشی `test` — مرحلهٔ اول، غیرفعال و متصل‌نشده — 2026-12-07

#### دامنه و مبنا

- مبنای کار `ceb0df3` بود؛ `git status --short` پیش از شروع خالی و `HEAD` برابر همان Commit بود.
- هدف: ساخت آداپتور `test` در کد، طوری که بعداً با آداپتور احراز هویت واقعی جایگزین شود؛ بدون اتصال به API یا عملیات مالی.
- خارج از دامنه و انجام‌نشده: تغییر `main`/Router برای فعال‌سازی، تغییر رفتار عملیات مالی، فعال‌کردن `PATCH Province`، تغییر نقش/مجوز PostgreSQL، اتصال به دیتابیس، تغییر Schema، اجرای دوبارهٔ Migrationهای 020/021، و هر `git add`/commit/push.

#### فایل‌های تغییرکرده

- فایل جدید `src/web/actorcontextresolver.h` — قرارداد مرز HTTP.
- فایل جدید `src/web/testactorcontextresolver.h` و `src/web/testactorcontextresolver.cpp` — آداپتور آزمایشی.
- `CMakeLists.txt` — فقط ثبت سه فایل بالا در target موجود؛ بدون wiring.
- فایل تست جدید `tests/test_actor_context_resolver_test.cpp` (پوشهٔ `tests/` در `.gitignore` است و در `git status` عادی دیده نمی‌شود).
- `docs/PROJECT_CONTEXT.md` و `docs/PROJECT_HISTORY.md`.

#### رفتار قرارداد و آداپتور

- قرارداد `HttpBoundary::IActorContextResolver` ورودی `RequestIdentityFacts` را می‌گیرد: آدرس peer (که باید از سوکت پذیرفته‌شده بیاید، نه `X-Forwarded-For`) و `std::optional<QByteArray>` برای هدر `Authorization` که حضور را صریح مدل می‌کند (`nullopt` = غایب، `QByteArray()` = حاضر ولی خالی).
- نتیجهٔ resolve صریح است: `ActorResolutionStatus::Resolved` همراه `ActorContext`، یا `ActorResolutionStatus::NoIdentity` بدون عامل. resolve کردن هویت مجوز اجرا نیست و به `IAuthorizationDecider` جدا نیاز دارد.
- `TestActorContextResolver(bool enabled)` فقط با فعال‌سازی صریح کار می‌کند. در حالت فعال، تنها برای peer واقعی loopback (IPv4، IPv6 و IPv4-mapped) و در نبود کامل هدر `Authorization`، عامل ثابت `corebanking-development / PERSON / test` را بدون سرویس واسطه برمی‌گرداند.
- شناسهٔ هم‌بستگی سمت سرور با `QUuid::createUuid()` ساخته می‌شود؛ شناسهٔ عامل از بدنه یا هدر دلخواه درخواست خوانده نمی‌شود.
- هدر `Authorization` حاضر (حتی خالی یا با مقدار جعلی) یا peer غیرمحلی/ناشناخته → `NoIdentity`. بنابراین آداپتور fallback احراز هویت ناموفق نیست.
- آداپتور به `main`، Router یا هیچ عملیات مالی متصل نشده و در wiring برنامه غیرفعال است.

#### آزمون مستقل

- فایل `tests/test_actor_context_resolver_test.cpp` با g++ و Qt5Core/Qt5Network جداگانه کامپایل و اجرا شد (خارج از CMake و بدون افزودن به `main`).
- دستور: `g++ -std=c++17 -fPIC tests/test_actor_context_resolver_test.cpp src/web/testactorcontextresolver.cpp -o /tmp/opencode/test_actor_context_resolver $(pkg-config --cflags --libs Qt5Core Qt5Network)`
- نتیجهٔ واقعی: هر ۱۵ بررسی پاس شد و خروجی `ALL CHECKS PASSED` با کد خروج `0` بود. پوشش: حالت غیرفعال؛ loopback IPv4 `127.0.0.1`، محدودهٔ `127.5.6.7`، IPv6 `::1` و mapped `::ffff:127.0.0.1`؛ peer غیرمحلی IPv4/IPv6 و آدرس null؛ هدر `Authorization` حاضر با مقدار، حاضر ولی خالی، و مقدار جعلی؛ هویت ثابت `corebanking-development/PERSON/test` بدون سرویس واسطه؛ و تولید مستقل شناسهٔ هم‌بستگی در دو resolve.
- این آزمون فقط رفتار آداپتور را تأیید می‌کند؛ احراز هویت واقعی، اتصال HTTP، اعمال مجوز یا ثبت حسابرسی را تأیید نمی‌کند.

#### Build

- دستور مجاز: `cmake --build /home/it4850/Projects/build-CoreBanking-Desktop-Debug -j2`
- چون `CMakeLists.txt` تغییر کرده بود، CMake به‌صورت خودکار Configure/Generate را دوباره اجرا کرد و سپس `src/web/testactorcontextresolver.cpp.o` کامپایل و `CoreBanking` لینک شد؛ خروجی نهایی `[100%] Built target CoreBanking` با کد خروج `0`. هیچ build directory جدیدی ساخته نشد.

#### وضعیت تأیید و محدودیت‌ها

- آداپتور پیاده‌سازی، کامپایل و با تست مستقل اجرا شد؛ اما غیرفعال و متصل‌نشده است.
- احراز هویت واقعی، ثبت عامل در مسیر واریز، ثبت اتمیک رویداد حسابرسی و آزمون replay/rollback کار مرحلهٔ بعد هستند.
- `PATCH Province` همچنان غیرفعال است.
- هیچ API یا دیتابیس فراخوانی نشد، شناسهٔ کسب‌وکاری تولید نشد و Schema/نقش/مجوز تغییر نکرد.
- فایل تست در `tests/` قرار دارد که در `.gitignore` است؛ در `git status --short` عادی دیده نمی‌شود و staging نشد.

### 18.58 حذف لاگ دادهٔ خام HTTP در مرز سرور — 2026-12-08 (آزمون اجرا نشده)

#### دامنه و مبنا

- مبنای کار `ca0e54a` بود؛ `git status --short` پیش از شروع خالی و `HEAD` برابر همان Commit بود.
- هدف: جلوگیری از ثبت دادهٔ خام HTTP (هدر کامل، request line، target/path/query و بدنهٔ درخواست/پاسخ) در لاگ، بدون تغییر رفتار API.
- خارج از دامنه و انجام‌نشده: تغییر parser، ساخت پاسخ HTTP، مسیرها یا wiring؛ parse کردن `Authorization`؛ اتصال اعتبارسنج یا آداپتور `test`؛ فعال‌سازی `PATCH Province`؛ تغییر Schema، نقش/مجوز، حسابرسی یا عملیات مالی؛ هر SQL، migration، اتصال DB، درخواست API، build، اجرای آزمون، `git add`/commit/push.

#### فایل‌های تغییرکرده

- `src/web/httpserver.cpp` — حذف لاگ هدر کامل، request line، `target`، `path`، `query`، بدنهٔ درخواست، بدنهٔ پاسخ، و همچنین `method` و `httpVersion` استخراج‌شده از request line؛ متغیر بی‌استفادهٔ `httpVersion` حذف شد و `method` فقط برای routing استخراج می‌شود.
- `src/web/httprouter.cpp` — حذف بلوک لاگ `method/path/query` و include بی‌استفادهٔ `<QDebug>`.
- فایل جدید `tools/http_log_regression_test.sh` — آزمون رگرسیون ایزوله (اجرا نشده).
- `docs/PROJECT_CONTEXT.md` و `docs/PROJECT_HISTORY.md`.

#### رفتار جدید لاگ

- در `httpserver.cpp` فقط فرادادهٔ غیرحساس باقی مانده است: وضعیت پاسخ، تعداد بایت پاسخ نوشته‌شده، تعداد بایت دریافتی، اندازهٔ بدنهٔ انتظاری/دریافتی، خطای socket descriptor و اتصال peer.
- `method` و `httpVersion` که مستقیماً از request line کلاینت می‌آمدند دیگر لاگ نمی‌شوند؛ `httpVersion` اصلاً استخراج نمی‌شود و `method` صرفاً برای routing باقی مانده است.
- در `httprouter.cpp` هیچ لاگی از method/path/query باقی نمانده است.
- پالایش موردی هدر `Authorization` انجام نشد؛ کل دادهٔ خام در این دو مرز حذف شد تا دادهٔ حساس در مسیر، query یا بدنه هم پوشش داده شود.
- این مرحله «پاک‌سازی همهٔ لاگ‌های پروژه» نیست؛ لاگ‌های Controllerها (مثلاً `customercontroller.cpp`) خارج از دامنه‌اند.
- parser، ساخت پاسخ، مسیرها، wiring، `main.cpp` و `CMakeLists.txt` تغییر نکردند؛ رفتار API از نظر ورودی/خروجی ثابت است.

#### طرح آزمون رگرسیون ایزوله (اجرا نشده)

- `.gitignore` بررسی شد: `tests/` ignored است و فایل جدید آن در clone بعدی گم می‌شود؛ بنابراین اسکریپت در `tools/` قرار گرفت که ignored نیست.
- اسکریپت `tools/http_log_regression_test.sh` سرور یا دیتابیس را شروع نمی‌کند و فقط `--base-url` و `--log-file` موجود را می‌گیرد. دایرکتوری موقت را زیر `${TMPDIR:-/tmp}` می‌سازد (بدون اتکا به `/tmp/opencode`) و با trap در exit پاک می‌کند.
- **پیش‌شرط لاگ اختصاصی:** `--log-file` باید لاگ همان نمونهٔ سرور ایزولهٔ تحت آزمون و بدون ترافیک هم‌زمان باشد. شمارش رویدادها می‌تواند لاگ خالی/کهنه/جایگزین‌شده/نامرتبط یا ترافیک اضافی را آشکار کند، اما ثابت نمی‌کند رویدادها از کدام سرور آمده‌اند و استفاده از لاگ مشترک را ایمن نمی‌کند؛ این مسئولیت فراخوان است.
- سه درخواست به مسیر ناشناختهٔ `POST /api/v1/__log_probe__` (بدون نوشتن DB): نشانگر ساختگی در هدر `X-Probe-Marker`، در query `?probe=...` و در بدنهٔ JSON.
- **اعتبارسنجی پاسخ کنترل:** وضعیت باید `404` باشد و بدنه باید ساختار واقعی `ApiResponse` خطا را داشته باشد: `"success":false` و `"code":"ROUTE_NOT_FOUND"`. سپس وضعیت و بدنهٔ هر سه پاسخ نشانگردار با همین کنترل مقایسه می‌شود.
- **گارد pass کاذب:** اسکریپت device/inode و اندازهٔ فایل لاگ را پیش از اجرا ثبت می‌کند و جایگزینی فایل یا کوچک‌شدن آن را رد می‌کند. در بخش افزوده‌شده دقیقاً چهار رویداد `HTTP response status:` و دقیقاً چهار رویداد `"404 Not Found"` لازم است (یکی به‌ازای هر درخواست)؛ رویداد اضافی به‌عنوان ترافیک هم‌زمان/نامرتبط رد می‌شود. همهٔ بررسی‌های محتوا فقط روی بخش افزوده‌شده در همین اجرا اعمال می‌شوند.
- **پوشش request line محدود و جداگانه:** نبود نشانگرهای هدر/query/بدنه به‌تنهایی ثابت نمی‌کند که `method` و version خام لاگ نمی‌شوند. اسکریپت جداگانه request line شناخته‌شدهٔ probe (`POST /api/v1/__log_probe__ ... HTTP/x`) را حتی با پیشوند/کوتیشن لاگر جست‌وجو می‌کند و نتیجه را در خط `probe request-line coverage` گزارش می‌دهد؛ نبود برچسب‌های حذف‌شده (`HTTP method:`، `HTTP version:`، `HTTP request line:`، `HTTP target:`، `HTTP path:`، `HTTP query:`، `HTTP request body:`، `HTTP response body:`، `HTTP header:`) جداگانه در خط `removed-label coverage` گزارش می‌شود. پاس‌شدن این بررسی‌ها همهٔ راه‌های ممکن ثبت method/version را رد نمی‌کند.
- بررسی‌های دیگر: نبود هر سه نشانگر ساختگی در بخش افزوده‌شده.
- **وضعیت: آزمون و Build اجرا نشده‌اند؛** فقط صحت نحوی اسکریپت با `bash -n` بررسی شد. اجرا نیازمند تأیید جداگانه است.

#### وضعیت تأیید و محدودیت‌ها

- تغییر کد پیاده‌سازی شد؛ Build و آزمون اجرا نشدند و پاس‌شدن رفتار تأیید نشده است.
- هیچ API یا دیتابیس فراخوانی نشد، شناسهٔ کسب‌وکاری تولید نشد و Schema/نقش/مجوز تغییر نکرد.
- `PATCH Province` همچنان غیرفعال است و آداپتور `test` همچنان متصل‌نشده است.

### 18.59 لوله‌کشی داخلی `ActorContext` در مسیر واریز — 2026-12-08 (آزمون اجرا نشده)

#### دامنه و مبنا

- مبنای کار `ca0e54a` بود؛ `git status --short` پیش از شروع فقط شامل تغییرات مرحلهٔ لاگ HTTP و مستندات آن بود و تغییر غیرمنتظره‌ای وجود نداشت.
- هدف: عبور صریح یک `std::optional<AccessControl::ActorContext>` در زنجیرهٔ واریز، بدون resolve هویت، بدون مجوز و بدون حسابرسی.
- خارج از دامنه و انجام‌نشده: parse کردن `Authorization`؛ پذیرش actor ID از body/query/header؛ تزریق یا فراخوانی resolver؛ تغییر `main.cpp`؛ اتصال آداپتور `test`، Bearer یا Gateway؛ نوشتن actor/audit در دیتابیس؛ تغییر پاسخ‌ها، نوشتن‌های مالی، مرزهای تراکنش یا replay؛ فعال‌سازی `PATCH Province`؛ Build، اجرای آزمون، سرور، HTTP، DB، SQL/migration، staging/commit/push.

#### فایل‌های تغییرکرده

- `src/web/httpserver.cpp` — فراخوانی `router.route(..., std::nullopt)` با comment صریح plumbing؛ include `<optional>`.
- `src/web/httprouter.h` / `src/web/httprouter.cpp` — پارامتر اختیاری actor در `route`؛ پاس دادن آن فقط به `depositController->deposit(body, actor)`.
- `src/web/depositcontroller.h` / `src/web/depositcontroller.cpp` — پارامتر اختیاری actor در `deposit` و پاس دادن آن به سرویس.
- `src/application/depositservice.h` / `src/application/depositservice.cpp` — پارامتر اختیاری actor؛ فقط `(void)actor` بدون ذخیره در state یا تغییر رفتار.
- `docs/PROJECT_CONTEXT.md` و `docs/PROJECT_HISTORY.md`.
- فایل‌های تست ignored (خارج از `git status` عادی): `tests/deposit_orchestration_test.cpp` و `tests/statement_http_500_test.cpp` فقط برای سازگاری امضا با `std::nullopt` به‌روزرسانی شدند؛ اجرا نشدند.

#### رفتار

- `HttpServer` هیچ هویت را resolve نمی‌کند و همیشه `std::nullopt` می‌فرستد.
- Router آرگومان را فقط به شاخهٔ deposit منتقل می‌کند؛ سایر مسیرها دست‌نخورده‌اند.
- `DepositService` context را نمی‌خواند و رفتارش با context حاضر یا غایب یکسان است.
- **وجود context مجوز نیست و نبود آن قاعده‌ای برای مسیرهای محافظت‌شدهٔ آینده نیست.**
- هیچ ستون actor یا رویداد audit نوشته نمی‌شود.

#### آزمون پیشنهادی (اضافه/اجرا نشده)

- یک harness fake بدون دیتابیس زنده که دو مورد را بررسی کند: (۱) عبور `std::nullopt` از Router/Controller به سرویس و حفظ پاسخ/مسیر مالی موجود؛ (۲) عبور یک `ActorContext` ساختگی تا سرویس بدون تغییر پاسخ یا نوشتن DB. تأیید شود که سرویس context را ذخیره نمی‌کند و رفتار با/بدون context یکسان است.
- **وضعیت: آزمون اضافه و اجرا نشده؛ Build نیز اجرا نشده است.**

#### محدودیت‌ها

- هویت واقعی، مجوز، ثبت actor در تراکنش و رویداد حسابرسی همچنان پیاده‌سازی نشده‌اند.
- `PATCH Province` غیرفعال است و آداپتور `test` متصل نشده است.

### 18.60 ثبت اتمیک عامل و رویداد حسابرسی واریز — 2026-12-08 (fake-verified)

#### دامنه و مبنا

- مبنا: `ca0e54a4b91e15932df61cd32bbf6d4401e7bdd9` با تغییرات قبلی لاگ HTTP و plumbing؛ `git diff --check` پیش و پس از کار خروجی ۰ داشت.
- هدف: ثبت اتمیک سه ستون عامل در INSERT تراکنش و یک رویداد `SUCCEEDED` حسابرسی در همان UnitOfWork، فقط برای مسیر دارای `ActorContext` و پس از تصمیم صریح `Allowed`.
- خارج از دامنه: resolve هویت، Bearer، Gateway، آداپتور `test`، تغییر `main.cpp`، فعال‌سازی `PATCH Province`، اجرای Migration/SQL، اتصال دیتابیس، سرور یا HTTP.

#### فایل‌های تغییرکرده

- `src/application/contracts/itransactionrepository.h` — فیلد `actor` در `TransactionLookupResult`؛ متد `createInitiatedWithActor` با پیاده‌سازی پیش‌فرض fail-closed.
- `src/application/contracts/itransactionunitofwork.h` — `audits()` روی همان UnitOfWork.
- `src/application/transactionservice.h/.cpp` — عامل در `ExistingTransactionResult`؛ پارامتر اختیاری actor در `createProcessing` و انتخاب `createInitiatedWithActor` در صورت وجود actor.
- `src/application/depositservice.h/.cpp` — `IAuthorizationDecider*` اختیاری؛ مجوز پیش از idempotency؛ درج audit پس از `complete()` و پیش از `commit`؛ قاعدهٔ replay هم‌عامل.
- `src/infrastructure/repository/transactionrepository.h/.cpp` — INSERT مشترک با/بدون ستون‌های عامل؛ خواندن ستون‌های عامل در `findByIdempotencyKeyForUpdate`.
- `src/infrastructure/repository/auditeventrepository.h/.cpp` (جدید) — درج `audit_event` روی connection مشترک.
- `src/infrastructure/unitofwork.h/.cpp` — ساخت و ارائهٔ `AuditEventRepository`.
- `CMakeLists.txt` — افزودن فایل‌های جدید و گزینهٔ opt-in `COREBANKING_OFFLINE_TESTS` (پیش‌فرض OFF) با targetهای `deposit_orchestration_test` و `statement_http_500_test`؛ target پیش‌فرض `CoreBanking` بدون تغییر.
- `tests/deposit_orchestration_test.cpp` — fake audit/authorization و ۷ بررسی جدید؛ `tests/withdrawal_orchestration_test.cpp` و `tests/reversal_withdrawal_orchestration_test.cpp` — به‌روزرسانی fake برای `audits()`.
- `docs/PROJECT_CONTEXT.md` و `docs/PROJECT_HISTORY.md`.

#### رفتار

- مسیر دارای actor: `Allowed` الزامی است؛ نبود decider → `AUTHORIZATION_UNAVAILABLE`، تصمیم غیر-`Allowed` → `AUTHORIZATION_DENIED`؛ هیچ‌کدام UnitOfWork نمی‌سازند و به مسیر legacy fallback نمی‌کنند.
- واریز جدید: سه ستون عامل در همان INSERT تراکنش؛ پس از `complete()` و پیش از `commit`، یک رویداد `SUCCEEDED` با `action=DEPOSIT`، `resource_type=TRANSACTION`، `resource_id=transactionId` و `changes` شامل `accountId`/`transactionId`/`journalId` درج می‌شود. شکست درج → rollback و `AUDIT_APPEND_FAILED` بدون commit.
- Replay هم‌عاملِ Completed: نتیجهٔ ذخیره‌شده بدون نوشتن مالی/actor و بدون رویداد دوم. عامل متفاوت یا غایب در ردیف ذخیره‌شده: مقایسهٔ کامل `PrincipalRef` → rollback + `IDEMPOTENCY_ACTOR_MISMATCH` (Rejected).
- مسیر `std::nullopt` بدون تغییر: بدون مجوز، بدون مقایسهٔ عامل، بدون audit، و همان پاسخ/نوشتن‌های قبلی.
- `HttpServer` همچنان `std::nullopt` می‌فرستد؛ `main.cpp` تغییر نکرد و `PATCH Province` غیرفعال است.

#### دستورها و نتایج

```bash
git diff --check
# exit 0

cmake --build /home/it4850/Projects/build-CoreBanking-Desktop-Debug -j2
# [100%] Built target CoreBanking — exit 0

cmake -S /home/it4850/Projects/CoreBanking -B /tmp/opencode/cb-offline-build2 \
  -DCOREBANKING_OFFLINE_TESTS=ON -DCMAKE_BUILD_TYPE=Debug
# Configure/Generate done — exit 0

cmake --build /tmp/opencode/cb-offline-build2 -j2
# Built target CoreBanking, CoreBankingOfflineLib, deposit_orchestration_test,
# statement_http_500_test — exit 0

ctest --test-dir /tmp/opencode/cb-offline-build2 --output-on-failure
# 100% tests passed, 0 tests failed out of 2 — exit 0
```

- آزمون‌های fake اضافی withdrawal/reversal نیز با g++ و Qt5Core کامپایل و اجرا شدند: `All withdrawal orchestration tests passed` و `All reversal withdrawal orchestration tests passed`.

#### تأییدنشده / محدودیت‌ها

- این نتایج فقط fake هستند و اتمیک‌بودن واقعی PostgreSQL، رفتار QPSQL برای `CAST(:changes AS jsonb)`/`timestamptz` و rollback واقعی audit را اثبات نمی‌کنند.
- مجوز مؤثر `INSERT` نقش غیرمالک نویسندهٔ `audit_event` هنوز تأیید نشده؛ فعال‌سازی تولید مسدود است.
- هیچ اتصال دیتابیس، SQL، Migration، سرور یا HTTP اجرا نشد.

### 18.61 حالت هویت آزمایشی opt-in در مرز HTTP واریز + قاعدهٔ مجوز واریز — 2026-12-08 (fake-verified)

#### دامنه و مبنا

- مبنا: `ca0e54a4b91e15932df61cd32bbf6d4401e7bdd9` با تغییرات قبلی (لاگ HTTP، plumbing، ثبت اتمیک عامل/audit)؛ `git diff --check` خروجی ۰ داشت.
- هدف: اتصال `TestActorContextResolver` به‌صورت opt-in (پیش‌فرض OFF) فقط روی `POST /api/v1/deposits`، رد هویت غیرقابل‌اعتماد پیش از هر UnitOfWork، و اعمال قاعدهٔ مالکیت/دامنه از طریق `IAuthorizationDecider`.
- خارج از دامنه: Gateway، گواهی، assertion امضاشده، Bearer auth، تغییر Schema، seed principal، تغییر نقش‌ها، فعال‌سازی روی سیستم در حال اجرا، سرور/HTTP واقعی/دیتابیس/SQL/Migration.

#### فایل‌های تغییرکرده

- `src/application/contracts/iaccountownershipfacts.h` (جدید) — پورت `IAccountOwnershipFacts` با `Owns`/`DoesNotOwn`/`Unavailable`.
- `src/application/contracts/ioperatorscopefacts.h` (جدید) — پورت `IOperatorScopeFacts` با `InScope`/`OutOfScope`/`Unavailable`.
- `src/application/depositauthorizationdecider.h/.cpp` (جدید) — قاعدهٔ واریز: مالکیت مشتری یا دامنهٔ اپراتور؛ بدون allow-all و بدون استثنای `test`؛ غیر-Deposit → `Unavailable`.
- `src/web/depositidentitygate.h/.cpp` (جدید) — `resolveDepositIdentity`: resolver تهی = OFF؛ در غیر این صورت هویت حل‌نشده با `401 IDENTITY_REQUIRED` رد می‌شود.
- `src/web/httpserver.h/.cpp` — سازندهٔ `IActorContextResolver*` اختیاری؛ فقط برای `POST /api/v1/deposits` facts از peer سوکت و «حضور» `Authorization` می‌سازد (مقدار خوانده/ثبت نمی‌شود).
- `src/application/depositservice.cpp` — نگاشت `Unavailable` به `AUTHORIZATION_UNAVAILABLE` جدا از `Denied`.
- `src/main.cpp` — حالت OFF (بدون resolver) و بدون decider (fail-closed)؛ فقط توضیح opt-in.
- `CMakeLists.txt` — افزودن فایل‌های جدید و target `test_actor_context_resolver_test`.
- `tests/deposit_orchestration_test.cpp` — fakeهای ownership/scope و بررسی‌های gate/decider.
- `docs/PROJECT_CONTEXT.md` و `docs/PROJECT_HISTORY.md`.

#### رفتار

- حالت OFF: resolver تهی، `std::nullopt`، مسیر legacy بدون تغییر؛ واریزهای legacy فعلاً ملزم به داشتن actor نیستند.
- حالت ON: فقط peer واقعی loopback + نبود کامل `Authorization` (حتی خالی رد می‌شود) → عامل ثابت `corebanking-development / PERSON / test` با correlation id سمت‌سرور. هویت حل‌نشده پیش از Router/UnitOfWork رد می‌شود؛ fallback به legacy ندارد.
- مجوز: مشتری مالک حساب یا اپراتور در دامنه مجاز است؛ در غیر این صورت و در صورت `Unavailable` بودن یک منبع، fail-closed. هیچ نقش/شناسه‌ای از درخواست خوانده نمی‌شود.
- `PATCH Province` همچنان غیرفعال است؛ سایر مسیرها تغییر نکرده‌اند.

#### دستورها و نتایج

```bash
git diff --check
# exit 0

cmake --build /home/it4850/Projects/build-CoreBanking-Desktop-Debug -j2
# [100%] Built target CoreBanking — exit 0

cmake -S /home/it4850/Projects/CoreBanking -B /tmp/opencode/cb-offline-build2 \
  -DCOREBANKING_OFFLINE_TESTS=ON -DCMAKE_BUILD_TYPE=Debug
# Configure/Generate done — exit 0

cmake --build /tmp/opencode/cb-offline-build2 -j2
# Built target CoreBanking, CoreBankingOfflineLib, deposit_orchestration_test,
# statement_http_500_test, test_actor_context_resolver_test — exit 0

ctest --test-dir /tmp/opencode/cb-offline-build2 --output-on-failure
# 100% tests passed, 0 tests failed out of 3 — exit 0
```

- fakeهای withdrawal/reversal نیز با g++ و Qt5Core کامپایل و اجرا شدند: `All withdrawal orchestration tests passed` و `All reversal withdrawal orchestration tests passed`.

#### تأییدنشده / محدودیت‌ها

- این نتایج فقط fake/offline هستند؛ هیچ درخواست HTTP واقعی، اتصال دیتابیس، SQL یا Migration اجرا نشد.
- حالت هویت آزمایشی روی هیچ سیستم در حال اجرا فعال نشده است.
- ترافیک پشت proxy محلی می‌تواند loopback دیده شود؛ این حالت فقط برای توسعهٔ محلی مستقیم است.
- اتمیک‌بودن واقعی PostgreSQL و مجوز مؤثر `INSERT` نویسندهٔ `audit_event` هنوز تأیید نشده؛ فعال‌سازی تولید مسدود است.
- هیچ منبع معتبر ownership/scope یا decider واقعی وجود ندارد؛ wiring واقعی fail-closed است.

### 18.62 آداپتور خواندنی مالکیت حساب واریز — 2026-12-14 (offline/fake-verified)

#### دامنه و مبنا

- هدف: پیاده‌سازی کوچک‌ترین آداپتور خواندنی `AccessControl::IAccountOwnershipFacts` برای قاعدهٔ مالکیت واریز، بدون wiring به startup/HTTP/مسیر واریز.
- مبنا: worktree موجود شامل Migration 023 (در زمان اجرا untracked؛ در baseline `a7301c4` tracked)؛ هیچ فایل موجودی حذف/بازنویسی نشد و 023 تغییر نکرد.
- خارج از دامنه: اتصال دیتابیس، اجرای SQL/Migration، ساخت binding/principal، credential، احراز هویت، مجوز اپراتور، تغییر مرز تراکنش، staging/commit/push.

#### فایل‌های تغییرکرده

- `src/infrastructure/repository/accountownershipfactsrepository.h/.cpp` (جدید) — پیاده‌سازی read-only قرارداد موجود.
- `tests/account_ownership_facts_test.cpp` (جدید) — آزمون‌های offline/fake.
- `CMakeLists.txt` — افزودن منبع آداپتور و target آفلاین `account_ownership_facts_test`.
- `docs/PROJECT_CONTEXT.md` و `docs/PROJECT_HISTORY.md`.

#### رفتار

- `SERVICE` بدون کوئری `DoesNotOwn` می‌دهد؛ فقط `PERSON` کوئری می‌شود.
- یک `SELECT EXISTS` پارامتری روی `api_principal`، `api_principal_customer_binding`، `customer` و `account_owner`؛ شرط‌ها: triple دقیق، principal فعال PERSON، binding فعال، customer فعال، account_owner فعال و `valid_from <= CURRENT_DATE <= valid_to` (یا `valid_to IS NULL`).
- نبود ردیف → `DoesNotOwn`؛ خطای `exec`/نبود ردیف نتیجه/مقدار NULL → `Unavailable`؛ هیچ خطایی `Owns` نمی‌شود.
- بدون cache، بدون قاعدهٔ جدید، بدون تغییر `DepositService`/`main.cpp`/HTTP/legacy/test actor/PATCH Province.

#### دستورها و نتایج

```bash
git diff --check
# exit 0

cmake --build /home/it4850/Projects/build-CoreBanking-Desktop-Debug -j2
# [100%] Built target CoreBanking — exit 0

cmake -S /home/it4850/Projects/CoreBanking -B /tmp/opencode/cb-offline-build-ownership \
  -DCOREBANKING_OFFLINE_TESTS=ON -DCMAKE_BUILD_TYPE=Debug
# Configure/Generate done — exit 0

cmake --build /tmp/opencode/cb-offline-build-ownership -j2
# Built target account_ownership_facts_test — exit 0

ctest --test-dir /tmp/opencode/cb-offline-build-ownership --output-on-failure
# 100% tests passed, 0 tests failed out of 4 — exit 0
```

- اجرای مستقیم `account_ownership_facts_test`: ۹ بررسی پاس شد؛ فقط warning مورد انتظار `QSqlQuery::prepare: database not open` برای تست lookup failure چاپ شد.

#### تأییدنشده / محدودیت‌ها

- predicateهای SQL (join، status، `CURRENT_DATE`، `account_owner` date range) روی PostgreSQL اجرا نشده‌اند؛ تست‌ها فقط short-circuit SERVICE، نگاشت خطای lookup به `Unavailable` و رفتار fail-closed decider با factهای شبیه‌سازی‌شده را تأیید می‌کنند.
- مرز تاریخ در آداپتور `CURRENT_DATE` نشست دیتابیس و `valid_to` شامل (`>=`) است؛ هیچ reader موجود این قرارداد را تعریف نکرده و timezone تجاری تأییدنشده باقی مانده است.
- آداپتور به هیچ مسیر اجرایی وصل نیست؛ wiring واقعی، منبع `IOperatorScopeFacts`، resolver هویت و binding واقعی همچنان وجود ندارند.
- مجوز در `DepositService` پیش از `unitOfWork->begin()` اجرا می‌شود و آداپتور connection مستقل دارد؛ بررسی مالکیت در همان تراکنش واریز نیست. این شکاف در این مرحله تغییر نکرد.

### 18.63 بستن مرحلهٔ actor/audit واریز — 2026-12-14

- **وضعیت: Implemented; not verified through the API against the main database.**
- Baseline بازبینی‌شده: `a7301c4`.
- Clean checkout در حالت آفلاین هر چهار آزمون را پاس کرد: `deposit_orchestration_test`، `statement_http_500_test`، `test_actor_context_resolver_test` و `account_ownership_facts_test`. predicateهای SQL روی PostgreSQL و رفتار واقعی API تأیید نشدند.
- Migration 023 tracked است و طبق گزارش کاربر قبلاً اعمال شده؛ در این closeout دوباره اجرا یا اعتبارسنجی نشد.
- `AccountOwnershipFactsRepository` همچنان unwired است.
- سرور فعلی همان مسیر legacy واریز را دارد: هیچ resolver هویت واقعی و هیچ authorization decider واقعی wired نیست؛ APIهای موجود actor ذخیره‌شده، رویداد audit موفق یا ماندهٔ حساب لازم برای acceptance را expose نمی‌کنند.
- در این closeout هیچ کد، config، دیتابیس یا API تغییر نکرد؛ فقط مستندات به‌روز شد.

### 18.64 اعتبارسنج مستقل access token (JWT) + شبیه‌ساز offline صادرکننده — 2026-12-15

#### محدوده

- افزودن یک اعتبارسنج standalone و unwired برای Bearer JWT با `RS256` و شبیه‌ساز offline صادرکننده فقط برای تست.
- بدون نصب/اجرای Keycloak، بدون Gateway، بدون تغییر HTTP routing، actor resolution، `DepositService`، `main.cpp` یا flow واریز.
- بدون PostgreSQL، Migration 023، principal/binding، legacy deposit، development test actor یا PATCH Province.

#### فایل‌های تغییرکرده

- `src/application/contracts/iaccesstokenvalidator.h` (جدید) — قرارداد `IAccessTokenValidator`، `ValidatedAccessToken{issuer, subject}` و کدهای خطای validation.
- `src/application/accesstokenvalidator.h/.cpp` (جدید) — پیاده‌سازی `RS256` با OpenSSL، انتخاب کلید بر اساس `kid` از map صریح PEM، clock تزریق‌پذیر و `validateAt`.
- `tests/access_token_validator_test.cpp` (جدید؛ در `.gitignore` به‌صورت `tests/` ignored است و برای commit نیاز به force-add دارد) — تولید کلید RSA در حافظه، امضای fixture در همان process و آزمون‌های offline.
- `CMakeLists.txt` — افزودن منابع validator، `find_package(OpenSSL REQUIRED)`، لینک `OpenSSL::Crypto` و target آفلاین `access_token_validator_test`.
- `docs/PROJECT_CONTEXT.md` و `docs/PROJECT_HISTORY.md`.

#### رفتار اعتبارسنج

- فقط compact JWT سه‌بخشی با base64url سخت‌گیرانه (بدون padding/whitespace/کاراکتر نامعتبر) پذیرفته می‌شود.
- `alg` باید دقیقاً `RS256` باشد؛ `none`، `HS256` و سایر الگوریتم‌ها `UnsupportedAlgorithm`.
- `kid` باید رشتهٔ غیرblank و در map کلیدهای trusted موجود باشد؛ کلید ناشناخته `UnknownKey`. هیچ JWKS، `jku`، URL یا metadata از توکن خوانده یا fetch نمی‌شود.
- امضا روی `header.payload` دقیقاً همان segmentهای دریافتی با RSA PKCS#1 v1.5 و SHA-256 بررسی می‌شود؛ امضای نامعتبر `InvalidSignature`.
- JOSE header `typ` باید `Bearer` باشد؛ `typ=ID` به‌عنوان ID token رد می‌شود و `typ` غایب/دیگر `MalformedToken` است. این بررسی با نشانگر payload `typ=Bearer` در Keycloak یکی نیست و در بخش 18.65 به‌عنوان شکاف سازگاری ثبت شد.
- `iss` دقیقاً برابر issuer پیکربندی‌شده؛ `aud` به‌صورت string یا array شامل audience پیکربندی‌شده؛ `azp` دقیقاً برابر sign-in client؛ `sub` رشتهٔ غیرblank؛ `exp` عددی و معتبر.
- توکن در `now >= exp` منقضی است؛ `nbf` در صورت وجود باید `now >= nbf` باشد؛ `iat` در صورت وجود نباید از `now` جلوتر باشد. `nbf`/`iat` غیرعددی `MalformedToken`.
- خروجی موفق فقط `(iss, sub)` است. هیچ PERSON status، binding 023، ownership، نقش، scope یا مجوز واریز استنتاج نمی‌شود.
- هیچ token، credential یا `Authorization` header لاگ نمی‌شود.

#### قرارداد تست

- Issuer تست: `https://issuer.test/realms/corebanking`؛ audience: `corebanking-api`؛ sign-in client: `corebanking-web`.
- کلید trust فقط در همان process تست تولید و استفاده می‌شود؛ هیچ issuer یا کلید تولیدی در کد/پیکربندی برنامه اضافه نشده است.
- زمان مبنا: `1700000000` ثانیهٔ UTC؛ clock تزریق‌شده و `validateAt` برای مرزهای زمانی.

#### دستورها و نتایج

```bash
cmake --build /home/it4850/Projects/build-CoreBanking-Desktop-Debug -j2
# Found OpenSSL 3.0.22؛ Configure/Generate done؛ [100%] Built target CoreBanking — exit 0

cmake -S /home/it4850/Projects/CoreBanking -B /tmp/opencode/cb-offline-build-token \
  -DCOREBANKING_OFFLINE_TESTS=ON -DCMAKE_BUILD_TYPE=Debug
# Configure/Generate done — exit 0

cmake --build /tmp/opencode/cb-offline-build-token -j2
# [100%] Built target access_token_validator_test — exit 0

ctest --test-dir /tmp/opencode/cb-offline-build-token --output-on-failure
# 100% tests passed, 0 tests failed out of 5 — exit 0
# deposit_orchestration_test، statement_http_500_test،
# test_actor_context_resolver_test، account_ownership_facts_test،
# access_token_validator_test

/tmp/opencode/cb-offline-build-token/access_token_validator_test
# ALL CHECKS PASSED — exit 0

git diff --check
# exit 0
```

#### پوشش آزمون جدید

- توکن معتبر (خام و با پیشوند `Bearer `)، امضای نامعتبر (کلید دیگر با همان kid)، kid ناشناخته.
- نادیده‌گرفتن `jku` وقتی kid trusted است و رد kid ناشناخته حتی با `jku`.
- issuer اشتباه، audience اشتباه (string)، audience array شامل/بدون audience مورد انتظار، azp اشتباه.
- `sub` غایب/blank، `exp` غایب/غیرعددی، توکن منقضی و مرز `now == exp`.
- مرزهای `nbf` (`now == nbf` معتبر، `now < nbf` رد) و `iat` (`iat == now` معتبر، `iat > now` رد).
- `nbf`/`iat` غیرعددی، `alg=none`، `alg=HS256`، `typ=ID`، `typ` غایب، توکن خالی/یک‌بخشی/دوبخشی/base64url نامعتبر.
- استفادهٔ `validate()` از clock تزریق‌شده.

#### تأییدنشده / محدودیت‌ها

- این نتیجه فقط اعتبارسنجی offline است؛ سازگاری واقعی با Keycloak (شکل دقیق claimها، `typ`، `azp`، audience mapper و rotation کلید) اجرا/تأیید نشده است.
- validator به هیچ مسیر HTTP، actor resolver، `DepositService` یا authorization decider وصل نیست؛ wiring و policy کلیدها (provisioning/rotation/revocation) کار مرحلهٔ بعد است.
- هیچ principal، binding 023، PERSON status، ownership یا مجوز واریز ساخته/استنتاج نشده است.
- وضعیت مرحلهٔ actor/audit واریز بدون تغییر و همچنان **Implemented; not verified through the API against the main database** است.
- `tests/access_token_validator_test.cpp` به‌خاطر ignore بودن `tests/` در `git status` دیده نمی‌شود؛ برای commit باید به‌صورت صریح force-add شود (این مرحله staging انجام نداد).

### 18.65 قرارداد توکن Keycloak برای تولید — مستندسازی فقط (2026-12-15)

#### محدوده

- ثبت قرارداد پیشنهادی تولید برای اعتبارسنج access token و Keycloak، بدون پیاده‌سازی، wiring، پیکربندی یا تغییر رفتار.
- بدون نصب/اجرای Keycloak، بدون Gateway، بدون تغییر HTTP routing، actor resolution، `DepositService`، `main.cpp` یا flow واریز.
- بدون PostgreSQL، Migration 023، principal/binding، legacy deposit، development test actor یا PATCH Province.
- بدون درخواست/ثبت/ذخیرهٔ توکن خام، credential یا `Authorization` header.

#### منابع بررسی‌شده

- مستندات رسمی Keycloak **26.8.2**، Server Administration Guide: OIDC endpoints/discovery، audience support، service accounts، token exchange، rotating/passive/compromised keys، و session revocation.
- سورس Keycloak 26.8.2: `TokenManager` (تنظیم `token.type(...)` روی payload و `TOKEN_TYPE_ID` برای ID token)، `TokenUtil` (`TOKEN_TYPE_BEARER`)، `AccessToken`/`JsonWebToken` (claim `typ` در payload)، و `JWSBuilder` (فیلد `typ` در JOSE header فقط وقتی caller مقدار بدهد).
- `src/application/accesstokenvalidator.h/.cpp`، `src/application/contracts/iaccesstokenvalidator.h` و `tests/access_token_validator_test.cpp` در مخزن.

#### یافته‌های تأییدشده

- اعتبارسنج committed فقط `RS256` را می‌پذیرد، کلید را از map صریح `kid -> PEM` می‌گیرد، هیچ discovery/JWKS/URL از توکن fetch نمی‌کند، و `iss`/`aud`/`azp`/`sub`/`exp`/`nbf`/`iat` را طبق قرارداد بررسی می‌کند.
- اعتبارسنج committed نشانگر access token را از **JOSE header `typ`** می‌خواند و `Bearer` می‌خواهد.
- Keycloak نشانگر access token را در **payload `typ`** با مقدار `Bearer` قرار می‌دهد؛ ID token مقدار `typ=ID` دارد. JOSE header `typ` یک فیلد جداگانه است و نشانگر access token نیست.
- بنابراین توکن واقعی Keycloak ممکن است با `MalformedToken` رد شود؛ این یک شکاف سازگاری است، نه تأیید سازگاری. اصلاح آن نیازمند تغییر کد در مرحلهٔ جداگانه و پس از تأیید است (این اصلاح در بخش 18.66 انجام و با آزمون آفلاین تأیید شد).
- fixture تست `typ` را در JOSE header می‌گذارد و همین رفتار را تأیید می‌کند؛ آزمون offline سازگاری با Keycloak واقعی را اثبات نمی‌کند.

#### قرارداد ثبت‌شده در Context

- pin کردن دقیق `iss` مطابق discovery و مقایسهٔ `issuer`/`jwks_uri` پیش از wiring.
- دریافت کلید فقط از `jwks_uri` مورد اعتماد، cache بر اساس `kid`، refresh کنترل‌شده برای `kid` ناشناخته، fail-closed در خطا/پاسخ خالی، و ممنوعیت `jku`/`x5u`/`jwk` از توکن.
- نگهداری کلیدهای passive تا انقضای توکن‌های قدیمی به‌علاوهٔ skew و رویهٔ کلید compromised.
- audience `corebanking-api` با audience mapper روی `corebanking-web`، و الزام هم‌زمان `aud` و `azp=corebanking-web`.
- بررسی payload `typ=Bearer` به‌صورت case-sensitive، رد `ID`/غایب/`bearer`، و عدم اتکا به JOSE header `typ`.
- سیاست فقط کاربر انسانی: رد service account و token exchange، با محدودیت سمت Keycloak به‌عنوان کنترل اصلی و بررسی‌های Core به‌عنوان defense-in-depth.
- چرخهٔ `(iss, sub)` برای binding 023: بدون email/username، بدون ارث‌بری پس از delete/recreate، و بی‌اعتبار شدن در restore/migration/تغییر issuer.
- تفکیک revocation نشست Keycloak از deactivation در Core؛ توکن access پس از logout تا `exp` معتبر می‌ماند.
- عمر توکن و clock skew به‌عنوان تصمیم مالک، بدون فرض مقدار پیش‌فرض.

#### فایل‌های تغییرکرده

- `docs/PROJECT_CONTEXT.md` — افزودن بخش 18.6 و به‌روزرسانی خلاصهٔ وضعیت؛ اصلاح عبارت `typ` برای تفکیک JOSE header از payload.
- `docs/PROJECT_HISTORY.md` — اصلاح عبارت `typ` در 18.64 و افزودن همین بخش 18.65.

#### دستورها و نتایج

```bash
git diff --check
# exit 0
```

- Build، آزمون API، SQL یا اجرای Keycloak در این مرحله اجرا نشد؛ دامنه فقط مستندسازی بود.
- هیچ فایل کد، پیکربندی، Schema یا دادهٔ دیتابیس تغییر نکرد.

#### تأییدنشده / محدودیت‌ها

- سازگاری با توکن واقعی Keycloak **تأییدنشده** است؛ هیچ realm مستقر، discovery واقعی، JWKS یا توکن واقعی بررسی نشد.
- نسخه/URL محیط تولید ناشناخته است و در سند جای‌نگهدار باقی مانده؛ نسخهٔ مستندات مرجع 26.8.2 است، نه نسخهٔ deployment.
- رفتار واقعی JOSE header `typ` در deployment، محل audience mapper، تنظیمات service account/token exchange، سیاست rotation و عمر توکن تأیید نشده‌اند.
- wiring اعتبارسنج به HTTP/actor resolution/`DepositService` انجام نشد و مجاز نیست تا ورودی‌های بخش 18.6.3 تأمین شوند.
- وضعیت actor/audit واریز بدون تغییر و همچنان **Implemented; not verified through the API against the main database** است.

### 18.66 اصلاح بررسی نوع access token Keycloak — 2026-12-15

#### محدوده

- اصلاح محل بررسی نشانگر نوع توکن در `AccessTokenValidator`: حذف الزام JOSE header `typ` و بررسی payload امضاشده.
- بدون نصب/تماس با Keycloak، بدون JWKS fetching، بدون wiring HTTP/واریز، بدون PostgreSQL/Migration 023، و بدون principal/binding.
- بدون تغییر legacy deposit، development test actor یا PATCH Province.

#### فایل‌های تغییرکرده

- `src/application/accesstokenvalidator.cpp` — حذف بررسی JOSE header `typ`؛ افزودن بررسی payload `typ` پس از تأیید امضا. بررسی `alg`/`kid`/امضا و claimهای `iss`/`aud`/`azp`/`sub`/`exp`/`nbf`/`iat` بدون تغییر ماند.
- `tests/access_token_validator_test.cpp` — fixture پیش‌فرض به header `typ=JWT` و payload `typ=Bearer` تغییر کرد؛ آزمون‌های regression نوع توکن اضافه شدند.
- `docs/PROJECT_CONTEXT.md` و `docs/PROJECT_HISTORY.md` — ثبت اصلاح و نتایج واقعی.

#### رفتار اصلاح‌شده

- JOSE header `typ` دیگر شرط پذیرش نیست و هیچ مقدار ثابتی برای آن hard-code نشده است.
- پس از موفقیت بررسی امضا، payload `typ` باید رشتهٔ دقیق `Bearer` باشد.
- payload `typ=ID` → `IdTokenRejected`؛ payload `typ` غایب، غیررشته یا هر مقدار دیگر → `MalformedToken`.
- توکنی که `Bearer` فقط در JOSE header دارد و payload آن `typ` ندارد رد می‌شود.
- ترتیب بررسی: `alg` → `kid`/کلید trusted → امضا → payload `typ` → `iss` → `aud` → `azp` → `sub` → `exp`/`nbf`/`iat`.

#### آزمون‌های جدید

- پذیرش توکن معتبر با JOSE header `typ=JWT` و payload `typ=Bearer`.
- پذیرش توکن معتبر بدون JOSE header `typ` و با payload `typ=Bearer`.
- رد payload `typ=ID` حتی وقتی JOSE header `typ=Bearer` است.
- رد payload `typ` غایب، غیررشته (`123`) و ناخواسته (`bearer`).
- رد توکنی که `Bearer` فقط در JOSE header قرار دارد.

#### دستورها و نتایج

```bash
cmake --build /tmp/opencode/cb-offline-build-token -j2
# [100%] Built target access_token_validator_test — exit 0
# CoreBanking و CoreBankingOfflineLib نیز ساخته شدند.

ctest --test-dir /tmp/opencode/cb-offline-build-token --output-on-failure
# 100% tests passed, 0 tests failed out of 5 — exit 0
# deposit_orchestration_test، statement_http_500_test،
# test_actor_context_resolver_test، account_ownership_facts_test،
# access_token_validator_test

/tmp/opencode/cb-offline-build-token/access_token_validator_test
# ALL CHECKS PASSED — exit 0
```

#### تأییدنشده / محدودیت‌ها

- سازگاری با توکن واقعی Keycloak همچنان **تأییدنشده** است؛ هیچ realm، discovery، JWKS یا توکن واقعی بررسی نشد.
- شکل واقعی JOSE header `typ` در deployment و claimهای واقعی Keycloak تأیید نشده‌اند؛ آزمون‌ها فقط fixture آفلاین با شکل مورد انتظار Keycloak هستند.
- JWKS fetching، rotation، wiring HTTP/actor resolution/`DepositService` و acceptance واریز انجام نشدند.
- وضعیت actor/audit واریز بدون تغییر و همچنان **Implemented; not verified through the API against the main database** است.

### 18.67 ثبت توسعه‌ای عامل `test` روی همهٔ تراکنش‌های مالی جدید — 2026-12-15

#### محدوده

- ثبت attribution عامل ثابت سمت‌سرور `corebanking-development / PERSON / test` روی همهٔ تراکنش‌های مالیِ تازه‌ساخته‌شده: واریز، برداشت، انتقال و برگشت.
- فقط توسعه‌ای و OFF پیش‌فرض؛ بدون درخواست HTTP، بدون نوشتن/خواندن دیتابیس، بدون Migration، بدون Keycloak/JWKS، بدون principal/binding، بدون تغییر legacy deposit و بدون PATCH Province.
- عامل فقط attribution است: هیچ مجوز/مالکیت/binding نمی‌گیرد و هیچ قاعدهٔ مجوز دور زده نمی‌شود.

#### فایل‌های تغییرکرده

- `src/web/financialidentitygate.h/.cpp` — جایگزین `depositidentitygate`؛ `resolveFinancialIdentity` با حالت OFF (resolver تهی) و رد `401 IDENTITY_REQUIRED` هنگام نبود هویت قابل‌اعتماد.
- `src/web/httpserver.h/.cpp` — resolver اختیاری برای همهٔ مسیرهای ایجاد تراکنش؛ `isFinancialTransactionCreationRoute`؛ ارسال `std::nullopt` به‌عنوان actor مجوزدهی و attribution جداگانه.
- `src/web/httprouter.h/.cpp` و کنترلرهای deposit/withdrawal/transfer/reversal — پارامتر `attribution` جدا از `actor`.
- `src/application/depositservice.h/.cpp` — مسیر `actor` با قرارداد fail-closed قبلی؛ مسیر attribution بدون مشورت با decider و بدون تغییر نتیجهٔ عملیات؛ replay فقط در مسیر authorization قاعدهٔ تطابق عامل را دارد.
- `src/application/transactionservice.h/.cpp` — `createProcessing` عامل را با `createInitiatedWithActor` می‌نویسد.
- `src/application/withdrawalservice.h/.cpp` — پاس دادن attribution به `createProcessing`.
- `src/application/transferservice.h/.cpp` — جایگزینی INSERT خام با `ITransactionRepository::createInitiated` / `createInitiatedWithActor` از UnitOfWork.
- `src/application/reversalservice.h/.cpp` — پاس دادن attribution به `createInitiatedWithActor`.
- `src/infrastructure/repository/transactionrepository.cpp` — نقل‌قول نام جدول `"transaction"` برای سازگاری با SQLite در آزمون آفلاین (معادل PostgreSQL).
- `src/main.cpp` — سوئیچ `kEnableDevelopmentTestActorAttribution = false` و ساخت resolver فقط در حالت فعال.
- `tests/deposit_orchestration_test.cpp`، `tests/withdrawal_orchestration_test.cpp`، `tests/reversal_withdrawal_orchestration_test.cpp`، `tests/transfer_actor_attribution_test.cpp` — آزمون‌های attribution.
- `CMakeLists.txt` — targetهای `transfer_actor_attribution_test`، `withdrawal_orchestration_test` و `reversal_withdrawal_orchestration_test` زیر `COREBANKING_OFFLINE_TESTS`.
- `docs/PROJECT_CONTEXT.md` و `docs/PROJECT_HISTORY.md` — ثبت این مرحله.

#### رفتار

- **حالت OFF (پیش‌فرض):** resolver تهی است؛ هیچ actor ساخته نمی‌شود و همهٔ مسیرها دقیقاً legacy می‌مانند.
- **حالت فعال:** فقط برای peer loopback و در نبود هدر `Authorization`، عامل `test` resolve می‌شود؛ هویت غیرقابل‌resolve پیش از Router با `401 IDENTITY_REQUIRED` رد می‌شود.
- **واریز:** `createInitiatedWithActor` سه ستون عامل را در همان INSERT می‌نویسد؛ مسیر `actor` مجوزدهی همچنان به decider و تصمیم `Allowed` نیاز دارد، ولی attribution بدون decider هم ذخیره می‌شود.
- **برداشت/برگشت:** `createInitiatedWithActor` استفاده می‌شود؛ مسیر بدون attribution همان `createInitiated` legacy است.
- **انتقال:** INSERT خام حذف و به `ITransactionRepository` منتقل شد؛ attribution با همان مسیر actor-bearing ذخیره می‌شود.
- **بازکردن حساب:** هیچ تراکنش مالی نمی‌سازد؛ صریحاً بدون attribution می‌ماند.
- **عدم override:** عامل هرگز از هدر/بدنه/query خوانده نمی‌شود؛ فیلدهای `actor`/`actorId` در بدنه نادیده گرفته می‌شوند.
- **Replay:** فقط مسیر authorization قاعدهٔ تطابق کامل `PrincipalRef` را دارد؛ attribution رفتار idempotency قدیمی را حفظ می‌کند.

#### دستورها و نتایج

```bash
cmake --build /home/it4850/Projects/build-CoreBanking-Desktop-Debug -j2
# [100%] Built target CoreBanking — exit 0

cmake --build /tmp/opencode/cb-offline-build-token -j2
# [100%] Built target reversal_withdrawal_orchestration_test — exit 0

ctest --test-dir /tmp/opencode/cb-offline-build-token --output-on-failure
# 100% tests passed, 0 tests failed out of 8 — exit 0
# deposit_orchestration_test، statement_http_500_test،
# test_actor_context_resolver_test، account_ownership_facts_test،
# access_token_validator_test، transfer_actor_attribution_test،
# withdrawal_orchestration_test، reversal_withdrawal_orchestration_test

git diff --check
# exit 0
```

#### پوشش آزمون جدید

- واریز: attribution با decider Allowed، بدون decider و با decider Denied همگی عامل را ذخیره می‌کنند؛ replay نتیجهٔ ذخیره‌شده را بدون تراکنش جدید برمی‌گرداند؛ فیلدهای actor در بدنه نادیده گرفته می‌شوند.
- برداشت: attribution از `createInitiatedWithActor` استفاده می‌کند و عامل `test` را ذخیره می‌کند؛ مسیر بدون attribution از `createInitiated` legacy استفاده می‌کند؛ فیلدهای actor در بدنه نادیده گرفته می‌شوند.
- برگشت: attribution از `createInitiatedWithActor` استفاده می‌کند؛ مسیر بدون attribution legacy است.
- انتقال: آزمون آفلاین SQLite ثابت می‌کند `createInitiatedWithActor` سه ستون عامل را در همان INSERT می‌نویسد و `createInitiated` همهٔ ستون‌های عامل را NULL می‌گذارد.
- gate: حالت OFF مسیر legacy را حفظ می‌کند؛ peer غیر-loopback و هدر `Authorization` حاضر رد می‌شوند؛ loopback عامل `test` را resolve می‌کند.

#### تأییدنشده / محدودیت‌ها

- هیچ درخواست HTTP یا نوشتن/خواندن دیتابیس انجام نشد؛ ذخیرهٔ واقعی ستون‌های عامل، اتمیک‌بودن و رفتار PostgreSQL تأییدنشده‌اند.
- `TransferService` در آزمون آفلاین قابل ساخت نیست (SQL مخصوص PostgreSQL)؛ فقط مسیر repository با SQLite آزموده شد، نه flow کامل انتقال.
- حالت attribution روی هیچ سیستم در حال اجرا فعال نشده و OFF پیش‌فرض است.
- وضعیت actor/audit واریز همچنان **Implemented; not verified through the API against the main database** است.

### 18.68 گزینهٔ CMake برای فعال‌سازی attribution توسعه‌ای `test` — 2026-12-15

#### محدوده

- جایگزینی مقدار hardcoded `false` برای `kEnableDevelopmentTestActorAttribution` در `src/main.cpp` با گزینهٔ CMake با نام `COREBANKING_ENABLE_DEVELOPMENT_TEST_ACTOR_ATTRIBUTION` (پیش‌فرض `OFF`).
- تعریف ماکرو فقط برای هدف `CoreBanking` (نه کتابخانهٔ آفلاین و نه سایر targetها).
- بدون تغییر resolver، transaction serviceها، مجوزدهی، replay، رفتار پذیرش actor از کلاینت، fallback یا بازکردن حساب.
- بدون commit کردن preset فعال، بدون تغییر پیش‌فرض، و بدون نصب/تماس Keycloak، gateway، API، PostgreSQL، Migration، داده/binding یا PATCH Province.

#### فایل‌های تغییرکرده

- `CMakeLists.txt` — افزودن `option(COREBANKING_ENABLE_DEVELOPMENT_TEST_ACTOR_ATTRIBUTION ... OFF)` و `target_compile_definitions(CoreBanking PRIVATE COREBANKING_ENABLE_DEVELOPMENT_TEST_ACTOR_ATTRIBUTION=1)` داخل `if(...)`.
- `src/main.cpp` — جایگزینی `constexpr bool kEnableDevelopmentTestActorAttribution = false;` با `#if defined(...)` که مقدار `true`/`false` را تعیین می‌کند.
- `docs/PROJECT_CONTEXT.md` و `docs/PROJECT_HISTORY.md` — ثبت گزینه، روش فعال/غیرفعال‌سازی و هشدار.

#### رفتار

- **OFF (پیش‌فرض):** ماکرو تعریف نمی‌شود؛ `kEnableDevelopmentTestActorAttribution=false`؛ resolver ساخته نمی‌شود؛ همهٔ مسیرها legacy.
- **ON:** ماکرو فقط روی `CoreBanking` تعریف می‌شود؛ resolver موجود (`TestActorContextResolver(true)`) فعال می‌شود و عامل ثابت `corebanking-development / PERSON / test` را برای واریز/برداشت/انتقال/برگشت تازه‌ساخته‌شده، فقط با شرط loopback و نبود هدر `Authorization`، می‌دهد.
- هیچ actor از کلاینت پذیرفته نمی‌شود، مجوزدهی/replay تغییر نمی‌کند، fallback از احراز هویت واقعی وجود ندارد، و بازکردن حساب تراکنش مالی نمی‌سازد.

#### روش فعال/غیرفعال‌سازی

- Qt Creator: `Projects → Build Settings → CMake` و افزودن `COREBANKING_ENABLE_DEVELOPMENT_TEST_ACTOR_ATTRIBUTION=ON` (خاموش: `=OFF` یا حذف). سپس rebuild.
- خط فرمان (فعال): `cmake -DCOREBANKING_ENABLE_DEVELOPMENT_TEST_ACTOR_ATTRIBUTION=ON /home/it4850/Projects/build-CoreBanking-Desktop-Debug` سپس `cmake --build /home/it4850/Projects/build-CoreBanking-Desktop-Debug -j2`.
- خط فرمان (غیرفعال): همان دستور با `=OFF` سپس rebuild.
- **پس از تغییر گزینه rebuild لازم است.**
- **هشدار:** build با ON فقط برای توسعهٔ محلی است؛ deploy نکنید و پشت reverse proxy/tunnel که ترافیک راه‌دور را loopback نشان می‌دهد اجرا نکنید.

#### دستورها و نتایج

```bash
# OFF
cmake --build /home/it4850/Projects/build-CoreBanking-Desktop-Debug -j2
# [100%] Built target CoreBanking — exit 0
grep COREBANKING_ENABLE_DEVELOPMENT_TEST_ACTOR_ATTRIBUTION \
  /home/it4850/Projects/build-CoreBanking-Desktop-Debug/CMakeCache.txt
# COREBANKING_ENABLE_DEVELOPMENT_TEST_ACTOR_ATTRIBUTION:BOOL=OFF
# flags.make: ماکرو وجود ندارد (مورد انتظار)

# ON
cmake -DCOREBANKING_ENABLE_DEVELOPMENT_TEST_ACTOR_ATTRIBUTION=ON \
  /home/it4850/Projects/build-CoreBanking-Desktop-Debug
cmake --build /home/it4850/Projects/build-CoreBanking-Desktop-Debug -j2
# [100%] Built target CoreBanking — exit 0
grep COREBANKING_ENABLE_DEVELOPMENT_TEST_ACTOR_ATTRIBUTION \
  /home/it4850/Projects/build-CoreBanking-Desktop-Debug/CMakeCache.txt
# COREBANKING_ENABLE_DEVELOPMENT_TEST_ACTOR_ATTRIBUTION:BOOL=ON
# flags.make: COREBANKING_ENABLE_DEVELOPMENT_TEST_ACTOR_ATTRIBUTION=1
# فقط CMakeFiles/CoreBanking.dir/flags.make (scope درست)

# آزمون آفلاین
ctest --test-dir /tmp/opencode/cb-offline-build-token --output-on-failure
# 100% tests passed, 0 tests failed out of 8 — exit 0

git diff --check
# exit 0
```

#### وضعیت build محلی

- build مجاز `/home/it4850/Projects/build-CoreBanking-Desktop-Debug` در پایان **ON** باقی گذاشته شد (build توسعهٔ محلی تأییدشده).
- build آفلاین `/tmp/opencode/cb-offline-build-token` همچنان **OFF** (پیش‌فرض) است.
- برای بازگرداندن build محلی به OFF: `cmake -DCOREBANKING_ENABLE_DEVELOPMENT_TEST_ACTOR_ATTRIBUTION=OFF /home/it4850/Projects/build-CoreBanking-Desktop-Debug && cmake --build /home/it4850/Projects/build-CoreBanking-Desktop-Debug -j2`.

#### تأییدنشده / محدودیت‌ها

- هیچ درخواست HTTP، اتصال PostgreSQL، Keycloak، Migration یا ساخت داده انجام نشد؛ رفتار runtime و ذخیرهٔ واقعی ستون‌های عامل تأییدنشده‌اند.
- وضعیت actor/audit واریز همچنان **Implemented; not verified through the API against the main database** است.

### 18.69 Stage 01 — مدل دامنهٔ چرخه عمر کارت — 2026-12-16

#### محدوده و مبنا

- Baseline: `e41c231358373d8196626b52947b80b462504a17` روی `main`؛ working tree پیش از تغییر تمیز بود.
- فقط مدل دامنهٔ آفلاین کارت و آزمون‌های آن؛ بدون API، Repository، Schema/Migration، اتصال دیتابیس، عملیات مالی، PAN یا تغییر مجوزدهی.
- فرض محصولی صریح: هر کارت به یک حساب داخلی متصل است؛ یک حساب می‌تواند چند کارت داشته باشد؛ بدون سیاست انقضا در این مرحله.

#### فایل‌های تغییرکرده

- `src/domain/card.h` و `src/domain/card.cpp` — کلاس `Card` با وضعیت‌های `ACTIVE`/`BLOCKED`/`CANCELLED`، اتصال تغییرناپذیر به `accountId`، انتقال‌های `block`/`unblock`/`cancel`، ماتریس انتقال و `isEligibleForCardTransfer`.
- `tests/card_lifecycle_test.cpp` — آزمون‌های آفلاین اتصال کارت به حساب، چند کارت برای یک حساب، ماتریس انتقال، تکرار/اقدام نامعتبر، پایانی‌بودن `CANCELLED` و واجد شرایط بودن فقط `ACTIVE`.
- `CMakeLists.txt` — افزودن فایل‌های دامنه به منابع و target آفلاین `card_lifecycle_test`.
- `docs/PROJECT_CONTEXT.md` و `docs/PROJECT_HISTORY.md` — ثبت وضعیت و شواهد Stage 01.

#### رفتار انتقال‌ها

- مجاز: `ACTIVE → BLOCKED`، `ACTIVE → CANCELLED`، `BLOCKED → ACTIVE`، `BLOCKED → CANCELLED`.
- ردشده: هر انتقال از `CANCELLED`، تکرار `block` روی `BLOCKED`، `unblock` روی `ACTIVE`، تکرار `cancel` روی `CANCELLED` و `unblock`/`block` روی `CANCELLED`.
- اقدام ردشده وضعیت را تغییر نمی‌دهد.
- `isEligibleForCardTransfer()` فقط برای `ACTIVE` مقدار `true` می‌دهد؛ `BLOCKED` و `CANCELLED` واجد شرایط نیستند.

#### دستورها و نتایج

```bash
cmake -S . -B /tmp/opencode/cb-offline-build-stage01 -DCOREBANKING_OFFLINE_TESTS=ON
cmake --build /tmp/opencode/cb-offline-build-stage01 -j2
# Build موفق؛ targetهای CoreBanking، CoreBankingOfflineLib و آزمون‌ها ساخته شدند.

ctest --test-dir /tmp/opencode/cb-offline-build-stage01 --output-on-failure
# 100% tests passed, 0 tests failed out of 9 — exit 0
# شامل card_lifecycle_test

/tmp/opencode/cb-offline-build-stage01/card_lifecycle_test
# All card lifecycle tests passed — exit 0

git diff --check
# exit 0
```

#### تأییدنشده / محدودیت‌ها

- هیچ API، Repository، Schema/Migration، اتصال دیتابیس، نوشتن مالی، PAN یا تغییر مجوزدهی اضافه نشد.
- ذخیره‌سازی کارت، قیدهای پایگاه داده، هم‌زمانی و رفتار PostgreSQL در Stage 02 یا مراحل بعدی است.
- وضعیت actor/audit واریز بدون تغییر و همچنان **Implemented; not verified through the API against the main database** است.

### 18.70 Stage 01 follow-up — قرارداد شناسهٔ حساب و تغییرناپذیری اتصال — 2026-12-19

#### محدوده و مبنا

- پیگیری باریک Stage 01 روی همان working tree؛ بدون API، Repository، Schema/Migration، اتصال دیتابیس، عملیات مالی، PAN، تغییر مجوزدهی، staging/commit/push.
- کار قبلی Stage 01 (فایل‌های `src/domain/card.h`/`card.cpp`، target آفلاین و `tests/card_lifecycle_test.cpp` که در `.gitignore` قرار دارد) حفظ شد.

#### قرارداد شناسهٔ حساب داخلی (منبع)

- `database/CURRENT_SCHEMA.sql`: جدول `public.account` ستون `id bigint NOT NULL` با `ADD GENERATED BY DEFAULT AS IDENTITY (SEQUENCE ... START WITH 1, INCREMENT BY 1)` و `account_pkey PRIMARY KEY (id)`. این فقط نشان می‌دهد هویتِ دیتابیس از ۱ شروع می‌شود؛ صرفِ هویت schema مثبت‌بودن یک ارجاع درون‌حافظه‌ای را تضمین نمی‌کند.
- قاعدهٔ مثبت‌بودن از قرارداد لایهٔ برنامه می‌آید: `accountId <= 0` رد می‌شود — `src/web/accountcontroller.cpp:73` و `:106` با کد `INVALID_ACCOUNT_ID` و پیام «Account ID must be a positive integer»؛ همان گارد در `src/application/accountservice.cpp:18` و مثلاً `src/application/depositservice.cpp:173`، `src/application/withdrawalservice.cpp:138`، `src/application/transferservice.cpp:309`.
- قرارداد روشن است؛ صفر و منفی نامعتبرند. هیچ بررسی وجودِ حساب در دیتابیس انجام نشد.

#### تغییرات

- `src/domain/card.h`/`card.cpp` — `static Card::isValidAccountId(qint64)` فقط `accountId > 0` را می‌پذیرد (هم‌سبک با `isAllowedTransition` و صفت‌های `bool` دامنه). سازنده اعتبار اتصال را ثبت می‌کند و `hasValidAccountLink()` آن را گزارش می‌دهد (هم‌سبک با پرچم اعتبار در `FeeService`)؛ اتصال نامعتبر حفظ می‌شود (ساخت رد نمی‌شود). `canTransitionTo()` برای اتصال نامعتبر `false` می‌دهد و `block`/`unblock`/`cancel` فقط از همان `canTransitionTo` استفاده می‌کنند (بدون تکرار بررسی اعتبار)؛ `isAllowedTransition` فقط ماتریس وضعیت است و تغییر نکرده. کارت با اتصال نامعتبر روی همهٔ انتقال‌ها و `isEligibleForCardTransfer` fail-closed است (هم‌سبک با fail-closed پروژه).
- `src/domain/card.h` — افزودن صریح ساخت کپی/جابه‌جایی (`= default`) برای حفظ اتصال، و حذف تخصیص کپی/جابه‌جایی (`operator= = delete`) تا اتصال حساب در طول عمر کارت جایگزین نشود، از جمله هنگام تخصیص کارت دیگری با همان `cardId`. این با پیشینهٔ `= delete` در `src/infrastructure/database.h` و `src/infrastructure/unitofwork.h` هم‌راستاست.
- `tests/card_lifecycle_test.cpp` (ignored در `.gitignore`) — آزمون مثبت/صفر/منفی با `isValidAccountId` و `hasValidAccountLink`، fail-closed بودن کارت نامعتبر، آزمون رگرسیون `testInvalidLinkCannotTransition` (کارت `ACTIVE` با شناسهٔ صفر/منفی با وجود مجاز بودن ماتریس، به `BLOCKED`/`CANCELLED` نمی‌رود)، و رگرسیون زمان‌کامپایل با `static_assert` روی `std::is_copy_constructible`/`is_move_constructible` (باید true بمانند) و `is_copy_assignable`/`is_move_assignable` (باید false باشند) به‌همراه بررسی runtime حفظ اتصال در ساخت کپی.
- `docs/PROJECT_CONTEXT.md` و `docs/PROJECT_HISTORY.md` — ثبت این پیگیری.

#### دستورها و نتایج

```bash
cmake --build /home/it4850/Projects/build-CoreBanking-Desktop-Debug -j2
# Built target CoreBanking — exit 0 (card.cpp کامپایل شد)

cmake -S /home/it4850/Projects/CoreBanking -B /tmp/opencode/cb-offline-build-stage01 -DCOREBANKING_OFFLINE_TESTS=ON
cmake --build /tmp/opencode/cb-offline-build-stage01 -j2
# Built target card_lifecycle_test (و بقیهٔ targetها) — exit 0

ctest --test-dir /tmp/opencode/cb-offline-build-stage01 --output-on-failure
# 100% tests passed, 0 tests failed out of 9 — exit 0

/tmp/opencode/cb-offline-build-stage01/card_lifecycle_test
# All card lifecycle tests passed — exit 0

git diff --check
# exit 0
```

#### تأییدنشده / محدودیت‌ها

- هیچ API، Repository، Schema/Migration، اتصال دیتابیس، نوشتن مالی، PAN یا تغییر مجوزدهی اضافه نشد.
- وجودِ حساب در دیتابیس بررسی نشد؛ فقط positivity شناسه اعمال شد.
- رفتار چرخه عمر، چند کارت برای یک حساب، و وضعیت actor/audit واریز (**Implemented; not verified through the API against the main database**) بدون تغییر است.

### 18.71 Stage 02 — ذخیره‌سازی کارت (`bank_card`)؛ migration فقط‌بازبینی + repository + تست آفلاین — 2026-12-19

#### محدوده و مبنا

- فقط Stage 02 روی commit بازبینی‌شدهٔ Stage 01 (`f4b7b7c`). در ابتدا `HEAD` همان `f4b7b7c`، working tree تمیز، و `tests/card_lifecycle_test.cpp` tracked بود.
- بدون اتصال دیتابیس، بدون اعمال migration، بدون staging/commit/push، بدون Stage 03، بدون HTTP endpoint، بدون درج مالی، بدون seed.
- کار قبلی Stage 01 (`src/domain/card.h`/`card.cpp`، `tests/card_lifecycle_test.cpp`، wired در CMake) دست‌نخورده حفظ شد.

#### شناسهٔ lookup تأییدشده (تصویب صریح کاربر)

- `bank_card.card_lookup_id` از نوع `uuid NOT NULL`؛ یکتا در همهٔ ردیف‌ها از جمله کارت‌های `CANCELLED`؛ تغییرناپذیر و هرگز بازتخصیص نمی‌شود؛ `account_id` یکتا نمی‌شود.
- تولید برای issuance آینده: UUID v4 تصادفی سمت سرور با کتابخانهٔ موجود؛ مستقل از PAN، شناسهٔ حساب، شناسهٔ مشتری و ورودی درخواست. در این مرحله issuance پیاده‌سازی نشد، default دیتابیس اضافه نشد، و کارتی seed نشد؛ تست آفلاین از UUIDهای ثابت مصنوعی استفاده می‌کند.
- معنا: یک شناسهٔ lookup متعلق به CoreBanking است؛ نه PAN، نه شناسهٔ ریل خارجی، نه اعتبارنامه و نه دلیل مجوز. حساب متصل، سمت سرور از ردیف ذخیره‌شده resolve می‌شود.

#### Migration (فقط بازبینی) — `database/schema/024_bank_card.sql`

- جدول `public.bank_card`: `id bigint GENERATED ALWAYS AS IDENTITY PRIMARY KEY`؛ `card_lookup_id uuid NOT NULL`؛ `account_id bigint NOT NULL`؛ `status text NOT NULL DEFAULT 'ACTIVE'`؛ `created_at timestamptz NOT NULL DEFAULT clock_timestamp()`؛ `updated_at timestamptz NOT NULL DEFAULT clock_timestamp()`.
- قیود: `uq_bank_card_lookup_id UNIQUE (card_lookup_id)`؛ `fk_bank_card_account FOREIGN KEY (account_id) REFERENCES public.account (id) ON DELETE RESTRICT` (غیرnullable → یک حساب؛ و چون `account_id` یکتا نیست چند کارت برای یک حساب مجاز است)؛ `ck_bank_card_status CHECK (status IN ('ACTIVE','BLOCKED','CANCELLED'))`.
- `CREATE INDEX ix_bank_card_account (account_id)` برای lookup رو‌به‌جلو؛ index یکتای lookup از خود قید `UNIQUE` می‌آید و تکرار نشد.
- Trigger `trg_bank_card_guard` (BEFORE INSERT OR UPDATE OR DELETE): INSERT فقط `ACTIVE`؛ `id`/`card_lookup_id`/`account_id`/`created_at` تغییرناپذیر؛ `CANCELLED` پایانی (هر UPDATE خارج‌شونده رد می‌شود)؛ **`DELETE` ردیفی رد می‌شود** تا رکورد `CANCELLED` شناسهٔ lookup خود را نگه دارد و `card_lookup_id` با حذف+درج مجدد بازتخصیص نشود؛ فقط ماتریس Stage 01 (`ACTIVE↔BLOCKED`، `ACTIVE→CANCELLED`، `BLOCKED→CANCELLED`) مجاز. `REVOKE ALL ON TABLE public.bank_card FROM PUBLIC`.
- گارد ردیفی `DELETE` حذف فیزیکی و بازتخصیص شناسه را در سطح ردیف می‌بندد، اما `TRUNCATE` و DDL ممتاز (`DROP`/`ALTER`/`TRUNCATE`) را پوشش نمی‌دهد چون triggerهای ردیفی را دور می‌زنند؛ بنابراین نقش runtime نباید مالک جدول باشد و نباید مجوز `TRUNCATE`/`DDL` داشته باشد. این migration هیچ نقش/`GRANT` موجودی را تغییر نمی‌دهد و هیچ endpoint حذف یا مسیر cleanup اضافه نمی‌کند؛ سخت‌سازی نقش/مجوز یک گام عملیاتی جداگانه است.

#### قرارداد و هدفون‌سازی (repository/service)

- `src/application/contracts/icardrepository.h` — `ICardRepository` با `findByLookupId(const QUuid&)` و `applyStatusTransition(cardId, expected, next)`، به‌همراه نتیجه‌های `CardLookupResult` (Found/NotFound/Failed + `cardId`/`accountId`/`cardStatus`) و `CardStatusUpdateResult` (Updated/Conflict/NotFound/Failed) هم‌سبک `operationerror.h` و Result structهای contracts.
- `src/infrastructure/repository/cardrepository.h/.cpp` — پیاده‌سازی QPSQL: `findByLookupId` با `WHERE card_lookup_id = CAST(:lookup_id AS uuid)` (bind به‌صورت `QUuid::WithoutBraces`)؛ `applyStatusTransition` با `UPDATE bank_card SET status=:next_status, updated_at=clock_timestamp() WHERE id=:id AND status=:expected_status`؛ فقط `numRowsAffected == 0` وارد probe (`SELECT 1 ... WHERE id=:id`) می‌شود: `NotFound` (ردیف نیست) در برابر `Conflict` (UPDATE هیچ ردیفی را مطابقت نداد و probe کارت را یافت؛ probe وضعیت جاری را نمی‌خواند)؛ شمارش منفی/نامعلوم ⇒ `Failed` با پیام عمومی (نه Conflict/NotFound). mapping وضعیت به‌صورت `static CardRepository::statusToDatabase`/`statusFromDatabase` برای پوشش آفلاین exposed شد.
- `src/application/cardservice.h/.cpp` — `CardService` (بدون HTTP): `resolveAccount` (lookup؛ اتصال نامعتبر/غیرمثبت fail-closed → NotFound) و `changeStatus` (ابتدا lookup، سپس گیت دامنه با `Card::canTransitionTo`؛ اقدام تکراری/`CANCELLED`/اتصال نامعتبر → `NotAllowed` بدون تماس با persistence؛ سپس UPDATE شرطی با وضعیت خوانده‌شده به‌عنوان expected). `Conflict` گزارش می‌شود و وضعیت مشاهده‌شده به‌اشتباه `CANCELLED` اعلام نمی‌شود.
- `CMakeLists.txt` — `src/application/contracts/icardrepository.h`، `src/application/cardservice.h/.cpp`، `src/infrastructure/repository/cardrepository.h/.cpp` به `COREBANKING_SOURCES` و target آفلاین `card_persistence_test` اضافه شدند.

#### قرارداد هم‌زمانی (اشتراک Stage 03)

- UPDATE شرطی `WHERE id = :id AND status = :expected_status` فقط وضعیتِ جاریِ انتظاری را بررسی می‌کند و هر گذارِ میانی را تشخیص نمی‌دهد (کارت می‌تواند پیش از لحظهٔ نوشتن به همان وضعیت بازگردد). ۰ ردیف به‌معنی «وضعیتِ جاری دیگر expected نیست» است و باید re-read/re-evaluate شود، نه تکرار کورکورانهٔ همان نوشتن. گاردِ پایانی‌بودن `CANCELLED` (گیت دامنه + trigger) مستقل از این محدودیت برقرار می‌ماند.
- تفکیک ۰ ردیف: probe فقط وقتی اجرا می‌شود که `numRowsAffected` دقیقاً ۰ باشد. `CardRepository::applyStatusTransition` یک probe با `SELECT 1 FROM bank_card WHERE id = :id` اجرا می‌کند؛ وجود ردیف ⇒ `Conflict` (UPDATE شرطی هیچ ردیفی را مطابقت نداد و probe کارت را یافت؛ probe وضعیت جاری را نمی‌خواند و صرفاً وجود را تأیید می‌کند) و نبود ردیف ⇒ `NotFound`. شمارش منفی/نامعلوم ⇒ `Failed` با پیام عمومی (نه Conflict/NotFound)؛ شمارش نامعلوم ثابت نمی‌کند نوشتن انجام شده یا نه و retry خودکار انجام نمی‌شود.
- `CardService` در `Conflict` هیچ retry نمی‌کند؛ `card_persistence_test` تعداد فراخوانی `applyStatusTransition` را در حالت تعارض برابر ۱ نگه می‌دارد.
- انتقال کارت‌به‌کارت باید هر دو ردیف کارت را با ترتیب قطعی (مثلاً `id` صعودی) در همان تراکنشی که ثبت را انجام می‌دهد قفل کند تا صلاحیت از ثبت جدا نشود.
- Trigger به‌عنوان defense in depth، هر UPDATE غیرمجاز یا خارج‌شونده از `CANCELLED` را رد می‌کند.

#### دستورها و نتایج

```bash
cmake --build /home/it4850/Projects/build-CoreBanking-Desktop-Debug -j2
# Configuring/Generating done; cardservice.cpp و cardrepository.cpp کامپایل و CoreBanking لینک شد — exit 0

cmake --build /tmp/opencode/cb-offline-build-stage01 -j2
# card_persistence_test ساخته شد (به‌همراه بقیهٔ targetها) — exit 0

ctest --test-dir /tmp/opencode/cb-offline-build-stage01 --output-on-failure
# 100% tests passed, 0 tests failed out of 10 — exit 0

/tmp/opencode/cb-offline-build-stage01/card_persistence_test
# All card persistence tests passed — exit 0 (۲۸ بررسی)

git diff --check
# exit 0
```

#### تأییدنشده / محدودیت‌ها

- هیچ اتصال دیتابیس برقرار نشد و Migration 024 اعمال نشد؛ بنابراین FK، CHECK، trigger، قفل سطر، `numRowsAffected` واقعی QPSQL و رفتار شمارش منفی/نامعلوم PostgreSQL تأییدنشده‌اند (کانال تأیید Stage 07 با دیتابیس ایزوله و تأیید صریح کاربر). به‌طور خاص **رد حذف ردیفی (`DELETE`)** و **یکتایی `card_lookup_id` برای کارت‌های `CANCELLED`** و همچنین اینکه نقش runtime مجوز `TRUNCATE`/`DDL` ندارد، تأییدنشده‌اند. تست آفلاین fake-محور، شمارش ردیف و probe وجودیِ QPSQL را تأیید نمی‌کند و فقط معنای نتیجه‌ها را نزد `CardService` بررسی می‌کند.
- `database/CURRENT_SCHEMA.sql` تغییر نکرد؛ جدول `bank_card` در snapshot نیست (snapshot مستقل و پس از apply به‌روزرسانی می‌شود).
- `tests/card_persistence_test.cpp` زیر `tests/` است که در `.gitignore` قرار دارد؛ برای commit باید با `git add -f` افزوده شود (هم‌سبک `tests/card_lifecycle_test.cpp`).
- بدون HTTP endpoint، بدون issuance، بدون درج مالی، بدون seed، بدون تغییر مجوزدهی یا مسیر واریز؛ وضعیت actor/audit واریز بدون تغییر و همچنان **Implemented; not verified through the API against the main database** است.

## 19. قاعده پایانی تاریخچه

History شاهد اتفاقات گذشته است. برای هر نتیجه، محیط و محدوده آزمون مشخص شود. اگر کاربر وضعیت جدیدی از تست تأیید کرد، وضعیت خلاصه باید به‌روز شود، ولی نباید جزئیات نامشخص مانند نام دیتابیس، پاسخ HTTP یا خروجی SQL حدس زده شود.

