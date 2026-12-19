# Core Banking — Project Context

> مرجع قواعد کسب‌وکار، تصمیم‌های معماری، قراردادهای فنی و وضعیت جاری قابلیت‌های پروژه.
>
> مخزن رسمی: https://github.com/ahmadbabayi/Core-Banking
>
> Schema مرجع: `database/CURRENT_SCHEMA.sql`
>
> تاریخچه و شواهد اجرا: `docs/PROJECT_HISTORY.md`
>
> این سند باید برای فهم قواعد جاری و وضعیت فعلی پروژه کافی باشد. شرح اجراهای گذشته و خروجی‌های طولانی در History و گزارش‌های `docs/opencode-reports/` نگهداری می‌شوند.

## راهنمای سریع عامل

### وضعیت جاری — 2026-12-14

- **Stage 02 — ذخیره‌سازی کارت (`bank_card`) — 2026-12-19 (migration فقط‌بازبینی؛ repository و تست آفلاین؛ بدون API/DB/apply):** با تأیید صریح کاربر، شناسهٔ lookup تیرهٔ `bank_card.card_lookup_id` از نوع `uuid NOT NULL` تصویب شد: یکتا در همهٔ ردیف‌ها از جمله کارت‌های `CANCELLED`، تغییرناپذیر، هرگز بازتخصیص نمی‌شود، و تولیدِ آن (UUID v4) در issuance آینده توسط سرور انجام می‌شود؛ در این مرحله هیچ default دیتابیسی و هیچ seed وجود ندارد و شناسه مستقل از PAN/شناسهٔ حساب/مشتری/ورودی درخواست است. Migration بازبینی‌محور `database/schema/024_bank_card.sql` جدول `public.bank_card` را می‌سازد: `id` هویتی، `card_lookup_id uuid NOT NULL` با `uq_bank_card_lookup_id UNIQUE`، `account_id bigint NOT NULL` با `fk_bank_card_account` به `public.account(id)` (`ON DELETE RESTRICT`؛ `account_id` عمداً یکتا نیست: چند کارت برای یک حساب مجاز)، `status text NOT NULL DEFAULT 'ACTIVE'` با `ck_bank_card_status CHECK (status IN ('ACTIVE','BLOCKED','CANCELLED'))`، و `created_at`/`updated_at` از نوع `timestamptz`؛ trigger `trg_bank_card_guard` هویت/شناسه/اتصال و `created_at` را تغییرناپذیر می‌کند، `CANCELLED` را پایانی نگه می‌دارد و `DELETE` ردیفی را رد می‌کند (فقط ماتریس Stage 01 مجاز است) تا رکورد `CANCELLED` شناسهٔ lookup خود را نگه دارد و `card_lookup_id` با حذف+درج مجدد بازتخصیص نشود؛ این گارد ردیفی `TRUNCATE` و DDL ممتاز را پوشش نمی‌دهد، پس نقش runtime نباید مالک جدول باشد یا مجوز `TRUNCATE`/`DDL` داشته باشد (بدون تغییر نقش/GRANT خارج از این migration، و بدون endpoint حذف یا cleanup). بدون PAN و بدون نگاشت حسابِ ورودی درخواست؛ حساب فقط سمت سرور از ردیف ذخیره‌شده resolve می‌شود. لایهٔ persistence: قرارداد `ICardRepository` (`src/application/contracts/icardrepository.h`) با نتیجه‌های `CardLookupResult`/`CardStatusUpdateResult`، پیاده‌سازی QPSQL `CardRepository` (`findByLookupId` با `CAST(:lookup_id AS uuid)` و `applyStatusTransition` به‌صورت UPDATE شرطی `WHERE id = :id AND status = :expected_status`؛ فقط وقتی `numRowsAffected` دقیقاً ۰ است probe اجرا می‌شود و به NotFound/Conflict تفکیک می‌گردد، و شمارش منفی/نامعلوم `Failed` با پیام عمومی می‌شود)، و `CardService` (`src/application/cardservice.h/.cpp`) که ابتدا lookup و سپس گیت دامنهٔ `Card::canTransitionTo` را اعمال می‌کند تا اقدام تکراری/`CANCELLED`/اتصال نامعتبر هرگز به persistence نرسد. **قرارداد هم‌زمانی مشترک با Stage 03:** UPDATE شرطی (`WHERE id = :id AND status = :expected_status`) فقط وضعیتِ جاریِ انتظاری را بررسی می‌کند و هر گذارِ میانی را تشخیص نمی‌دهد؛ ۰ ردیف به‌معنی «وضعیتِ جاری دیگر expected نیست» است و باید re-read شود، نه تکرار کورکورانهٔ همان نوشتن. probe فقط پس از `numRowsAffected == 0` اجرا می‌شود (`SELECT 1 FROM bank_card WHERE id = :id`) و وجود ردیف را `Conflict` (UPDATE هیچ ردیفی مطابقت نداد و probe کارت را یافت؛ probe وضعیت جاری را نمی‌خواند) و نبود آن را `NotFound` گزارش می‌کند؛ شمارش منفی/نامعلوم `Failed` با پیام عمومی است نه Conflict/NotFound و بدون retry خودکار. انتقال کارت‌به‌کارت باید هر دو ردیف کارت را با ترتیب قطعی (مثلاً `id` صعودی) در همان تراکنشی که ثبت را انجام می‌دهد قفل کند؛ trigger به‌عنوان defense in depth هر UPDATE غیرمجاز/خارج‌شونده از `CANCELLED` را رد می‌کند. **تأیید:** Build برنامه در مسیر مجاز موفق؛ Build آفلاین با `COREBANKING_OFFLINE_TESTS=ON` موفق؛ هر ۱۰ آزمون CTest از جمله `card_persistence_test` جدید پاس شدند؛ `git diff --check` خروجی ۰. **تأییدنشده/خارج از دامنه:** Migration اعمال نشد و هیچ اتصال دیتابیس برقرار نشد؛ بنابراین FK، CHECK، trigger، قفل سطر، `numRowsAffected` واقعی QPSQL و رفتار شمارش منفی/نامعلوم PostgreSQL تأییدنشده‌اند (Stage 07)، و به‌طور خاص رد حذف ردیفی (`DELETE`)، یکتایی `card_lookup_id` برای کارت‌های `CANCELLED`، و نبود مجوز `TRUNCATE`/`DDL` برای نقش runtime تأییدنشده‌اند. `database/CURRENT_SCHEMA.sql` تغییر نکرد. `tests/card_persistence_test.cpp` زیر `tests/` در `.gitignore` است و برای commit باید با `git add -f` افزوده شود. بدون HTTP endpoint، بدون درج مالی، بدون seed. وضعیت actor/audit واریز بدون تغییر و همچنان **Implemented; not verified through the API against the main database** است.

- **Stage 01 — مدل دامنهٔ چرخه عمر کارت — 2026-12-16 (offline-verified؛ بدون API/DB/Migration):** `Card` در `src/domain/card.h/.cpp` اضافه شد: هر کارت در طول عمرش به یک حساب داخلی متصل است و `account_id` یکتا نیست (یک حساب می‌تواند چند کارت داشته باشد). وضعیت‌ها `ACTIVE`، `BLOCKED` و `CANCELLED` هستند و `CANCELLED` پایانی است. انتقال‌های مجاز: `ACTIVE → BLOCKED`، `ACTIVE → CANCELLED`، `BLOCKED → ACTIVE` و `BLOCKED → CANCELLED`؛ تکرار یا اقدام نامعتبر رد می‌شود و وضعیت را تغییر نمی‌دهد. فقط کارت `ACTIVE` واجد شرایط انتقال کارت‌به‌کارت است. فرض محصولی: هر کارت یک حساب، چند کارت برای یک حساب مجاز، بدون سیاست انقضا و بدون PAN در این مرحله. **پیگیری Stage 01 — 2026-12-19:** قاعدهٔ مثبت‌بودن شناسهٔ حساب داخلی از قرارداد لایهٔ برنامه می‌آید: `src/web/accountcontroller.cpp` و `src/application/accountservice.cpp` مقدار `accountId <= 0` را با `INVALID_ACCOUNT_ID` / «Account ID must be a positive integer» رد می‌کنند (در `database/CURRENT_SCHEMA.sql`، `public.account.id` یک `bigint` هویتیِ شروع‌از-۱ است، اما صرفِ هویت schema مثبت‌بودن یک ارجاع درون‌حافظه‌ای را تضمین نمی‌کند). سازندهٔ `Card` این اعتبار را ثبت می‌کند: اتصال نامعتبر حفظ می‌شود (رد نمی‌شود) ولی `hasValidAccountLink()==false` گزارش می‌شود و کارت روی همهٔ اقدام‌ها از جمله `canTransitionTo` fail-closed است (وجودِ حساب در دیتابیس بررسی نمی‌شود)؛ `isAllowedTransition` همچنان فقط ماتریس وضعیت است و تغییر نکرده. اتصال حساب حالا صریحاً در طول عمر کارت تغییرناپذیر است: ساخت کپی/جابه‌جایی `= default` (اتصال حفظ می‌شود) ولی تخصیص کپی/جابه‌جایی `= delete` شده تا اتصال جایگزین نشود، از جمله هنگام تخصیص کارت دیگری با همان `cardId`. **تأیید:** Build آفلاین با `COREBANKING_OFFLINE_TESTS=ON` موفق (و build برنامه در مسیر مجاز)؛ هر ۹ آزمون CTest از جمله `card_lifecycle_test` پاس شدند؛ `git diff --check` خروجی ۰. **تأییدنشده/خارج از دامنه:** هیچ API، Repository، Schema/Migration، اتصال دیتابیس، عملیات مالی، PAN یا تغییر مجوزدهی اضافه نشد؛ ذخیره‌سازی و رفتار PostgreSQL در Stage 02 است. وضعیت actor/audit واریز بدون تغییر و همچنان **Implemented; not verified through the API against the main database** است.

- **گزینهٔ CMake برای فعال‌سازی سادهٔ attribution توسعه‌ای `test` — 2026-12-15 (build-verified OFF/ON؛ runtime تأییدنشده):** `kEnableDevelopmentTestActorAttribution` در `src/main.cpp` دیگر hardcoded نیست و از گزینهٔ CMake با نام `COREBANKING_ENABLE_DEVELOPMENT_TEST_ACTOR_ATTRIBUTION` (پیش‌فرض `OFF`) خوانده می‌شود؛ این گزینه فقط برای هدف `CoreBanking` ماکروی `COREBANKING_ENABLE_DEVELOPMENT_TEST_ACTOR_ATTRIBUTION=1` را تعریف می‌کند. فعال‌سازی فقط از طریق پیکربندی build محلی (Qt Creator CMake یا `-D` خط فرمان) است؛ هیچ preset فعالی commit نشده و پیش‌فرض `OFF` است. با ON همان resolver موجود عامل ثابت `corebanking-development / PERSON / test` را برای واریز/برداشت/انتقال/برگشت تازه‌ساخته‌شده و فقط با شرط loopback و نبود هدر `Authorization` می‌دهد؛ با OFF resolver ساخته نمی‌شود. رفتار مجوزدهی، replay، عدم پذیرش actor از کلاینت، عدم fallback و عدم ساخت تراکنش در بازکردن حساب بدون تغییر است. **تأیید:** build هدف `CoreBanking` با OFF و ON در build مجاز `/home/it4850/Projects/build-CoreBanking-Desktop-Debug` موفق؛ مقدار مؤثر در cache و `flags.make` هر دو حالت بررسی شد (OFF: بدون ماکرو؛ ON: ماکرو فقط روی `CoreBanking.dir`)؛ ۸ آزمون آفلاین CTest پاس شدند؛ `git diff --check` خروجی ۰. **تأییدنشده:** هیچ درخواست HTTP یا اتصال DB/Keycloak انجام نشد؛ رفتار runtime و ذخیرهٔ واقعی عامل تأییدنشده‌اند. وضعیت actor/audit واریز همچنان **Implemented; not verified through the API against the main database** است.

- **ثبت توسعه‌ای عامل `test` روی همهٔ تراکنش‌های مالی جدید — 2026-12-15 (offline-verified؛ unwired/حالت OFF؛ HTTP/DB اجرا نشده):** یک مسیر attribution جدا از authorization اضافه شد تا عامل ثابت سمت‌سرور `corebanking-development / PERSON / test` روی همهٔ تراکنش‌های مالیِ تازه‌ساخته‌شده ثبت شود: واریز، برداشت، انتقال و برگشت. `HttpServer` حالا یک resolver اختیاری می‌گیرد و فقط برای مسیرهای ایجاد تراکنش (`POST /api/v1/deposits`، `/withdrawals`، `/transfers` و `/transactions/{id}/reversals`) و فقط در حالت فعال، `HttpBoundary::resolveFinancialIdentity` را صدا می‌زند؛ حالت OFF (resolver تهی) مسیر legacy را دقیقاً حفظ می‌کند. `DepositIdentityGate` با `FinancialIdentityGate` جایگزین شد. زنجیرهٔ `HttpRouter::route` → کنترلرها → سرویس‌ها یک پارامتر جداگانهٔ `attribution` گرفت که از پارامتر `actor` مجوزدهی جداست. **اصل طراحی:** attribution مجوز نیست؛ `DepositService` مسیر `actor` را با همان قرارداد fail-closed حفظ می‌کند ولی مسیر attribution را بدون مشورت با decider و بدون تغییر نتیجهٔ عملیات ذخیره می‌کند (حتی وقتی decider وجود ندارد یا Denied می‌دهد). برداشت و برگشت عامل را با `createInitiatedWithActor` می‌نویسند؛ انتقال که قبلاً INSERT خام داشت به `ITransactionRepository` منتقل شد و همان مسیر actor-bearing را استفاده می‌کند؛ بازکردن حساب هیچ تراکنش مالی نمی‌سازد و صریحاً بدون attribution می‌ماند. هیچ عامل از هدر/بدنهٔ درخواست خوانده نمی‌شود، هیچ fallback به `test` هنگام نبود/شکست احراز هویت واقعی وجود ندارد، و replay فقط در مسیر authorization قاعدهٔ تطابق عامل را دارد (attribution رفتار idempotency قدیمی را حفظ می‌کند). `main.cpp` سوئیچ `kEnableDevelopmentTestActorAttribution = false` (OFF پیش‌فرض) دارد. **تأیید:** Build برنامه در build مجاز موفق؛ ۸ آزمون آفلاین CTest پاس شدند (۵ آزمون قبلی + `transfer_actor_attribution_test` + `withdrawal_orchestration_test` + `reversal_withdrawal_orchestration_test`)؛ `git diff --check` خروجی ۰. **تأییدنشده:** هیچ درخواست HTTP یا نوشتن/خواندن DB انجام نشد؛ رفتار PostgreSQL، اتمیک‌بودن، و ذخیرهٔ واقعی ستون‌های عامل در main database تأییدنشده‌اند. وضعیت actor/audit واریز همچنان **Implemented; not verified through the API against the main database** است.

- **قرارداد توکن Keycloak برای تولید — فقط مستندسازی، بدون wiring (2026-12-15؛ سازگاری توکن واقعی تأییدنشده):** قرارداد پیشنهادی تولید در بخش 18.6 ثبت شد: pin کردن دقیق `iss` مطابق discovery، دریافت کلید فقط از `jwks_uri` مورد اعتماد با cache/refresh/rotation و fail-closed، audience `corebanking-api` برای resource و `azp=corebanking-web` برای sign-in client، بررسی `iss`/`aud`/`azp`/`sub`/`exp`/`nbf`/`iat`، سیاست فقط کاربر انسانی (رد service account و token exchange)، و چرخهٔ `(iss, sub)` برای binding 023. **اصلاح:** اعتبارسنج اکنون پس از تأیید امضا، `typ` را از payload امضاشده می‌خواند و دقیقاً `Bearer` می‌خواهد؛ JOSE header `typ` دیگر شرط نیست و به‌عنوان شاهد نوع توکن استفاده نمی‌شود. fixtureها به شکل Keycloak (header `typ=JWT` یا بدون آن، payload `typ=Bearer`) به‌روزرسانی و آزمون‌های regression اضافه شدند. Build آفلاین و هر پنج آزمون CTest پاس شدند. تا بررسی کنترل‌شدهٔ realm واقعی، سازگاری Keycloak تأییدنشده است؛ هیچ HTTP/DB/Keycloak/JWKS تغییر نکرد.

- **اعتبارسنج مستقل access token (JWT) + شبیه‌ساز offline صادرکننده — 2026-12-15 (offline-verified؛ unwired؛ Keycloak واقعی و acceptance واریز تأییدنشده):** `AccessTokenValidator` در `src/application/accesstokenvalidator.h/.cpp` با قرارداد `AccessControl::IAccessTokenValidator` و `ValidatedAccessToken{issuer, subject}` اضافه شد و هیچ مسیر HTTP، actor resolution، `DepositService`، `main.cpp` یا flow واریز تغییر نکرد. فقط `RS256` پذیرفته می‌شود؛ کلید عمومی RSA از map صریح `kid -> PEM` انتخاب می‌شود و هیچ JWKS/URL/issuer metadata از توکن خوانده یا fetch نمی‌شود. `iss` باید دقیقاً برابر issuer پیکربندی‌شده باشد؛ `aud` به‌صورت string یا array و شامل audience پیکربندی‌شده؛ `azp` دقیقاً برابر sign-in client؛ `sub` رشتهٔ غیرblank؛ `exp` عددی و معتبر؛ `nbf` و `iat` در صورت وجود بررسی می‌شوند. JOSE header `typ` باید `Bearer` باشد؛ این با نشانگر payload `typ=Bearer` در Keycloak یکی نیست (Keycloak نشانگر access token را در payload می‌گذارد) و `typ=ID` به‌عنوان ID token رد می‌شود. زمان با clock تزریق‌پذیر یا `validateAt(token, nowUtc)` قابل تعیین است. خروجی فقط زوج معتبر `(iss, sub)` یا خطای validation است؛ هیچ PERSON status، binding 023، ownership یا مجوز واریز استنتاج نمی‌شود و هیچ token/credential/Authorization header لاگ نمی‌شود. قرارداد تست از audience `corebanking-api` و sign-in client `corebanking-web` استفاده می‌کند؛ هیچ issuer یا trust configuration تولیدی اضافه نشده است. **تأیید:** Build برنامه موفق؛ در build آفلاین `/tmp/opencode/cb-offline-build-token` هر پنج آزمون CTest پاس شدند (چهار آزمون موجود + `access_token_validator_test`). `CMakeLists.txt` اکنون `OpenSSL::Crypto` را برای build برنامه و کتابخانهٔ آفلاین لینک می‌کند. تست جدید کلیدهای RSA را در حافظه می‌سازد و fixtureها را در همان process امضا می‌کند؛ بدون server/network/key فایل/دیتابیس. پوشش: توکن معتبر، امضای نامعتبر، kid ناشناخته، issuer/audience/client اشتباه، منقضی و not-yet-valid، claimهای بدشکل، رد ID token، مرزهای زمانی exp/nbf/iat و نادیده‌گرفتن `jku`. این نتیجه فقط اعتبارسنجی offline است و سازگاری واقعی با Keycloak، provisioning/rotation کلید، wiring مرز HTTP و acceptance واریز را تأیید نمی‌کند. وضعیت مرحلهٔ actor/audit واریز همچنان **Implemented; not verified through the API against the main database** است.

- **بستن مرحلهٔ actor/audit واریز و مرحلهٔ بعد — 2026-12-14:** وضعیت closeout: **Implemented; not verified through the API against the main database.** Baseline `a7301c4`؛ clean checkout هر چهار آزمون آفلاین را پاس کرد، اما predicateهای SQL روی PostgreSQL و رفتار واقعی API تأیید نشدند. Migration 023 tracked و طبق گزارش قبلاً اعمال شده است (دوباره اجرا/اعتبارسنجی نشد). آداپتور مالکیت همچنان unwired است و سرور فعلی مسیر legacy واریز را دارد: resolver هویت واقعی و authorization decider wired نیستند و APIهای موجود actor ذخیره‌شده، رویداد audit موفق و ماندهٔ حساب را برای acceptance expose نمی‌کنند. **مرحلهٔ بعد — دامنه:** فقط واریز توسط مالک حساب؛ مجوز اپراتور، admin UI و تغییر endpointهای نامرتبط خارج از دامنه‌اند. **تصمیم اول:** انتخاب منبع هویت مورد اعتماد و تعریف نحوهٔ اعتبارسنجی assertion آن توسط Core؛ هنوز upstream authentication وجود ندارد. شناسهٔ پایدار و غیرقابل‌تخصیص‌مجدد شخص الزامی است؛ `customer_id` ارسالی در request یا هدر تأییدنشده قابل اتکا نیست. **مجوز:** resolve کردن principal احرازشده از طریق binding فعال Migration 023 به customer فعال و بررسی جداگانهٔ مالکیت از `account_owner`. پیش از فعال‌سازی باید مشخص شود چه کسی bindingها را تأیید/لغو می‌کند، بازهٔ اعتبار ownership چگونه تفسیر می‌شود، و revocation هم‌زمان نسبت به نوشتن واریز چگونه مدیریت می‌شود. پس از فعال‌سازی enforcement، درخواست unauthenticated/unauthorized نباید به legacy fallback کند. **Acceptance:** فقط main database از طریق API، با حساب و مبلغ واقعیِ صریحاً تأییدشده. پیش از اجرا، readback مجاز API برای actor ذخیره‌شده، رویداد audit موفق و اثر مالی تعریف شود. سپس یک واریز مجاز، replay idempotent یکسان بدون audit event یا اثر مالی تکراری، و رد درخواست غیرمجاز بدون هیچ نوشتن تأیید شود. استفاده از synthetic data، test database، direct SQL یا development test actor در این acceptance ممنوع است. در این مرحله هیچ implementation/wiring انجام نشد.

- **آداپتور خواندنی مالکیت حساب واریز — 2026-12-14 (فقط offline/fake؛ SQL اجرا نشده):** `AccountOwnershipFactsRepository` در `src/infrastructure/repository/accountownershipfactsrepository.h/.cpp` قرارداد موجود `AccessControl::IAccountOwnershipFacts` را پیاده می‌کند و هیچ interface عمومی را تغییر نمی‌دهد. فقط `PrincipalRef` مورد اعتماد را می‌پذیرد؛ برای `SERVICE` بدون کوئری `DoesNotOwn` می‌دهد. برای `PERSON` یک statement پارامتری `SELECT EXISTS` روی `api_principal` + `api_principal_customer_binding` + `customer` + `account_owner` اجرا می‌کند و فقط وقتی `Owns` می‌دهد که triple دقیق با principal فعال PERSON، binding فعال، customer فعال و account_owner فعالِ در بازهٔ `CURRENT_DATE` مطابق باشد. نبود ردیف/خطای کوئری/نتیجهٔ NULL → `DoesNotOwn`/`Unavailable` و هرگز `Owns` نمی‌شود. آداپتور به `main.cpp`، HTTP، `DepositService` یا مسیر واریز وصل نشده؛ cache و قاعدهٔ جدید ندارد و legacy/test actor/PATCH Province تغییر نکرده‌اند. **تأیید:** Build برنامه موفق؛ `account_ownership_facts_test` همراه سه آزمون آفلاین موجود پاس شد. تست‌ها فقط short-circuit مربوط به SERVICE، نگاشت خطای lookup به `Unavailable` و رفتار fail-closed decider با factهای شبیه‌سازی‌شده را تأیید می‌کنند؛ predicateهای SQL (status/date/join) روی PostgreSQL اجرا نشده‌اند. **شکاف:** مجوز در `DepositService` پیش از `unitOfWork->begin()` اجرا می‌شود و آداپتور connection مستقل دارد؛ بررسی مالکیت در همان تراکنش واریز نیست و تغییر آن نیازمند تصمیم/تغییر مرز تراکنش در مرحلهٔ بعد است.

- **حالت هویت آزمایشی opt-in در مرز HTTP واریز + قاعدهٔ مجوز واریز — 2026-12-08 (fake-verified؛ حالت OFF و تأییدنشده در اجرای واقعی):** `HttpServer` اکنون یک `HttpBoundary::IActorContextResolver*` اختیاری می‌گیرد (پیش‌فرض `nullptr` = حالت OFF). فقط برای `POST /api/v1/deposits` و فقط وقتی resolver داده شده باشد، `RequestIdentityFacts` از آدرس peer سوکت پذیرفته‌شده و «حضور» هدر `Authorization` ساخته می‌شود؛ مقدار هدر خوانده/ثبت نمی‌شود و صرفاً حضورش (حتی خالی) هویت آزمایشی را غیرفعال می‌کند. `HttpBoundary::resolveDepositIdentity` در صورت نبود هویت قابل‌اعتماد، پیش از Router (و بنابراین پیش از هر UnitOfWork) با `401 IDENTITY_REQUIRED` رد می‌کند و به مسیر legacy fallback نمی‌کند. حالت OFF (resolver تهی) رفتار فعلی را حفظ می‌کند: `std::nullopt` و مسیر legacy. سایر مسیرها تغییر نکرده‌اند. `TestActorContextResolver` بازاستفاده می‌شود: فقط peer واقعی loopback (IPv4/IPv6/mapped) و نبود کامل هدر `Authorization`، عامل ثابت `corebanking-development / PERSON / test` با شناسهٔ هم‌بستگی سمت‌سرور؛ شناسهٔ عامل هرگز از بدنه/هدر خوانده نمی‌شود. این حالت فقط برای توسعهٔ محلی مستقیم است و ترافیک پشت proxy را پوشش نمی‌دهد (peer یک proxy محلی می‌تواند loopback دیده شود). **قاعدهٔ مجوز:** `DepositAuthorizationDecider` روی دو پورت `IAccountOwnershipFacts` و `IOperatorScopeFacts` اعمال می‌شود: مشتری به حسابی که مالک آن است و اپراتور بانک به حسابی در محدودهٔ تخصیص‌یافته مجاز است؛ هیچ allow-all یا استثنای ویژهٔ `test` وجود ندارد و نقش از درخواست خوانده نمی‌شود. اگر هیچ‌کدام اجازه ندهند و یک منبع fact در دسترس نباشد → `Unavailable` (fail-closed)؛ در غیر این صورت `Denied`. `DepositService` اکنون `Unavailable` را به `AUTHORIZATION_UNAVAILABLE` و `Denied` را به `AUTHORIZATION_DENIED` نگاشت می‌کند (هر دو بدون ساخت UnitOfWork). **wiring واقعی:** `main.cpp` هیچ resolver (حالت OFF) و هیچ decider (fail-closed) تزریق نمی‌کند؛ هیچ منبع معتبر ownership/scope یا seed principal اضافه نشده و Schema تغییر نکرده است. `PATCH Province` غیرفعال است. **تأیید:** Build برنامه موفق؛ آزمون‌های آفلاین opt-in (deposit orchestration شامل تست‌های gate/decider، resolver، statement HTTP-500) پاس شدند؛ fakeهای withdrawal/reversal نیز کامپایل و اجرا شدند و پاس شدند؛ `git diff --check` خروجی ۰. این نتایج فقط fake هستند؛ اتمیک‌بودن واقعی PostgreSQL و مجوز مؤثر نویسندهٔ `audit_event` هنوز تأیید نشده و حالت هویت آزمایشی روی هیچ سیستم در حال اجرا فعال نشده است.

- **ثبت اتمیک عامل واقعهٔ حسابرسی واریز — 2026-12-08 (fake-verified؛ PostgreSQL و مجوز نویسنده تأییدنشده):** مسیر actor-bearing واریز اکنون مجوز صریح و ثبت اتمیک دارد. `DepositService` یک `IAuthorizationDecider*` اختیاری می‌گیرد (پیش‌فرض `nullptr`). اگر `ActorContext` حاضر باشد، پیش از هر idempotency lookup یا کار مالی یک تصمیم `Allowed` الزامی است؛ نبود decider → `AUTHORIZATION_UNAVAILABLE` و هر تصمیم غیر-`Allowed` → `AUTHORIZATION_DENIED`، هر دو بدون ادامه و بدون fallback به مسیر legacy. برای واریز جدید، `createInitiatedWithActor` سه ستون `actor_identity_namespace`/`actor_kind`/`actor_id` را در همان INSERT تراکنش می‌نویسد؛ `TransactionLookupResult` و `ExistingTransactionResult` عامل ذخیره‌شده را حمل می‌کنند و `findByIdempotencyKeyForUpdate` ستون‌های عامل را می‌خواند. پس از `complete()` و پیش از `commit`، دقیقاً یک رویداد `SUCCEEDED` از طریق `UnitOfWork::audits()` روی همان connection/transaction درج می‌شود؛ شکست درج → rollback معمول، بدون commit و با `AUDIT_APPEND_FAILED`. `AuditEventRepository` واریز را به `action=DEPOSIT`، `resource_type=TRANSACTION`، `resource_id=transactionId` و `changes` شامل `accountId`/`transactionId`/`journalId` نگاشت می‌کند. **Replay:** replay هم‌عاملِ Completed نتیجهٔ ذخیره‌شده را بدون نوشتن مالی/actor جدید و بدون رویداد موفقیت دوم برمی‌گرداند؛ عامل متفاوت یا غایب در ردیف ذخیره‌شده با مقایسهٔ کامل `PrincipalRef` (نه فقط id) رد می‌شود: rollback + `IDEMPOTENCY_ACTOR_MISMATCH` (Rejected). مسیر legacy با `std::nullopt` بدون تغییر است (بدون مقایسهٔ عامل، بدون مجوز، بدون audit). `HttpServer` همچنان `std::nullopt` می‌فرستد؛ resolver/Bearer/Gateway/آداپتور `test` متصل نشده، `main.cpp` تغییر نکرده و `PATCH Province` غیرفعال است. **تأیید:** Build برنامه موفق؛ آزمون‌های آفلاین opt-in (deposit orchestration شامل ۷ بررسی جدید و statement HTTP-500) پاس شدند؛ fakeهای withdrawal/reversal نیز کامپایل و اجرا شدند و پاس شدند. این نتایج فقط fake هستند: اتمیک‌بودن واقعی PostgreSQL، رفتار QPSQL و مجوز مؤثر `INSERT` نقش نویسندهٔ `audit_event` هنوز تأیید نشده و فعال‌سازی تولید مسدود است. `CMakeLists.txt` گزینهٔ `COREBANKING_OFFLINE_TESTS` (پیش‌فرض OFF) اضافه کرد و target پیش‌فرض بدون تغییر ماند.

- **لوله‌کشی داخلی `ActorContext` در مسیر واریز — 2026-12-08 (فقط plumbing؛ با مرحلهٔ ثبت اتمیک جایگزین شد):** یک پارامتر صریح اختیاری `const std::optional<AccessControl::ActorContext>&` در زنجیرهٔ `HttpRouter::route` → `DepositController::deposit` → `DepositService::deposit` اضافه شد. `HttpServer` صریحاً `std::nullopt` می‌فرستد و هیچ هدر `Authorization` را parse نمی‌کند، هیچ resolver/authorization را صدا نمی‌زند و هیچ actor ID را از body/query/header نمی‌پذیرد. Router این آرگومان را فقط به شاخهٔ deposit پاس می‌دهد؛ سایر endpointها و رفتارشان تغییر نکرده‌اند. `DepositService` در آن مرحله مقدار را فقط می‌پذیرفت (`(void)actor`)؛ این رفتار در مرحلهٔ ثبت اتمیک 2026-12-08 جایگزین شد. پاسخ‌ها، نوشتن‌های مالی، مرزهای تراکنش و replay بدون تغییرند؛ هیچ نوشتن actor/audit به دیتابیس اضافه نشده است. `main.cpp`، آداپتور `test`، Bearer و Gateway متصل نشده‌اند و `PATCH Province` همچنان غیرفعال است. **این plumbing فقط است: وجود context به‌معنای مجوز نیست و نبود آن قاعده‌ای برای مسیرهای محافظت‌شدهٔ آینده نیست.** آزمون پیشنهادی (forward کردن context غایب و یک context ساختگی بدون دیتابیس زنده) هنوز اضافه یا اجرا نشده است.

- **حذف لاگ دادهٔ خام HTTP در مرز سرور — 2026-12-08 (آزمون اجرا نشده):** در `src/web/httpserver.cpp` ثبت هدر کامل درخواست، request line، `target`، `path`، `query`، بدنهٔ درخواست، بدنهٔ پاسخ، و همچنین `method` و `httpVersion` استخراج‌شده از request line حذف شد؛ متغیر `httpVersion` که دیگر استفاده‌ای نداشت حذف شد و `method` فقط برای routing استخراج می‌شود. در `src/web/httprouter.cpp` بلوک لاگ `method/path/query` و include بی‌استفادهٔ `QDebug` حذف شد. فقط فرادادهٔ غیرحساس باقی مانده است: وضعیت پاسخ، تعداد بایت پاسخ نوشته‌شده، تعداد بایت دریافتی، اندازهٔ بدنهٔ انتظاری/دریافتی، خطای socket descriptor و اتصال peer. پالایش موردی `Authorization` انجام نشد؛ کل دادهٔ خام در این دو مرز حذف شد. parser، ساخت پاسخ، مسیرها، wiring، `main.cpp` و `CMakeLists.txt` تغییر نکردند و رفتار API ثابت است. این مرحله «پاک‌سازی همهٔ لاگ‌های پروژه» نیست؛ لاگ‌های Controllerها (مثلاً `customercontroller.cpp`) خارج از دامنه‌اند. اسکریپت آزمون رگرسیون ایزوله `tools/http_log_regression_test.sh` اضافه شد (در `.gitignore` نیست؛ `tests/` ignored است) اما **اجرا نشده** و Build نیز در این مرحله اجرا نشده است. اسکریپت سرور/دیتابیس را شروع نمی‌کند، دایرکتوری موقت را زیر `${TMPDIR:-/tmp}` می‌سازد و با trap پاک می‌کند، و فقط به `--base-url` و فایل لاگ موجود نیاز دارد. پیش‌شرط آن یک لاگ اختصاصی از همان نمونهٔ سرور ایزوله و بدون ترافیک هم‌زمان است؛ شمارش رویدادها می‌تواند لاگ خالی/کهنه/جایگزین‌شده/نامرتبط یا ترافیک اضافی را آشکار کند اما ثابت نمی‌کند رویدادها از کدام سرور آمده‌اند و استفاده از لاگ مشترک را ایمن نمی‌کند. پاسخ کنترل باید `404` با ساختار واقعی `ApiResponse` و کد `ROUTE_NOT_FOUND` باشد. اسکریپت جایگزینی فایل (تغییر device/inode) و کوچک‌شدن آن را رد می‌کند و در بخش افزوده‌شده دقیقاً چهار رویداد `HTTP response status:` و دقیقاً چهار رویداد `"404 Not Found"` می‌خواهد (رویداد اضافی = ترافیک هم‌زمان/نامرتبط). پوشش request line **محدود** و جداگانه گزارش می‌شود: جست‌وجوی request line شناخته‌شدهٔ probe حتی با پیشوند/کوتیشن لاگر، و جدا از آن نبود برچسب‌های حذف‌شده (شامل `HTTP method:`/`HTTP version:`/`HTTP request line:`)؛ نشانگرهای هدر/query/بدنه به‌تنهایی این را اثبات نمی‌کنند و پاس‌شدن این بررسی‌ها همهٔ راه‌های ممکن ثبت method/version را رد نمی‌کند.

- **آداپتور هویت آزمایشی `test` — مرحلهٔ اول، غیرفعال و متصل‌نشده (2026-12-07):** قرارداد مرز HTTP `HttpBoundary::IActorContextResolver` با `RequestIdentityFacts` (آدرس peer از سوکت + حضور صریح هدر `Authorization`) و نتیجهٔ صریح `Resolved`/`NoIdentity` اضافه شد؛ resolve کردن هویت به‌خودی‌خود مجوز اجرای عملیات نیست و همچنان به `IAuthorizationDecider` نیاز دارد. `TestActorContextResolver` فقط با فعال‌سازی صریح در سازنده، برای peer واقعی loopback (IPv4، IPv6 و IPv4-mapped) و در نبود هدر `Authorization`، عامل ثابت `corebanking-development / PERSON / test` را بدون سرویس واسطه برمی‌گرداند؛ شناسهٔ هم‌بستگی سمت سرور با UUID ساخته می‌شود و شناسهٔ عامل از بدنه یا هدر دلخواه درخواست خوانده نمی‌شود. هدر `Authorization` حاضر (حتی خالی) یا peer غیرمحلی/ناشناخته → `NoIdentity`؛ بنابراین آداپتور fallback احراز هویت ناموفق نیست. آداپتور به `main`/Router یا هیچ عملیات مالی متصل نشده و در wiring برنامه غیرفعال است. تست مستقل ۱۵ بررسی (حالت غیرفعال، loopback IPv4/IPv6/محدودهٔ 127/8/mapped، peer غیرمحلی و null، هدر حاضر/خالی/جعلی، هویت ثابت، تولید مستقل شناسهٔ هم‌بستگی) کامپایل و اجرا شد و پاس شد. احراز هویت واقعی، ثبت عامل در مسیر واریز، ثبت اتمیک رویداد حسابرسی و آزمون replay/rollback کار مرحلهٔ بعد هستند. `PATCH Province` همچنان غیرفعال است.

- **Migrationهای 020 و 021 — عامل تراکنش و رویداد حسابرسی (2026-12-06):** دو Migration `database/schema/020_transaction_actor.sql` و `database/schema/021_audit_event.sql` روی دیتابیس توسعهٔ محلی `corebanking` با `COMMIT` موفق اعمال شدند. Migration 020 سه ستون `actor_identity_namespace`، `actor_kind` و `actor_id` را به `public."transaction"` اضافه می‌کند؛ هر سه nullable هستند و داده‌های تاریخی backfill نشده‌اند (NULL می‌مانند). دو قید `transaction_actor_all_or_none_chk` (یا هر سه NULL یا هر سه غیرNULL) و `transaction_actor_values_chk` (غیرفضای‌سفید و `actor_kind IN ('PERSON','SERVICE')`) اعمال شدند. Migration 021 جدول `public.audit_event`، Sequence هویت `audit_event_id_seq`، کلید اصلی `audit_event_pkey` و ایندکس `audit_event_resource_history_idx` روی `(resource_type, resource_id, occurred_at, id)` را می‌سازد. **تأیید وضعیت دیتابیس:** وجود سه ستون nullable عامل، جدول `public.audit_event` و ایندکس `audit_event_resource_history_idx` با پرس‌وجوهای فقط‌خواندنی پس از اجرای Migrationها تأیید شد. **تطبیق snapshot:** `database/CURRENT_SCHEMA.sql` جداگانه با تعریف Migrationها تطبیق داده شد؛ این تطبیق فقط هم‌خوانی متن snapshot با تعریف Migrationهاست و تأیید مالکیت یا مجوزها نیست. مالک `audit_event` نقش `corebanking` است؛ در مجوزهای مستقیم جدول، `corebanking_reader` فقط `SELECT` دارد. **مورد باز:** `REVOKE` دسترسی از `PUBLIC` دسترسی نقش مالک `corebanking` را به `INSERT` محدود نمی‌کند. پیش از فعال‌سازی نوشتن حسابرسی از برنامه، نقش اجرایی نویسنده باید غیرمالک باشد و روی `audit_event` فقط مجوز مؤثر `INSERT` داشته باشد؛ این شرط هنوز برآورده نشده است. عامل `test` هنوز به مسیر عملیات متصل نشده (فقط آداپتور غیرفعال در مرحلهٔ 2026-12-07 اضافه شده) و `PATCH Province` تا تکمیل احراز هویت، مجوز، ثبت اتمیک تغییر و رویداد حسابرسی، و آزمون rollback غیرفعال می‌ماند؛ آزمون‌های درج عامل، replay و rollback هنوز انجام نشده‌اند.

- **قرارداد هویت، مجوز و حسابرسی — مرحلهٔ اول:** `ActorContext` هویت پایدار عامل و سرویس واسطهٔ تأییدشده را منتقل می‌کند و خودش احراز هویت نمی‌کند. `IAuthorizationDecider` برای عملیات و محدودهٔ نوع‌دار، `Allowed`، `Denied` یا `Unavailable` برمی‌گرداند؛ فقط `Allowed` اجازهٔ ادامه می‌دهد. `IAuditEventRepository` فقط قرارداد درج است؛ موفقیت درج به معنی تأیید commit نیست. هیچ پیاده‌سازی تولید، اتصال به Router، تغییر Unit of Work یا تغییر Schema در این مرحله وجود ندارد. `PATCH Province` همچنان غیرفعال است. Configure و Build پروژه و کامپایل و اجرای تست Fake مستقل روی یک کپی موقتِ پچ‌شده از `951078b` موفق بودند و هر ۸ بررسی پاس شد؛ این نتیجه احراز هویت واقعی، اعمال مجوز روی API یا rollback تراکنشی را تأیید نمی‌کند و به checkout کاری نسبت داده نمی‌شود.

- **Province — تکمیل ویرایش جزئی + تفکیک خطای پیمایش (2026-12-05):** در `ProvinceRepository` پس از پایان `query.next()`، خطای معتبر `query.lastError()` از نبود واقعی رکورد تفکیک می‌شود: `findById` فقط در نبود واقعی رکورد `FindResult::NotFound` می‌دهد و خطای پیمایش `FindResult::DatabaseError` است؛ `findAll` در خطای پیمایش فهرست ناقص را `clear()` می‌کند و `ListResult::DatabaseError` می‌دهد، در حالی که فهرست خالیِ بدون خطا همچنان `Success` است. ویرایش جزئی استان در Repository (`UpdateResult` + `update(id, optional code, optional name, Province&)`)، Service (`UpdateResult` + `updateProvince`) و handler کنترلر (`updateProvince(provinceId, body)`) پیاده شد، اما **handler به Router یا تنظیمات HTTP وصل نشده است** و مسیر `PATCH` وجود ندارد. بدنه فقط یکی یا هر دو فیلد `code` و `name` را می‌پذیرد؛ بدنهٔ خالی، فیلد ناشناخته (از جمله `countryId` و `userId`) و مقدار `null`/غیررشته‌ای با `400` رد می‌شود و قواعد `trim`، غیرخالی‌بودن و سقف طول (code ≤ 20، name ≤ 100) با ایجاد استان یکسان است. Repository فقط ستون‌های ارسال‌شده را در یک `UPDATE ... RETURNING` پارامتری تغییر می‌دهد (بدون الگوی «اول بخوان، بعد هر دو ستون را بازنویسی کن»)؛ نتیجهٔ موفق `200` با اطلاعات به‌روز، شناسهٔ ناموجود `404 PROVINCE_NOT_FOUND`، کد تکراری در همان کشور `409 PROVINCE_DUPLICATE` و خطای دیتابیس `500`. قرارداد مسیرهای موجود (ایجاد/فهرست/خواندن با شناسه) تغییر نکرد. **API اصلی Province همچنان فقط ایجاد، فهرست و خواندن با شناسه را دارد؛ PATCH تا اتصال احراز هویت، کنترل مجوز و حسابرسی تراکنشی فعال نمی‌شود.** آزمون یکپارچهٔ PATCH در 2026-12-05 با سرور موقت روی loopback و PostgreSQL/QPSQL دیتابیس توسعهٔ `corebanking` موفق بود؛ PATCH فقط در کپی موقت فعال شد و در checkout اصلی غیرفعال است. آزمون ویرایش فقط `name`، فقط `code` و هر دو (`200`)، ورودی نامعتبر (`400`)، شناسهٔ ناموجود (`404 PROVINCE_NOT_FOUND`) و کد تکراری در همان کشور (`409 PROVINCE_DUPLICATE`) را پوشش داد؛ GET ماندگاری تغییر و حفظ فیلد ارسال‌نشده را در درخواست موفق و عدم تغییر رکورد هدف را در درخواست‌های ردشده تأیید کرد. داده‌های ساختگی حذف نشدند: کشور `id=2` با کد `997`، استان `id=2` با کد `PATCH-A-1205-FINAL` و استان `id=3` با کد `PATCH-B-1205`. خطای واقعی `500`، خطای پیمایش QPSQL و هم‌زمانی PATCH همچنان آزموده نشده‌اند. کد فعلی هر SQLSTATE `23505` در `UPDATE` استان را به `Conflict` نگاشت می‌کند و نام constraint را بررسی نمی‌کند (بدون تغییر منطق در این مرحله).
- **Fee Service v1 — کارمزد ثابت و اختیاری برداشت (2026-12-01):** `FeeService` در لایهٔ application اضافه شد و فقط `WithdrawalService` آن را مصرف می‌کند. ساخت صریح با `(currencyId, fixedFeeAmount, revenueLedgerAccountCode)` انجام می‌شود؛ هیچ مبلغ پیش‌فرض، شناسهٔ ثابت سرفصل، کارمزد ورودی کاربر، جدول تعرفه یا سوئیچ محیطی/endpoint جدید وجود ندارد. wiring برنامه و HTTP همچنان fee-disabled است (سازندهٔ دوآرگومانی `FeeService()` غیرفعال). مسیر fee-bearing: پس از replay (بدون repricing/بدون fee دوم)، ارز حساب با ارز پیکربندی مقایسه می‌شود (`FEE_CURRENCY_MISMATCH`) و پیکربندی نامعتبر با `FEE_CONFIGURATION_INVALID` fail-closed می‌شود. سرفصل درآمد با کد، در یک statement و با قفل `FOR SHARE` به‌ترتیب `id`، به‌صورت ACTIVE/postable/REVENUE/هم‌ارز و متمایز از سرفصل سپرده و تسویه resolve می‌شود؛ نبود آن `REVENUE_LEDGER_NOT_CONFIGURED` (Rejected) است. موجودی سپرده پس از Hold و حداقل مانده باید اصل+کارمزد را پوشش دهد و ظرفیت اضافه‌برداشت برای برداشت کارمزددار مصرف نمی‌شود. `transaction.amount` همان اصل می‌ماند؛ یک `transaction_entry` از نوع SOURCE به مبلغ واقعی بدهکار (اصل+کارمزد)، یک ردیف `transaction_fee` که `amount` آن فقط کارمزد است و به تراکنش اصلی لینک می‌شود، و Journal سه‌خطی: بدهکار سپردهٔ مشتری (اصل+کارمزد)، بستانکار تسویه (اصل)، بستانکار درآمد (کارمزد). همه در همان UnitOfWork و با همان Savepoint/قفل‌های موجود؛ بررسی ظرفیت سرفصل مشتری روی مجموع بدهکار (اصل+کارمزد) اعمال می‌شود. کوئری‌های جدید fee در چهار متد `applyWithdrawalDecrementWithFee` و `resolveWithdrawalLedgersForShare`/`createWithdrawalEntriesWithFee`/`applyWithdrawalLedgerDeltasWithFee` برای هر تکرار placeholder یک نام و یک bind مستقل دارند؛ کوئری‌های موجود بازنویسی نشدند. **وضعیت تأیید (closeout 2026-12-02):** Build برنامه (`cmake --build /home/it4850/Projects/build-CoreBanking-Desktop-Debug -j2`) و هر سه مجموعهٔ تست fake — Withdrawal (۲۵ سناریو؛ ۱۰ سناریوی fee-bearing = ۷ اصلی + ۳ جدید)، Deposit (۹ سناریو) و Reversal (۱۵ سناریو) — کامپایل و اجرا شدند و پاس شدند؛ سه سناریوی جدید fee و رگرسیون گارد `TRANSACTION_HAS_FEES` (`testWithdrawalWithFeesRejected`) نیز اجرا و پاس شدند. (گزارش قبلی «۸ سناریوی fee» را ذکر کرده بود؛ شمارش read-only فایل‌ها ۱۰ سناریوی fee نشان می‌دهد = ۷ اصلی + ۳ جدید، و همین عدد مبناست.) هیچ تغییر Schema لازم نیست: `transaction_fee` و `ledger_account.account_category='REVENUE'` از قبل موجودند و `database/CURRENT_SCHEMA.sql` در snapshot فعلی (HEAD `3424a3f`) سه جدول Migration 019 و Trigger/Constraintهای نگهبان آن‌ها را از قبل شامل می‌شود؛ مرحلهٔ Fee Service v1 Schema را تغییر نداد. مسیر fee-bearing همچنان در wiring عادی برنامه/HTTP غیرفعال است و رفتار PostgreSQL و HTTP آن تأییدنشده باقی مانده است؛ fakeها محاسبات SQL یا ردیف‌های ذخیره‌شده را نمی‌آزمایند. موارد تأیید PostgreSQL در آینده (pending): برابری دقیق (`ledger_balance - holds - minimum == principal + fee`) باید واجد شرایط باشد و یک واحد کوچک‌ترین زیر آستانه (`... == principal + fee - 0.00000001`) باید با `INSUFFICIENT_AVAILABLE_FUNDS` رد شود. تصمیم‌های باز پیش از فعال‌سازی: انتخاب ارز/مبلغ/کد سرفصل درآمد، افشای کارمزد به مشتری، و رفتار برگشت برداشت کارمزددار.
- **آماده‌سازی حساب پس‌انداز `03` روی سرفصل `20600101` — فقط از API (2026-11-29):** پس از تأیید صریح کاربر، چهار رکورد پیکربندی و یک حساب از طریق API محلی روی `corebanking` ساخته شد: سرفصل `20600101` (id=3، LIABILITY، ارز 1، ACTIVE، postable)، نوع حساب `03` (id=2، ارز 1، ACTIVE)، محصول `SAV-03-IRR` (id=2، accountTypeId=2، ارز 1، ACTIVE، effectiveFrom=2026-01-01، بدون پایان)، و نگاشت محصول→سرفصل (id=2، productId=2، ledgerAccountId=3، ارز 1، ACTIVE، effectiveFrom=2026-01-01). پیش از افتتاح، دقیقاً یک نگاشت مؤثر برای محصول 2 و نبود ردیف `ledger_account_balance` برای سرفصل 3 تأیید شد. سپس یک حساب (id=6، شمارهٔ `0300000000019`، مشتری 1، شعبه 1) با `POST /api/v1/accounts` افتتاح شد؛ شماره را API تولید کرد. تأیید read-only: پیشوند `03`، وضعیت ACTIVE، ماندهٔ صفر (`ledger_balance=0`/`available_balance=0`)، صفر Hold، نگاشت به سرفصل 3 (`20600101`)، و همچنان نبود ردیف `ledger_account_balance` برای سرفصل 3. هیچ Rule اضافه‌برداشت، درخواست مالی، SQL نوشتنی/DDL، تغییر کد یا Git انجام نشد. این نتیجه فقط «آماده‌سازی حساب» است و آزمون Savepoint مسیر رد برداشت جزو این اجرا نبود.
- **اضافه‌برداشت در Withdrawal — هستهٔ داخلی (2026-11-28):** شاخهٔ `WithinOverdraftCapacity` در `WithdrawalService::withdraw` دیگر با `OVERDRAFT_SETTLEMENT_NOT_CONFIGURED` رد نمی‌شود و برداشت تا سقف مؤثر اضافه‌برداشت مجاز است. بدهی همان ماندهٔ منفی `account_balance.ledger_balance` حساب مشتری است؛ هیچ حساب/سرفصل بدهی جدا ساخته نشد و گردش `SOURCE` و سند دوآرتیکلی روی همان سرفصل سپردهٔ مشتری (LIABILITY) حفظ شد. بررسی زیر قفل و در همان `UnitOfWork` با NUMERIC انجام می‌شود: `checkWithdrawalFunds` (که از `ledger_balance`، Hold فعال، حداقل مانده و سقف مؤثر اضافه‌برداشت استفاده می‌کند و به `available_balance` ذخیره‌شده اتکا ندارد) و سپس، پس از `lockLedgerBalanceRows`، قرارداد جدید `IJournalRepository::checkWithdrawalLedgerCapacity(customerLedgerAccountId, amount)` که در PostgreSQL بررسی می‌کند `(debit_total + amount) - credit_total <= 0` روی همان سرفصل سپرده. کل مسیر `ensureLedgerBalanceRows → lockLedgerBalanceRows → checkWithdrawalLedgerCapacity` داخل یک `SAVEPOINT` مخصوص Withdrawal (`beginWithdrawalLedgerSavepoint`/`rollbackWithdrawalLedgerSavepoint`/`releaseWithdrawalLedgerSavepoint`) اجرا می‌شود؛ اگر ماندهٔ نهایی سرفصل در دفتر کل (`debit - credit`) مثبت شود، ابتدا Savepoint به عقب برمی‌گردد (تا ردیف‌های GL احتمالیِ ساخته‌شده در همین تلاش حذف شوند) و سپس برداشت با `422 OVERDRAFT_LEDGER_ZERO_CROSSING` رد می‌شود؛ بنابراین فقط تراکنش `REJECTED` (بدون هیچ ردیف GL/ژورنال/ماندهٔ جدید) commit می‌شود. تکرار درخواست با همان کلید همچنان نتیجهٔ ذخیره‌شده را بازمی‌گرداند و درخواست هم‌زمان روی سرفصل مشترک با قفل سطر `ledger_account_balance` سریال می‌شود. هم‌زمانی قواعد مؤثر کامل تضمین نشده است: INSERT در `account_balance_rule_override` با `FOR UPDATE` ردیف حساب سریال می‌شود، اما UPDATE/DELETE همان Override و همهٔ نوشتن‌های `product_balance_rule` با این مسیر سریال نمی‌شوند (تحلیل و طرح اصلاح در History 18.46؛ نیازمند تأیید). **آزمون HTTP مالی روی `corebanking` اجرا نشد** (نیازمند تأیید جداگانه و وجود Rule اضافه‌برداشت؛ جدول‌های Rule/Override فعلاً خالی‌اند). Build موفق و چهار مجموعهٔ تست fake (Withdrawal/Deposit/Reversal/OverdraftPolicy) اجرا و پاس شدند؛ بررسی NUMERIC روی دیتابیس واقعی فقط read-only انجام شد.
- **سیاست اضافه‌برداشت فقط‌برداشت — Migration 019 + اتصال Withdrawal (2026-11-30):** سه جدول `product_overdraft_activation`/`product_overdraft_policy`/`account_overdraft_grant` در `database/schema/019_withdrawal_overdraft_policy.sql` (**اعمال‌شده روی دیتابیس توسعه و catalog-verified**) با مالکیت `corebanking` تعریف شدند؛ بدون نقش جدید، GRANT/REVOKE، `SECURITY DEFINER`، طرح اعتبارنامه، یا مسیر ادمین ثبت‌شده. ناورداها: شروع فوری (`effective_from = created_at`)، `effective_to` اصلی تغییرناپذیر (اعتبار فقط تا `LEAST(effective_to, revoked_at)` کوتاه می‌شود)، ابطال/جانشینی ترمینال، رد تاریخ‌های آینده، ویرایش سقف با همان `activation_id`، فعال‌سازی مجدد با شناسهٔ جدید و بدون احیای Grantهای قدیمی، و محدودیت EXCLUDE gist روی `tstzrange(effective_from, LEAST(effective_to, revoked_at), '[)')` (نه فقط Trigger). فقط `WithdrawalService::withdraw` سقف مؤثر = `LEAST(product_cap, valid_grant)` با fallback صفر را می‌خواند: پس از قفل حساب (`FOR UPDATE`) و گیت محصول (`FOR SHARE OF p`)، یک `decision_ts` با دقت میکروثانیه در دستور جدا گرفته می‌شود و خواندن سیاست در دستور جدا (READ COMMITTED) انجام می‌شود. همان سقف برای `checkWithdrawalFunds` و `applyWithdrawalDecrement` به‌کار می‌رود؛ Deposit/Transfer/Reversal و قواعد مشترک تغییر نکردند. مقادیر سیاست به‌صورت رشتهٔ اعشاری دقیق و NUMERIC (بدون گذر از double) منتقل می‌شوند. **وضعیت تأیید (closeout 2026-12-01):** Migration 019 روی دیتابیس توسعه اعمال و در برابر catalogها تأیید شد؛ Build برنامه و چهار مجموعهٔ تست fake پاس شدند؛ چهار harness PostgreSQL فقط کامپایل شدند و اجرا نشدند؛ HTTP/SQL نوشتنی/Git اجرا نشد. روی هر target دیگر، Migration 019 باید پیش از استقرار کد خوانندهٔ این جدول‌ها اعمال شود. `database/CURRENT_SCHEMA.sql` تغییر نکرده و سه جدول 019 را شامل نمی‌شود.
- **عملیات نوشتنی داخلی سیاست اضافه‌برداشت — سرویس داخلی بدون HTTP (2026-11-30):** `OverdraftPolicyService` روی UnitOfWork/Repository اختصاصی (`IOverdraftPolicyUnitOfWork`/`IOverdraftPolicyRepository`) هفت عملیات نوشتنی داخلی را پیاده می‌کند: `activateProduct`، `reactivateProduct`، `revokeActivation`، `editCap`، `createGrant`، `replaceGrant`، `revokeGrant`. هر عملیات یک تراکنش است. ترتیب قفل: عملیات محصول `product FOR UPDATE`؛ عملیات Grant ابتدا `account FOR UPDATE` سپس `product FOR SHARE`. یک timestamp پس از قفل‌ها گرفته و برای همهٔ نوشتن‌های همان عملیات بازاستفاده می‌شود؛ مقایسهٔ زمان‌ها در PostgreSQL و مبالغ به‌صورت `NUMERIC`/متن دقیق (بدون double). فعال‌سازی مجدد فقط برای انقضای طبیعی است: ردیف ACTIVE منقضی زیر قفل محصول بسته می‌شود **بدون تغییر `effective_to`** و سپس activation جدید با شناسهٔ جدید + سقف اولیه درج می‌شود؛ activation منقضی‌نشده جابه‌جا نمی‌شود. ویرایش سقف شناسهٔ activation را حفظ می‌کند و Grantهای قدیمی هرگز در دورهٔ activation جدید معتبر نمی‌شوند. `editCap` روی activation با وضعیت ACTIVE ولی منقضی (`effective_to <= writer_ts`، شامل تساوی) را پیش از هر supersede/insert با `OVERDRAFT_ACTIVATION_EXPIRED` رد می‌کند؛ گارد INSERT در Migration 019 نیز همین شرط را با `effective_to <= NEW.created_at` اعمال می‌کند. شکست پس از بستن/جانشینی کل عملیات را rollback می‌کند. **بدون مسیر HTTP ادمین، احراز هویت، نقش یا privilege جدید؛ هر سه جدول همچنان مالک `corebanking` هستند.** Deposit/Transfer/Reversal و قواعد مشترک تغییر نکردند. **وضعیت تأیید (closeout 2026-12-01):** Migration 019 اعمال و catalog-verified شد؛ `tests/overdraft_policy_orchestration_test.cpp` (fake) پاس شد؛ `tests/overdraft_policy_postgres_test.cpp` فقط کامپایل شد و اجرا نشد؛ HTTP/SQL نوشتنی/Git اجرا نشد.
- **آزمون‌های واقعی تکمیلی سیاست اضافه‌برداشت — آماده‌سازی، اجرانشده (closeout 2026-12-01):** چهار harness PostgreSQL و یک seed آزمون آماده شدند و هیچ‌کدام اجرا نشدند. (۱) `tests/overdraft_cap_insert_guard_postgres_test.cpp` گارد INSERT سقف را مستقل از `editCap` می‌آزماید: fixture منقضی‌ـACTIVE بدون سقف جاری، INSERT معتبر با `created_at` برابر `effective_to`، انتظار خطای دقیق «cannot set a current cap on a naturally expired activation» و SQLSTATE `P0001`، تأیید نبود ردیف سقف پس از `ROLLBACK TO SAVEPOINT` (نه فقط rollback کل تراکنش)، سپس rollback کل fixture؛ تنها اثر باقی‌مانده، پیشروی sequence هویت است که PostgreSQL آن را rollback نمی‌کند. (۲) `tests/withdrawal_overdraft_race_reverse_test.cpp` ترتیب معکوس مسابقه را با اتصال‌های جدا می‌آزماید: reader ابتدا قفل حساب و گیت محصول (`FOR SHARE OF p`) را می‌گیرد و سیاست را می‌خواند (بدون activation/policy/grant و سقف مؤثر `0`)، writer روی `product FOR UPDATE` مسدود می‌شود، coordinator با polling محدودِ `pg_locks` انتظار واقعی را مشاهده می‌کند (نه فقط sleep)، سپس reader آزاد می‌کند و writer پس از آن commit می‌کند؛ ردیف‌های activation+policy کامیت‌شده باقی می‌مانند. (۳) `tests/overdraft_policy_postgres_test.cpp` سخت‌تر شد: `--host/--port/--db/--user` و fixtureها الزامی‌اند (بدون پیش‌فرض localhost/corebanking) و Case F فقط با `--enable-case-f` اجرا می‌شود و روی `db=corebanking` صریحاً رد می‌شود. راهنمای شواهد runtime برای ترتیب Savepoint در `docs/WITHDRAWAL_SAVEPOINT_RUNTIME_EVIDENCE.md` ثبت شد؛ روی دیتابیس اصلی هیچ روش approved وجود ندارد، بنابراین ادعای ترتیب Savepoint همچنان **UNVERIFIED** است. (۴) `tests/withdrawal_overdraft_race_test.cpp` نیز آماده شد اما به‌خاطر target پیش‌فرض نوشتنی (`localhost`/`corebanking`) عمداً از commit خارج و اجرانشده باقی ماند. `database/seeds/withdrawal_overdraft_fixtures.sql` فقط چهار محصول و چهار نگاشت محصول→سرفصل می‌سازد؛ حساب، مانده، Grant یا Rule نمی‌سازد و اعمال نشد. **وضعیت نهایی:** Build برنامه و چهار مجموعهٔ تست fake پاس شدند؛ چهار harness PostgreSQL فقط کامپایل شدند و اجرا نشدند؛ seed اعمال نشد و هیچ حساب fixture افتتاح نشد؛ HTTP acceptance اجرا نشد و ترتیب واقعی Savepoint همچنان **UNVERIFIED** است؛ assertionهای وضعیت نهایی ردیف‌ها ترتیب دستورها را اثبات نمی‌کنند. `database/CURRENT_SCHEMA.sql` تغییر نکرده و سه جدول 019 را شامل نمی‌شود.

- **تراز آزمایشی خواندنی (Trial Balance) — هستهٔ داخلی + مسیر HTTP (2026-11-25):** `TrialBalanceService::queryTrialBalance(currencyId, from, to)` روی قرارداد خواندنی مستقل `ITrialBalanceRepository` و پیاده‌سازی QPSQL `TrialBalanceRepository` که مستقیم از `journal_entry JOIN journal` با `journal.status = 'POSTED'` و مبنای تاریخ `journal.posting_date` می‌خواند (نه از `ledger_account_balance`/`account_balance` و نه از GL Inquiry صفحه‌بندی‌شده). یک SELECT پارامتری واحد که guard و گزارش را در همان snapshot اجرا می‌کند (بدون query دوم که بتواند حالتی متفاوت ببیند): CTE `flags` (وجود ارز + پرچم ناسازگاری ارزِ درون‌دامنه + پرچم مبلغ NaN/±Infinity) همراه CTE گزارش که کل محاسبه را در NUMERIC PostgreSQL انجام می‌دهد — `openingNet = SUM(debit−credit)` برای `posting_date < from` از ابتدای تاریخچه (نامحدود؛ سقف ۳۶۶ روز فقط روی گردش دوره است)، گردش بدهکار/بستانکار جداگانه در بازهٔ نیمه‌باز `[from,to)` (یعنی `from` شامل و `to` خارج)، `closingNet = openingNet + periodDebit − periodCredit` و شکستن علامت هر مبلغ به ستون بدهکار/بستانکار از علامت واقعی خالص (نه `account_category`). سرفصل فقط وقتی برمی‌گردد که ماندهٔ اول یا گردش دوره غیرصفر است؛ سرفصل غیرفعال/غیرقابل‌ثبت با ثبت تاریخی به خاطر وضعیت جاری حذف نمی‌شود؛ بدون roll-up والد/فرزند و بدون فیلتر وضعیت تراکنش؛ گردش بدهکار و بستانکار برابر دلیل حذف ردیف نیست و اصل و معکوس هرکدام با جهت ثبت‌شده در تاریخ خود وارد می‌شوند. `totals` جمع همان شش ستون پس از محاسبهٔ ستون‌ها در SQL است (نه خالص‌کردن کل دفتر) و `isBalanced` با برابری NUMERIC در هر سه جفت ستون (اول دوره/گردش/پایان) به‌دست می‌آید و فقط توازن گزارش را نشان می‌دهد، نه صحت تک‌تک اسناد. هر ردیف فقط `ledgerAccountId` (رشته)، `code`، `name` و شش مبلغ (`openingDebit`/`openingCredit`/`periodDebit`/`periodCredit`/`closingDebit`/`closingCredit`، رشتهٔ NUMERIC بدون float/گردکردن/محدودکردن scale)؛ فیلدهای مشتری/حساب/تراکنش/شرح افشا نمی‌شوند. ناسازگاری ارزِ درون‌دامنه (آرتیکل POSTED با واحد پول خواسته‌شده که سرفصل خودش واحد دیگری دارد و بی‌صدا حذف می‌شد) یا مبلغ غیرمتناهیِ درون‌دامنه → شکست کل گزارش؛ ناسازگاری ارزِ خارج از این گزارش (سمت آرتیکل در واحد پول دیگری) این گزارش را از کار نمی‌اندازد. **مسیر HTTP `GET /api/v1/trial-balance?currencyId=&from=&to=` فعال شد (2026-11-25):** هر سه پارامتر الزامی و دقیقاً یک‌بار؛ `currencyId` عدد صحیح مثبت qint64؛ تاریخ سخت‌گیرانهٔ `YYYY-MM-DD` بدون زمان/منطقهٔ زمانی؛ `from < to` و بازهٔ حداکثر ۳۶۶ روز. پاسخ `ApiResponse`: 200 (ارز موجود حتی با `rows=[]`)، 400 (`MISSING_CURRENCY_ID`/`INVALID_CURRENCY_ID`/`MISSING_FROM`/`MISSING_TO`/`INVALID_PERIOD`)، 404 سرفصل ارز ناموجود (`CURRENCY_NOT_FOUND`)، 500 (`TRIAL_BALANCE_FAILED` با پیام عمومی «Internal server error»، بدون متن SQL/درایور و بدون نتیجهٔ ناقص). گزارش نامتوازن اما قابل‌محاسبه خطای فنی نیست: 200 با `isBalanced=false`. بدون صفحه‌بندی/LIMIT؛ گزارش در لحظهٔ خواندن از اسنادِ `journal` موجود محاسبه می‌شود و «snapshot» فقط read snapshotِ واحد همان SELECT است (نه snapshot تاریخیِ قفل‌شده/آرشیوشده). شواهد: Build موفق target اصلی؛ تست مستقل سرویس با fake (۷ تابع، خروجی ۰)؛ اعتبارسنجی SELECTخواندنیِ مستقل از خود SQL گزارش روی دادهٔ واقعی با `corebanking_reader` (بازهٔ کامل با بستن 1580/1580 و گردش `1935.12345678` و `isBalanced=true`، مرز half-open `from` شامل/`to` خارج، ردیف فقط-flag برای بازهٔ خالی و `currency_found=0` برای ارز ناموجود). آزمون واقعی HTTP پایان‌به‌پایان با curl روی باینری نهایی (اجرای موقت تأییدشده با اتصال عادی/نقش `corebanking`، بدون تغییر bind/پورت/فایروال؛ PID و مسیر executable فرایند پاسخ‌دهندهٔ 8080 ثبت شد): ۲۰۰ غیرخالی با دقت `5.12345678` (سند ۴) و `isBalanced=true`؛ مرز `from` شامل/`to` خارج؛ ماندهٔ منتقل‌شده 1580/1580 با گردش صفر در بازهٔ پس از آخرین ثبت؛ بازهٔ قبل از اولین ثبت `rows=[]` با جمع صفر و متوازن؛ ماتریس 400 (ناقص/تکراری/سرریز/بازهٔ نامعتبر)؛ 404 ارز مثبت ناموجود؛ و عدم پسرفت GL Inquiry و Journal Inquiry. هر شش ستون و جمع‌ها با محاسبهٔ مستقل SELECTخواندنی تطبیق شدند و هر دو سند ۷ و ۸ (هرکدام 120) وارد گردش همان روز 2026-11-21 شدند. مرحله کامل تلقی می‌شود. بدون احراز هویت/مجوز؛ مسیر روی listener موجود برنامه ثبت شده و آمادهٔ انتشار عمومی نیست. مسیر `500` واقعی، گزارش چندارزی، فیلتر غیر POSTED و گزارش نامتوازن واقعی در HTTP با دادهٔ فعلی (تک‌ارز و همهٔ سندها `POSTED`) قابل تمرین نبودند.

- **استعلام خواندنی دفتر کل (GL Inquiry) — هستهٔ داخلی + مسیر HTTP صفحه‌بندی‌شده (2026-11-25):** `LedgerInquiryService::queryEntries(...)` در لایهٔ application روی قرارداد خواندنی مستقل `ILedgerInquiryRepository` (جدای از Repositoryهای مالی) و پیاده‌سازی QPSQL `LedgerInquiryRepository`. ابتدا وجود سرفصل با یک SELECT پارامتری خوانده می‌شود (تفکیک «سرفصل ناموجود» از «سرفصل موجود با صفحهٔ خالی»)، سپس آرتیکل‌های مستقیم آن با JOIN پارامتری `journal_entry → journal`، فیلتر بر `ledger_account_id` و `journal.status = 'POSTED'` و بازهٔ نیمه‌باز `[from,to)` روی `posting_date` و ترتیب صعودی `(posting_date, id)` خوانده می‌شوند؛ بدون قفل، بدون UoW مالی و بدون فیلتر وضعیت تراکنش. صفحه‌بندی با مکان‌نمای `(postingDate, entryId)` است و صفحهٔ بعد با fetch کردن `limit+1` ردیف تشخیص داده می‌شود (ردیف اضافهٔ probe هرگز برنمی‌گردد). هر ردیف فقط `entryId`، `journalId`، `transactionId`، `sequenceNo`، `postingDate`، `valueDate`، `currencyId`، `debitAmount`، `creditAmount`؛ مبلغ‌های NUMERIC با CAST به text (بدون float/گردکردن) و شناسه‌های qint64 رشته صادر می‌شوند. `accountId`/description/جزئیات مشتری/فیلدهای داخلی افشا نمی‌شوند؛ اصل و معکوس هرکدام مستقل با جهت خودشان برمی‌گردند (ادغام/خالص‌سازی نه)؛ جمع/مانده/Trial Balance جزو این سرویس نیست. ناسازگاری ارز هر ردیف خوانده‌شده (از جمله probe) با ارز سرفصل → شکست سراسری (نه حذف بی‌صدا). **مسیر HTTP `GET /api/v1/ledger-accounts/{ledgerAccountId}/entries?from=&to=&limit=&afterPostingDate=&afterEntryId=` فعال شد (2026-11-25):** `ledgerAccountId` عدد صحیح مثبت؛ `from`/`to` هرکدام دقیقاً یک‌بار، الزامی، فرمت سخت‌گیرانهٔ `YYYY-MM-DD` (بدون زمان/منطقهٔ زمانی)، `from < to` و بازهٔ حداکثر ۳۶۶ روز؛ `limit` اختیاری (پیش‌فرض ۵۰، بازهٔ ۱..۱۰۰)؛ مکان‌نما `afterPostingDate`+`afterEntryId` هر دو یا هیچ‌کدام، تاریخ داخل بازه و entryId مثبت. پاسخ با قالب `ApiResponse`: 200 (حتی با `rows=[]` برای سرفصل موجود)، 400 ورودی نامعتبر (`INVALID_LEDGER_ACCOUNT_ID`/`MISSING_FROM`/`MISSING_TO`/`INVALID_PERIOD`/`INVALID_LIMIT`/`INVALID_CURSOR`)، 404 سرفصل ناموجود (`LEDGER_ACCOUNT_NOT_FOUND`)، 500 خطای خواندن/ناسازگاری ارز (`LEDGER_INQUIRY_FAILED` با پیام عمومی «Internal server error»، بدون متن SQL/درایور و بدون نتیجهٔ ناقص). `data` فقط `ledgerAccountId`، `currencyId`، `from`، `to`، `rows`، `nextCursor` (null یا `{afterPostingDate, afterEntryId}` که از آخرین ردیف بازگشتی ساخته می‌شود، نه از probe). شواهد: Build موفق در target اصلی؛ تست مستقل سرویس با fake Repository (۱۰ تابع، خروجی ۰)؛ آزمون واقعی HTTP با curl (۲۰۰ با دقت `5.12345678`، اصل/معکوس با جهت مخالف در سرفصل مشترک، بازهٔ خالی، مرزهای half-open، دو صفحهٔ `limit=1` بدون تکرار/پرش، 400ها و 404) و regression مسیرهای موجود ledger-account و journal و transaction. بدون احراز هویت/مجوز، فقط مصرف محلی/داخلی و نه آمادهٔ انتشار. **حد پوشش تست:** مسیر `500` واقعی، ناسازگاری ارز و فیلتر non-POSTED در HTTP با دادهٔ واقعی قابل تمرین نبودند؛ رد ناسازگاری ارز فقط در لایهٔ Service با fake آزمون شد و فیلتر `journal.status = 'POSTED'`، ترتیب، `LIMIT limit+1` و بررسی ارز روی ردیف probe فقط با بازبینی کد پوشش دارند (همهٔ سندها `POSTED` و تک‌ارزند).

- **استعلام خواندنی یک تراکنش — هستهٔ داخلی + مسیر HTTP (2026-11-24):** `TransactionQueryService::queryById(id)` روی `ITransactionRepository` با استفادهٔ مجدد از `findById` موجود (SELECT پارامتری بدون `FOR UPDATE` و بدون مسیر idempotency مالی). خروجی `TransactionQueryResult` فقط شامل فیلدهای مجاز است: `id`، `transactionNumber`، `type`، `status`، `amount`، `currencyId`، `reversesTransactionId` (فقط برای REVERSAL) و زمان‌های `initiatedAt`/`completedAt`/`createdAt`/`updatedAt`؛ `idempotency_key`، `request_fingerprint`، `result_code`/`result_message`، description/reference/channel و جزئیات حساب طرف مقابل افشا نمی‌شوند و وضعیت `REVERSED` اصل همان‌طور ثبت‌شده (نه ادغام‌شده با رکورد REVERSAL) برمی‌گردد. **مسیر HTTP `GET /api/v1/transactions/{transactionId}` فعال شد (2026-11-24):** با قالب `ApiResponse`؛ شناسهٔ عدد صحیح مثبت در بازهٔ qint64 معتبر است و صفر/منفی/غیرعددی/سرریز → `400 INVALID_TRANSACTION_ID`؛ تراکنش ناموجود → `404 TRANSACTION_NOT_FOUND`؛ خطای خواندن → `500 TRANSACTION_LOOKUP_FAILED` با پیام عمومی (بدون متن خام SQL/درایور و بدون نتیجهٔ ناقص). پاسخ ۲۰۰ فقط فیلدهای مجاز: `id`، `transactionNumber`، `type`، `status`، `amount`، `currencyId`، `reversesTransactionId` (فقط برای REVERSAL)، `initiatedAt`/`completedAt`/`createdAt`/`updatedAt`. شناسه‌های qint64 و مبلغ `amount` رشته صادر می‌شوند (بدون تبدیل به double)؛ زمان‌ها بدون منطقهٔ زمانی به شکل `yyyy-MM-ddTHH:mm:ss[.mmm]`؛ `completedAt` نامعتبر JSON `null`. مسیر موجود `POST /api/v1/transactions/{id}/reversals` دست‌نخورده ماند. بدون احراز هویت/مجوز؛ فقط مصرف محلی/داخلی است و آمادهٔ انتشار عمومی نیست. سه شاهد جداگانه: (۱) Build برنامهٔ اصلی موفق؛ `transactionqueryservice.{h,cpp}` در target اصلی ثبت، کامپایل و لینک شد (تأیید با object فایل و نماد `queryById` در باینری) و بازتولید خودکار CMake فقط برای همین ثبت و طبق مجوز انجام شد؛ (۲) تست مستقل سرویس با fake Repository واقعاً لینک/اجرا شد (هر ۶ سناریو، خروجی ۰)؛ (۳) شواهد `SELECT` read-only با `corebanking_reader` روی تراکنش عادی/اصل REVERSED/رکورد REVERSAL تطبیق شد. دفتر کل و تراز آزمایشی همچنان خارج از دامنه و شروع‌نشده‌اند.
- **صورتحساب خواندنی یک حساب — هسته + مسیر HTTP (2026-11-23):** `AccountStatementService::query(accountId, from, to)` در لایهٔ application؛ بازهٔ نیمه‌باز `[from,to)` روی `completed_at`. خروجی = «گردش خواندنی»: `totalCredits`/`totalDebits` و ردیف‌های مرتب‌شده بر اساس زمان و شناسه، با `openingBalance`/`closingBalance` صریحاً `unavailable` (جعل نمی‌شود) و بدون `balanceAfter` (چون ماندهٔ تاریخی قابل بازسازی نیست؛ `account_balance` فقط ماندهٔ جاری است). هر ردیف فقط فیلدهای مجاز را دارد (transactionId، transactionNumber، transactionType، status، amount، currencyId، occurredAt، direction). **اثبات direction از کد:** `DESTINATION`=ورود وجه/CREDIT و `SOURCE`=خروج وجه/DEBIT (Deposit، Withdrawal، Transfer و Reversal). فقط وضعیت‌های دارای اثر مالی ثبت‌شده وارد می‌شوند: `COMPLETED` و اصل `REVERSED` (که پیش از برگشت کامل‌شده بود و `completed_at` خود را حفظ می‌کند)؛ `INITIATED/PROCESSING/FAILED/REJECTED/CANCELLED` (بدون اثر ثبت‌شده) و `FEE` کنار می‌روند؛ `REVERSAL` و اصل `REVERSED` به‌عنوان دو ردیف مستقل هرکدام دقیقاً یک‌بار با زمان تکمیل خودشان شمرده می‌شوند (نه حذف اصل، نه ادغام/خالص‌کردن). خواندن با JOIN پارامتری `transaction_entry`→`transaction` بدون `FOR UPDATE` و بدون مسیر idempotency/قفل؛ چندارزی ناسازگار با `CURRENCY_MISMATCH` صریح رد می‌شود. `idempotency_key`/fingerprint/`result_code`/description/جزئیات طرف مقابل افشا نمی‌شود. **HTTP فعال شد (2026-11-23):** `GET /api/v1/accounts/{accountId}/statement?from=...&to=...` — `accountId` عدد صحیح مثبت؛ `from`/`to` هرکدام دقیقاً یک‌بار و الزامی با فرمت `YYYY-MM-DDTHH:mm:ss` (میلی‌ثانیهٔ اختیاری، بدون offset/Z؛ چون `completed_at` بدون timezone است). بازهٔ نیمه‌باز `[from,to)` و `from < to`. پاسخ با قالب `ApiResponse`: 200 برای حساب موجود (حتی با `rows` خالی)، 400 ورودی نامعتبر (`INVALID_ACCOUNT_ID`/`MISSING_FROM`/`MISSING_TO`/`INVALID_PERIOD`)، 404 حساب ناموجود (`ACCOUNT_NOT_FOUND`)، 500 خطای Repository یا ناسازگاری داده با پیام عمومی (بدون افشای SQL). مبلغ‌ها و جمع‌ها رشتهٔ اعشاری صادر می‌شوند (هرگز JSON float)؛ `openingBalance`/`closingBalance` برابر `null` با پرچم availability `false`؛ `balanceAfter` و فیلدهای داخلی/حساس منتشر نمی‌شوند. قواعد هسته در HTTP تکرار یا تغییر داده نشده‌اند (اصل `REVERSED` و `REVERSAL` دو ردیف مستقل در زمان‌های خودشان). **بدون احراز هویت/مجوز؛ فقط محیط توسعهٔ محلی، نه آمادهٔ انتشار عمومی و بدون تغییر تنظیم شبکهٔ سراسری.** Schema و دادهٔ دیتابیس تغییر نکرده است. شواهد Build، تست fake هسته (۱۴ سناریو) و آزمون واقعی HTTP با curl در History 18.39.
- **استعلام خواندنی یک سند حسابداری با شناسه — هستهٔ داخلی + مسیر HTTP (2026-11-24):** `JournalQueryService::queryById(journalId)` در لایهٔ application روی قرارداد خواندنی مستقل `IJournalQueryRepository` (جدای از `IJournalRepository` مالی) و پیاده‌سازی QPSQL `JournalQueryRepository`. یک SELECT پارامتری با `LEFT JOIN journal → journal_entry`، فیلتر بر `j.id` و `ORDER BY je.sequence_no`؛ بدون قفل و بدون UoW مالی. `id <= 0` → `InvalidInput`/`INVALID_JOURNAL_ID` بدون فراخوانی Repository؛ شناسهٔ ناموجود → `NotFound`/`JOURNAL_NOT_FOUND`؛ خطای خواندن → `Failed`/`JOURNAL_LOOKUP_FAILED` با پیام عمومی (بدون متن SQL/درایور و بدون نتیجهٔ ناقص). خروجی موفق فقط سربرگ `id`، `transactionId`، `status` (وضعیت ذخیره‌شدهٔ خود سند بدون فیلتر: DRAFT/POSTED/REVERSED؛ از وضعیت تراکنش استنتاج نمی‌شود)، `postingDate`، `valueDate` و فهرست `lines`؛ هر آرتیکل فقط `sequenceNo`، `ledgerAccountId`، `accountId` اختیاری (NULL حساب صفر نمی‌شود)، `currencyId`، `debitAmount` و `creditAmount` (NUMERIC با CAST به text، بدون float/گردکردن). description و فیلدهای داخلی تراکنش برنگردانده می‌شوند؛ نبود سربرگ از سند موجود با lines خالی تفکیک می‌شود و ردیف NULL حاصل از LEFT JOIN آرتیکل نیست. اصل و سند معکوس فقط با شناسهٔ خودشان مستقل خوانده می‌شوند؛ جمع‌زنی/مانده‌سازی/اعتبار توازن جزو این سرویس نیست. **مسیر HTTP `GET /api/v1/journals/{journalId}` فعال شد (2026-11-24):** با قالب `ApiResponse`؛ شناسهٔ مثبت داخل بازهٔ qint64 معتبر و صفر/منفی/غیرعددی/سرریز → `400 INVALID_JOURNAL_ID`؛ ناموجود → `404 JOURNAL_NOT_FOUND`؛ خطای خواندن → `500 JOURNAL_LOOKUP_FAILED` با پیام عمومی. پاسخ ۲۰۰ فقط سربرگ `id`، `transactionId`، `status` (وضعیت ذخیره‌شدهٔ خود سند)، `postingDate`، `valueDate` و `lines` است؛ هر آرتیکل فقط `sequenceNo` (عدد)، `ledgerAccountId`، `accountId` (رشته یا JSON null)، `currencyId`، `debitAmount` و `creditAmount` (رشته)؛ شناسه‌های qint64 و مبلغ‌ها رشته (بدون افت دقت)، تاریخ‌ها `YYYY-MM-DD` و فهرست بدون آرتیکل `[]`. description و فیلدهای داخلی تراکنش منتشر نمی‌شوند. شواهد: Build (کامپایل/لینک در target اصلی)، آزمون واقعی HTTP با curl (سندهای ۴/۷/۸ با ترتیب آرتیکل/دقت مبلغ/account null/جهت معکوس اصل-معکوس و 400/404)، هستهٔ قبلی با تست مستقل fake (۷ تابع) و `SELECT` read-only با `corebanking_reader`؛ خطای واقعی ۵۰۰ و سندِ بدون آرتیکل از API واقعی آزمون نشدند. جزئیات: History 18.40 (هسته) و 18.41 (HTTP).
- **Reversal — برگشت کامل واریز بدون کارمزد (2026-11-21):** مسیر `POST /api/v1/transactions/{id}/reversals` پیاده‌سازی شد؛ دامنه فقط برگشت کاملِ واریز `COMPLETED` بدون کارمزد است. برگشت، تراکنش جدید `REVERSAL` با `reverses_transaction_id`، Journal معکوس (بدهکار/بستانکار جابه‌جا نسبت به Journal اصلی) و گذار وضعیت تراکنش اصلی به `REVERSED` را در یک `UnitOfWork` اتمیک انجام می‌دهد و با قفل سطر اصلی از برگشت دوگانه جلوگیری می‌کند؛ بررسی موجودی `ledger_balance − active_holds − minimum ≥ amount` است. Build موفق؛ آزمون واقعی API روی حساب اختصاصی 5 (Customer 4): برگشت موفق 120 (تراکنش 9 معکوس 8)، Replay همان کلید، تعارض کلید، رد برگشت دوگانه، هم‌زمانی دو کلید (دقیقاً یک موفق، تراکنش 12 معکوس 10)، رد موجودی ناکافی (تراکنش 13 REJECTED و تراکنش 11 دست‌نخورده) و موارد «ناموجود»/«غیرقابل‌برگشت» همگی با SELECT تأیید شدند. **برگشت برداشت/انتقال/جزئی و برگشت واریز دارای کارمزد خارج از محدوده و آزمون‌نشده‌اند؛** کف مانده فعال، Fault Injection، Rollback/Commit نامشخص و کامپایل fakeهای تست اجرا نشده‌اند. گزارش: [REVERSAL_DEPOSIT_RESULT.md](opencode-reports/REVERSAL_DEPOSIT_RESULT.md).
- **Reversal — هستهٔ داخلی برگشت کامل برداشت (2026-11-22):** هستهٔ داخلی `ReversalService::reverseWithdrawal(...)` (نه مسیر HTTP) روی `209329a` پیاده‌سازی شد و با یک تست سرویس با fake UnitOfWork واقعاً لینک و اجرا شد (۱۵ سناریو، خروجی ۰). دامنه فقط برگشت کامل `WITHDRAWAL` در وضعیت `COMPLETED`، بدون کارمزد. **پیش‌شرط صریح صلاحیت:** فراخوانندهٔ داخلی باید تأیید صلاحیت برگشت کامل را برای همان شناسهٔ برداشت بدهد (`WithdrawalReversalAuthorization`)؛ نبود تأیید (`REVERSAL_NOT_AUTHORIZED`) یا تأیید برای شناسهٔ دیگر (`REVERSAL_AUTHORIZATION_MISMATCH`) پیش از هر ثبت مالی رد می‌شود. صلاحیت از `COMPLETED`، مانده یا تنظیمات امروز استنتاج نمی‌شود. شکل Journal اصلی POSTED (بدهکار بدهی مشتری + بستانکار دارایی تسویه، هر دو برابر مبلغ اصل، سرفصل‌های متمایز) صرفاً برای اعتبارسنجی حسابداری بررسی می‌شود و **مدرک عدم مصرف اضافه‌برداشت نیست**. سرفصل تسویه از Journal تاریخی (نه تنظیمات امروز) با `findSettlementLedgerById` (دارایی + ACTIVE + قابل‌ثبت + ارز منطبق) تأیید می‌شود. اثر مالی: معکوس Journal، قلم تراکنش `DESTINATION`، افزایش دقیق مبلغ با `applyDepositIncrement` و `applyLedgerDeltas` (بدهکار تسویه / بستانکار مشتری)؛ بدون تغییر Hold و بدون کنترل کف مانده. Replay همان کلید/اصل بدون احراز دوبارهٔ صلاحیت، conflict، رد کلید دوم، برداشت کارمزددار، Journal جهت اشتباه/چندگانه، رد بدون تأیید و رد تأیید شناسهٔ دیگر آزمون شد. **مرز HTTP در replay:** fingerprint شاخهٔ برداشت `REVERSAL_WITHDRAWAL\n` از fingerprint واریز `REVERSAL\n` متمایز است؛ بنابراین `reverse(...)` (ورودی HTTP فقط‌واریز) با همان شناسه/کلیدی که یک برگشت برداشت با آن ثبت شده، نتیجهٔ برداشت را بازپخش نمی‌کند و با مقایسهٔ fingerprint در `TransactionService` واقعی به `IDEMPOTENCY_KEY_REUSED` می‌رسد، در حالی که replay داخلی بدون تأیید مجدد و replay واریز با fingerprint تاریخی همچنان موفق‌اند. **مسیر HTTP همچنان فقط برگشت واریز را می‌پذیرد و این هسته از HTTP یا پرچم بدنه قابل‌فراخوانی نیست.** مرجع صدور تأیید در محیط تولید خارج از دامنه است. این نتیجه تأیید PostgreSQL یا رقابت قفل یا آمادگی انتشار نیست.
- **Withdrawal — آماده‌سازی fixture (2026-11-18):** پس از بازبینی Routeها و SELECT، fixture اختصاصی فقط از API ساخته شد: Customer 3، حساب‌های A=3 (`1000000000034`) و B=4 (`1000000000055`) روی Product 1، هر دو ACTIVE با رکورد ماندهٔ اولیهٔ صفر و بدون Hold مؤثر. واریزهای idempotent با کلیدهای `wd-fixture-deposit-a-20261118`/`wd-fixture-deposit-b-20261118` مانده را به ۱۵۰ و ۲۵۰ رساندند (تراکنش‌های ۶/۷، Journalهای ۵/۶ متوازن و POSTED). حساب‌های ۱ و ۲ مرحلهٔ Transfer دست‌نخورده ماندند. **آماده برای برداشت عادی: بله. آماده برای آزمون کف مانده: خیر؛** جدول‌های Rule/Override صفر هستند و هیچ API مجاز ساخت آن‌ها وجود ندارد. هیچ Withdrawal/Transfer ارسال نشد. گزارش: [WITHDRAWAL_FIXTURE_READINESS_RESULT.md](opencode-reports/WITHDRAWAL_FIXTURE_READINESS_RESULT.md).
- **Withdrawal — آزمون Rule کف مانده (2026-11-18):** سیاست `GREATEST(product_minimum, override_minimum)` بازنویسی نشد. سه سناریوی وابسته به Rule (Override پایین‌تر، Override بالاتر، مرز دقیق) **اجرا نشدند**، چون هیچ API مجاز برای ساخت `product_balance_rule` یا `account_balance_rule_override` وجود ندارد و جدول‌های Rule خالی‌اند؛ ساخت محصول/حساب از API هم Rule نمی‌سازد. Rule مؤثر فعلی هر دو حساب ۱ و ۲ صفر است، بنابراین اجرای برداشت در این وضعیت چیزی دربارهٔ کف مانده اثبات نمی‌کند. پیش‌نیاز دقیق (سه ردیف Rule پیشنهادی برای اعمال دستی کاربر و برنامهٔ آزمون مرزی) در گزارش ثبت شده است. هیچ کد تولیدی، DDL، SQL نوشتنی یا دادهٔ جدیدی ایجاد نشد. گزارش: [WITHDRAWAL_BALANCE_RULE_TEST_RESULT.md](opencode-reports/WITHDRAWAL_BALANCE_RULE_TEST_RESULT.md).
- **Transfer — گذار وضعیت INITIATED → PROCESSING → COMPLETED (2026-11-18):** مسیر موفق `TransferService` اکنون پیش از نخستین نوشتن مالی و در همان `UnitOfWork` (بدون Commit میانی) با گارد `status = 'INITIATED'` به `PROCESSING` می‌رود و گذار نهایی `COMPLETED` فقط با گارد `status = 'PROCESSING'` انجام می‌شود؛ خطای SQL یا نرسیدن به وضعیت مبدأ `Failed / TRANSACTION_PROCESSING_FAILED` می‌دهد. SQL گذار در `transferstatetransitions.h` مشترک سرویس و آزمون است. Build موفق؛ آزمون متمرکز QSQLITE گذارها و گاردها را پاس کرد؛ روی fixture ساخته‌شده فقط از API، انتقال رشته‌ای با description ۵۰۰، انتقال عددی ۸ اعشاری، replay همان کلید/payload (بدون اثر تکراری)، تعارض کلید (422) و مقصد ناموجود با مبدأ موجود (مسیر C7) اجرا شد؛ مانده‌ها، Journal متوازن و نبود اثر تکراری با SELECT تأیید شد. `ACCOUNT_BALANCE_NOT_INITIALIZED` بدون fixture مجاز اجرا نشد و State Machine کامل (C4) بسته نشد. گزارش: [TRANSFER_STATE_TRANSITION_RESULT.md](opencode-reports/TRANSFER_STATE_TRANSITION_RESULT.md).
- **Transfer — اصلاح تجمیعی C3/C5/C7/C8 (2026-11-18):** چهار اصلاح محدود در `TransferController`/`TransferService` اعمال شد: C3 گارد round-trip مبلغ عددی JSON مثل Deposit (عدد ۹ اعشاری که قالب‌بندی تغییرش می‌دهد با `422 INVALID_AMOUNT` رد می‌شود، عدد معتبر ۸ اعشاری پذیرفته می‌شود)؛ C8 سقف ۵۰۰ کاراکتر روی description نرمال‌شده پیش از `Begin` (`Rejected / INVALID_DESCRIPTION`، بدون تغییر 400 برای نوع نامعتبر)؛ C5 حذف کامل متن خام `lastError`/SQL از `TransferResult` با حفظ کدها و HTTP statusها و پیام‌های ثابت؛ C7 تفکیک `ACCOUNT_NOT_FOUND` از `ACCOUNT_BALANCE_NOT_INITIALIZED` با شناسه‌های همان Queryهای قفل موجود و بدون Query/قفل تازه. Build موفق بود. ۹ سناریوی اعتبارسنجی از طریق API محلی اجرا شد (C3، C8 و حفظ رفتار Controller تأیید شدند) و بررسی read-only نشان داد هیچ تراکنش یا نوشتن مالی ایجاد نشده است. **مسیرهای موفق، replay، `ACCOUNT_BALANCE_NOT_INITIALIZED` و خطاهای واقعی DB اجرا نشدند**، چون دیتابیس توسعه (`accounts=0, customers=0, products=0`) هیچ fixture مجازی نداشت. T1/T2 و State Machine بسته نشدند. گزارش: [TRANSFER_C3_C5_C7_C8_RESULT.md](opencode-reports/TRANSFER_C3_C5_C7_C8_RESULT.md).
- **Transfer — چرخهٔ تراکنش با UnitOfWork، T2 (2026-11-18):** مالکیت Begin/Commit/Rollback در `TransferService` به `UnitOfWork` موجود منتقل شد؛ Queryهای محلی روی همان اتصال مشترک باقی ماندند و Repository استخراج نشد. شکست Commit دیگر Rollback نمی‌شود و `CommitOutcomeUnknown` به `Failed` + `DATABASE_COMMIT_FAILED` با پیام «نتیجه نامعلوم» می‌رسد؛ Rollback ناموفق در همهٔ مسیرها، از جمله idempotency conflict و نبود حساب مبدأ، به `DATABASE_ROLLBACK_FAILED` می‌رسد. Build موفق بود، اما هیچ آزمون runtime برای این مسیرها اجرا نشد. این مرحله تکمیل Transfer یا آمادگی انتشار نیست. گزارش: [TRANSFER_TRANSACTION_LIFECYCLE_RESULT.md](opencode-reports/TRANSFER_TRANSACTION_LIFECYCLE_RESULT.md).
- **انتقال محیط و آماده‌سازی پیش از T2 (2026-11-17):** پروژه همراه با تغییرات Commit‌نشده به مسیر `/home/it4850/Projects/CoreBanking` و Build به `/home/it4850/Projects/build-CoreBanking-Desktop-Debug` منتقل شده است؛ مسیرهای جاری در Context، History و `AGENTS.md` هماهنگ شدند و مسیرهای داخل رکوردهای تاریخی History دست‌نخورده ماندند. در این مرحله Build، اجرای برنامه، آزمون API و بررسی دیتابیس اجرا نشد. گزارش‌های کاربر (Build موفق در Qt Creator، اتصال دیتابیس و شروع HTTP server روی `8080`) در بخش ۳ همین سند ثبت شده‌اند و صحت Schema، مجوزهای کامل دیتابیس، APIهای مالی یا ایمنی Commit/Rollback را اثبات نمیکنند. T1 در همان وضعیت ثبت‌شده باقی است و در آن تاریخ T2 آغاز نشده بود.

- **Transfer — اصلاح محدود حداقل مانده، T1 (2026-11-16):** طبق گزارش اجرای T1، محاسبه حداقل در `loadLockedAccounts` با سیاست مصوب `MAX(product_minimum, account_override_minimum)` هم‌تراز شد؛ مقادیر ناموجود صفر در نظر گرفته می‌شوند و Override فقط افزایش‌دهنده است. Build و ۷ آزمون expression-level موفق گزارش شده‌اند؛ Query کامل تولیدی، Ruleهای واقعی PostgreSQL و انتخاب قواعد زمان‌مند مستقیماً آزمون نشده‌اند. این مرحله Commit/Rollback را اصلاح نکرده و به معنی آمادگی انتشار Transfer نیست. گزارش: [TRANSFER_MINIMUM_POLICY_RESULT.md](opencode-reports/TRANSFER_MINIMUM_POLICY_RESULT.md).
- **Withdrawal (2026-11-16):** `POST /api/v1/withdrawals` پیاده‌سازی و با API واقعی روی حساب‌های `1` و `3` آزمون شد. Journal برداشت (بدهکار سپرده/بستانکار سرفصل تسویه)، Idempotency/Replay/Conflict، رد موجودی ناکافی با Hold، حساب CLOSED/ناموجود و مبلغ نامعتبر بررسی شدند. سیاست حداقل مانده طبق تصمیم کاربر اعمال شد: `effective_minimum = MAX(product_minimum, account_override_minimum)` و Override فقط افزایش‌دهنده است. هیچ Migration/DDL انجام نشد. **تکمیل جامع/آمادگی انتشار نیست:** Overdraft واقعی، Rule واقعی PostgreSQL، هم‌زمانی و Fault Injection آزمون نشده‌اند؛ فرمول minimum در Transfer طبق گزارش T1 هم‌تراز شده است؛ آزمون یکپارچه Query تولیدی و قواعد واقعی PostgreSQL و بازبینی ایمنی Commit/Rollback همچنان باقی است. گزارش: [WITHDRAWAL_COMPLETION_RESULT.md](opencode-reports/WITHDRAWAL_COMPLETION_RESULT.md).
- **تکمیل Deposit (2026-11-16):** یک نقص مالی واقعی در `DepositController` اصلاح شد: مبلغ عددی JSON با بیش از ۸ رقم اعشار بی‌صدا گرد می‌شد و مبلغی متفاوت ثبت می‌کرد. اکنون چنین ورودی‌ای با همان کد موجود `INVALID_AMOUNT` و HTTP `422` رد می‌شود؛ ورودی عددی معتبر (مثلاً `0.12345678`) همچنان پذیرفته می‌شود. Build و آزمون‌های هدفمند و آزمون واقعی API روی حساب‌های موجود انجام شد و یک حساب رزرو برای مرحله‌های بعد ایجاد شد. هیچ Migration/DDL یا تغییر Schema انجام نشد. گزارش: [DEPOSIT_COMPLETION_RESULT.md](opencode-reports/DEPOSIT_COMPLETION_RESULT.md).
- **طراحی مرحله Balance (2026-11-16):** مرحله‌ای پیش از تکمیل Deposit، صرفاً بررسی/طراحی بود و هیچ کد/تست/داده‌ای تغییر نکرد. گزارش: [BALANCE_DEPOSIT_NEXT_STEP_DESIGN.md](opencode-reports/BALANCE_DEPOSIT_NEXT_STEP_DESIGN.md). زیرمرحله پیشنهادی Balance (1B.2) هنوز تأیید یا اجرا نشده و Balance Slice «شروع‌شده» محسوب نمی‌شود.
- **1A:** در دامنه محدود پذیرفته شده است. جزئیات و محدودیت‌ها: [1A_ACCEPTANCE_WITH_LIMITATIONS.md](opencode-reports/1A_ACCEPTANCE_WITH_LIMITATIONS.md).
- **1A.1:** انتقال قرارداد Transaction/UoW به Application و UoW per-request انجام شده است. در زمان آن مرحله، Balance/Journal SQL و `QSqlDatabase` به‌صورت انتقالی در Deposit باقی ماندند.
- **1B.1:** استخراج ساختاری Balance از Deposit انجام شده است: قرارداد `IBalanceRepository` در Application، پیاده‌سازی `BalanceRepository` در Infrastructure و `balances()` در قرارداد/پیاده‌سازی UoW با همان Connection و تراکنش. SQLها، bindها، ترتیب Queryها/قفل‌ها، زمان مرجع و فرمول محاسبه فعلی حفظ شده‌اند. این مرحله فقط استخراج ساختاری است؛ تکمیل 1B، رفع شکاف هم‌زمانی قواعد مؤثر یا اصلاح `available_balance` را ادعا نمی‌کند.
- **1C.1:** استخراج ساختاری Journal/Ledger از Deposit انجام شده است: قرارداد `IJournalRepository` در Application، پیاده‌سازی `JournalRepository` در Infrastructure و `journals()` در قرارداد/پیاده‌سازی UoW با همان Connection و تراکنش. SQLها، bindها، ترتیب عملیات/قفل‌ها و زمان‌ها حفظ شده‌اند.
- **1C.2:** بسته نهایی استخراج persistence از Deposit انجام شده است: Account currency lookup، Account row lock و Hold row lock به `IAccountStateRepository`/`IHoldRepository` در Application و پیاده‌سازی‌های Infrastructure منتقل شدند و از `accounts()`/`holds()` همان UoW استفاده می‌کنند. `DepositService` دیگر هیچ SQL، `QSqlDatabase`، `QSqlQuery` یا include مستقیم Infrastructure ندارد. این مرحله تکمیل Domain rules، رفع race یا آمادگی عملیاتی بانکی نیست.
- **1B:** در جریان است. فقط 1B.1 انجام شده و ادامه آن نیازمند تأیید جداگانه است.
- **1C:** در جریان است. استخراج ساختاری 1C.1 و 1C.2 انجام شده؛ ادامه آن نیازمند تأیید جداگانه است.
- **Balance Slice:** شروع نشده است. شکاف هم‌زمانی قواعد مؤثر، ابهام Override و زمان مرجع باید پیش از آن تعیین تکلیف شود. پیشنهاد کوچک‌ترین گام بعدی در [BALANCE_DEPOSIT_NEXT_STEP_DESIGN.md](opencode-reports/BALANCE_DEPOSIT_NEXT_STEP_DESIGN.md) ثبت شده است.
- **Hold API:** در دامنه مصوب خود بسته شده است؛ Migration 018 اجرا شده و `CURRENT_SCHEMA.sql` به‌روز است.
- **وضعیت fail-closed 1A:** پس از `CommitOutcomeUnknown`، `RollbackFailed` یا شکست BEGIN روی اتصال باز، اتصال مشترک بسته می‌ماند و بدون بازگشایی خودکار بسته است؛ دسترسی دیتابیس سرویس تا restart متوقف می‌شود. این مصالحه موقت ایمنی است، نه معماری نهایی مدیریت اتصال. پس از T2، مسیر Transfer نیز همین قرارداد را از طریق همان `UnitOfWork` به کار می‌برد.
- **ابهام Commit:** restart یا بستن اتصال، نتیجه Commit قبلی را تعیین نمی‌کند. Retry باید با همان `idempotencyKey` انجام شود و نتیجه پایدار را از دیتابیس بازیابی کند؛ عملیات مالی خودکار با کلید جدید مجاز نیست.
- **ریسک legacy:** Transfer از T2 فقط مالکیت Begin/Commit/Rollback را به `UnitOfWork` سپرده است و Queryهای مالی محلی خود را نگه داشته؛ Repository استخراج نشده است. Hold، AccountOpening، AccountService و چند Repository همچنان مستقیماً روی Connection مشترک تراکنش مدیریت می‌کنند و خارج از استخراج persistence مسیر Deposit هستند. HoldService همچنان نویسنده مستقل Hold است.
- **مانده قابل برداشت:** `available_balance` یک Cache کهنه‌شونده است و برای تصمیم مالی جدید قابل اتکا نیست؛ فرمول مفهومی باید در مرحله Balance تعیین تکلیف شود.
- **اضافه‌برداشت:** در `POST /api/v1/withdrawals` مجاز است تا سقف مؤثر اضافه‌برداشت؛ بدهی همان ماندهٔ منفی سرفصل سپردهٔ مشتری است و هیچ سرفصل بدهی جدا ساخته نمی‌شود. عبور ماندهٔ سرفصل مشترک از صفر (`debit - credit > 0`) با `422 OVERDRAFT_LEDGER_ZERO_CROSSING` رد می‌شود. مسیر Transfer همچنان مسیر نیازمند تسویه را با `OVERDRAFT_SETTLEMENT_NOT_CONFIGURED` رد می‌کند و رفتار آن تغییر نکرده است.

### نقاط توقف نیازمند تأیید

- ادامه 1B پس از 1B.1.
- ادامه 1C پس از 1C.2.
- طراحی یا اجرای Balance Slice.
- هر Migration، DDL، تغییر Schema، تغییر Credential یا تنظیم اتصال.
- هر تغییر رفتار مالی، قرارداد API یا تصمیم معماری جدید.
- فعال‌سازی Fee Service v1 (انتخاب ارز/مبلغ/کد سرفصل درآمد)، افشای کارمزد به مشتری، برگشت برداشت کارمزددار، و هر Build/تست/DB/HTTP برای این قابلیت.
- فعال‌سازی HTTP برای هر endpoint استعلامی دیگر (مثلاً سایر گزارش‌های مالی) همچنان پس از طراحی/تأیید لایهٔ کنترل دسترسی. (استثناهای تأییدشدهٔ مراحل قبلی، صرفاً read-only و برای محیط توسعهٔ محلی در نبود احراز هویت/مجوز: مسیر HTTP صورتحساب `GET /api/v1/accounts/{accountId}/statement`، استعلام تراکنش `GET /api/v1/transactions/{transactionId}`، استعلام سند `GET /api/v1/journals/{journalId}`، استعلام دفتر کل `GET /api/v1/ledger-accounts/{ledgerAccountId}/entries` و تراز آزمایشی `GET /api/v1/trial-balance?currencyId=&from=&to=`؛ این استثناها به معنای فعال‌سازی عمومی/آمادهٔ انتشار نیستند.)
- Git stage/commit/branch/push.
- Build/HTTP/SQL/Fault Injection فقط در محدوده تأییدشده هر مرحله.

### ترتیب اعتبار و مطالعه

1. تصمیم‌های کسب‌وکار تأییدشده در همین سند.
2. `database/CURRENT_SCHEMA.sql` برای ساختار واقعی دیتابیس.
3. کد جاری و Router/Controllerها برای رفتار پیاده‌سازی‌شده.
4. Migrationها برای تاریخچه ساختار.
5. `PROJECT_HISTORY.md` و گزارش‌های `docs/opencode-reports/` برای شواهد تاریخی.

در صورت اختلاف، قاعده مصوب، ساختار دیتابیس و رفتار برنامه باید جداگانه بررسی شوند. وجود قید، Trigger، Migration یا کد قدیمی مجوز تغییر تصمیم کسب‌وکار نیست.

### گزارش‌های مرتبط

- [PROJECT_HISTORY.md](PROJECT_HISTORY.md) — سیر تاریخی تصمیم‌ها، آزمون‌ها، Buildها، Migrationها و Commitها.
- [1A_ACCEPTANCE_WITH_LIMITATIONS.md](opencode-reports/1A_ACCEPTANCE_WITH_LIMITATIONS.md) — پذیرش محدود 1A و محدودیت‌ها.
- [1A_CODE_REVIEW.md](opencode-reports/1A_CODE_REVIEW.md) — بازبینی کد و ریسک‌های 1A (شاهد تاریخی، نه اجرای جدید).
- [1A_F1_F2_IMPLEMENTATION.md](opencode-reports/1A_F1_F2_IMPLEMENTATION.md) — گزارش پیاده‌سازی اصلاح F1/F2.
- [1A_F1_F2_HARNESS_EVIDENCE.md](opencode-reports/1A_F1_F2_HARNESS_EVIDENCE.md) — گزارش Harness و خروجی خام آن.
- [DOCUMENTATION_REORGANIZATION.md](opencode-reports/DOCUMENTATION_REORGANIZATION.md) — گزارش همین بازآرایی مستندات.
- [BALANCE_DEPOSIT_NEXT_STEP_DESIGN.md](opencode-reports/BALANCE_DEPOSIT_NEXT_STEP_DESIGN.md) — گزارش طراحی مرحله بعدی Balance در مسیر Deposit (بررسی/طراحی، بدون اجرا).
- [DEPOSIT_COMPLETION_RESULT.md](opencode-reports/DEPOSIT_COMPLETION_RESULT.md) — گزارش تکمیل و آزمون واقعی Deposit و اصلاح مبلغ عددی.
- [WITHDRAWAL_COMPLETION_RESULT.md](opencode-reports/WITHDRAWAL_COMPLETION_RESULT.md) — گزارش پیاده‌سازی و آزمون واقعی Withdrawal و محدودیت‌های باز.
- [TRANSFER_TRANSACTION_LIFECYCLE_RESULT.md](opencode-reports/TRANSFER_TRANSACTION_LIFECYCLE_RESULT.md) — گزارش مرحله T2: انتقال مالکیت Begin/Commit/Rollback در Transfer به `UnitOfWork`، فقط با Build و بازبینی ساختاری.
- [TRANSFER_C3_C5_C7_C8_RESULT.md](opencode-reports/TRANSFER_C3_C5_C7_C8_RESULT.md) — گزارش مرحله تجمیعی C3/C5/C7/C8: Build موفق، ۹ آزمون اعتبارسنجی API و آزمون‌های موفق/replay اجرانشده به دلیل دیتابیس خالی.
- [TRANSFER_STATE_TRANSITION_RESULT.md](opencode-reports/TRANSFER_STATE_TRANSITION_RESULT.md) — گزارش گذار وضعیت Transfer: Build، آزمون متمرکز گذار و آزمون‌های واقعی API با fixture روی حساب‌های 1 و 2.
- [WITHDRAWAL_BALANCE_RULE_TEST_RESULT.md](opencode-reports/WITHDRAWAL_BALANCE_RULE_TEST_RESULT.md) — گزارش آزمون Rule کف مانده Withdrawal: سه سناریو اجرا نشد، با پیش‌نیاز دقیق Rule و برنامهٔ آزمون مرزی.
- [WITHDRAWAL_FIXTURE_READINESS_RESULT.md](opencode-reports/WITHDRAWAL_FIXTURE_READINESS_RESULT.md) — گزارش آماده‌سازی fixture Withdrawal: حساب‌های 3/4، واریزهای 150/250 و وضعیت مسدود Rule.
- [REVERSAL_DEPOSIT_RESULT.md](opencode-reports/REVERSAL_DEPOSIT_RESULT.md) — گزارش پیاده‌سازی و آزمون واقعی برگشت کامل واریز بدون کارمزد و محدودیت‌های باز.
- گزارش‌های Hold: [HOLD_SERVICE_IMPLEMENTATION.md](opencode-reports/HOLD_SERVICE_IMPLEMENTATION.md)، [HOLD_CONTROLLER_IMPLEMENTATION.md](opencode-reports/HOLD_CONTROLLER_IMPLEMENTATION.md)، [HOLD_018_COREBANKING_TEST_PLAN.md](opencode-reports/HOLD_018_COREBANKING_TEST_PLAN.md) و [HOLD_EVENT_FINAL_CLOSURE.md](opencode-reports/HOLD_EVENT_FINAL_CLOSURE.md).

### تفکیک نقشه‌راه از وضعیت واقعی

- نقشه‌راه پروژه، **ترتیب طراحی و توسعه از صفر** را تعیین می‌کند و به‌تنهایی شاهدی بر وضعیت مخزن نیست.
- وضعیت واقعی مخزن باید مستقل و مبتنی بر شواهد گزارش شود: کد جاری، Schema، Router، و آزمون‌های واقعاً اجراشده.
- وجود Schema، Migration، Route، Repository یا enum به‌تنهایی به معنای تکمیل کل قابلیت نیست.
- تکمیل یک API زیرمجموعه به معنای تکمیل کل فاز نیست.
- Transaction Query، Account Statement، Journal Inquiry، General Ledger Inquiry و Trial Balance قابلیت‌های **متمایز** هستند و نباید با یکدیگر یا با Deposit/Transfer جمع شوند.
- در صورت اختلاف بین نقشه‌راه و وضعیت مخزن، گزارش شواهد مخزن مرجع است و اختلاف باید صریح ثبت شود.

### Card and Interbank Transfer Stages

The staged prompts for the card and interbank transfer roadmap are in `docs/Stages/`:

- [Stage 01 — Card lifecycle domain](Stages/stage-01.md)
- [Stage 02 — Card persistence](Stages/stage-02.md)
- [Stage 03 — Same-bank card-to-card](Stages/stage-03.md)
- [Stage 04 — Design one interbank rail](Stages/stage-04.md)
- [Stage 05 — Interbank schema artifacts](Stages/stage-05.md)
- [Stage 06 — First simulator direction](Stages/stage-06.md)
- [Stage 07 — Isolated PostgreSQL verification](Stages/stage-07.md)
- [Stage 08 — Second simulator direction and reconciliation](Stages/stage-08.md)
- [Stage 09 — Real-rail pilot readiness](Stages/stage-09.md)

Workflow and boundaries:

- These stage files are the source of the English OpenCode prompts for this roadmap. Use only the prompt in the selected stage file, and execute only that stage when the user explicitly requests it.
- After each stage, OpenCode stops and returns a review report covering changed files, checks run, results, and unresolved blockers. Do not start the next stage automatically.
- The user reviews the report before moving on. Only the user stages, commits, or pushes changes. A report-only stage with no file changes does not require an empty commit.
- Same-bank card-to-card is a separate workstream from interbank transfers. These files describe planned work, not completed features or approval to run migrations, make financial writes, or launch a pilot. Database verification requires explicit approval for an isolated database and disposable fixtures.

### ماتریس تطبیق نقشه‌راه و وضعیت مخزن — 2026-11-16

این جدول از روی کد جاری، `database/CURRENT_SCHEMA.sql`، `src/web/httprouter.cpp` و شواهد ثبت‌شده در `PROJECT_HISTORY.md` تکمیل شده است. گستره فاز از تکمیل یک API زیرمجموعه نتیجه گرفته نشده است.

| # | فاز | قابلیت موجود و محدوده آن | وضعیت شواهد آزمون | شکاف باقی‌مانده | اقدام بعدی یا نیاز به تأیید |
|---|---|---|---|---|---|
| ۱ | زیرساخت و امنیت | Connection مشترک Qt SQL، UoW برای مسیر Deposit، مالکیت تراکنش در Use Case، fail-closed موقت | Harness F1/F2 در History 18.18/18.20؛ بدون آزمون QPSQL واقعی در قطع ارتباط | مدیریت مرکزی اتصال/recovery، آزمون واقعی QPSQL، ریسک مشترک مسیرهای legacy | تأیید جداگانه برای هر تغییر؛ آزمون اختلال نیازمند مجوز |
| ۲ | داده‌های پایه | Country با create/list/read-by-ID (نه CRUD کامل)؛ Province، City، Branch، Currency با CRUD طبق Router | تأیید کاربر 2026-10-28 برای Country/Currency/City/Branch؛ Province با شواهد آزمون ناکافی در سند | Province بدون شواهد آزمون ثبت‌شده | بررسی/تکمیل شواهد آزمون Province |
| ۳ | تعاریف حسابداری | Account Type، Ledger Account، Product–Ledger Mapping | تأیید کاربر برای Ledger Accounts؛ Account Type و Mapping با شواهد ناکافی | آزمون مستقیم endpointهای Account Type و Mapping | تکمیل شواهد آزمون؛ بدون بازنویسی |
| ۴ | مشتری | Customer ایجاد/خواندن با `nationalId`، Individual/Legal Entity، شماره‌گذاری ۱۰ رقمی | تأیید کاربر 2026-10-28 | شواهد تفصیلی آزمون محدود | ثبت شواهد آزمون در صورت نیاز |
| ۵ | محصول و قواعد | Product CRUD/وضعیت؛ `product_balance_rule` و `account_balance_rule_override` در Schema | تأیید کاربر برای Products؛ قواعد مانده فقط در Schema/SQL و بدون آزمون API | نبود API خواندن/نوشتن قواعد؛ ابهام Override حداقل؛ شکاف هم‌زمانی | تصمیم‌های D1–D3 گزارش طراحی Balance |
| ۶ | حساب و مالکیت | افتتاح حساب اتمیک با `account_balance` صفر، مالکیت اولیه، وضعیت/چرخه عمر | تأیید کاربر 2026-10-28 برای Opening و Status | مدیریت روابط/اختیارات چندامضایی و محدودیت عملیاتی API ندارد | فاز مستقل با طراحی جداگانه |
| ۷ | Transaction + Journal + Balance | Transaction/Journal/Ledger در Deposit؛ استخراج ساختاری 1A/1B.1/1C.1/1C.2 | API و SQL read-only در History 18.17؛ آزمون هدفمند QSQLITE در 18.21–18.23؛ بدون PostgreSQL واقعی | قاعده مؤثر مانده، زمان مرجع، Override، race و invariants ژورنال | زیرمرحله 1B.2 پیشنهادی و تصمیم‌های D1–D3 |
| ۸ | Deposit | `POST /api/v1/deposits` با Idempotency آدرس‌دهی‌شده، Journal متوازن، افزایش مانده؛ مبلغ عددی بدون گردکردن بی‌صدا | تأیید کاربر 2026-10-28؛ آزمون‌های 1A/1A.1 در History 18.17/18.20؛ تکمیل و آزمون واقعی API در 18.25 | Cache کهنه `available_balance`، حداقل مانده، هم‌ترازی legacy، نبود fixture برای محصول/سرفصل نامعتبر | ادامه در دامنه Balance با تأیید جداگانه |
| ۹ | Hold / وجه قابل استفاده / Balance Inquiry | Hold API بسته؛ محاسبه `ledger_balance - active_holds` در Hold | آزمون API Hold در History 18.14/18.15 | API خواندن مانده وجود ندارد؛ تفاوت معنای «قابل استفاده» بین Hold و Cache/Transfer | Balance Slice با تأیید جداگانه |
| ۱۰ | Limits | محدودیت عملیاتی حساب در Schema/قواعد مستند | شواهدی ثبت نشده | بدون API مدیریت، بدون اعمال اثبات‌شده در مسیرهای مالی | طراحی و تأیید مستقل |
| ۱۱ | Transfer / Withdrawal | `POST /api/v1/transfers` و `POST /api/v1/withdrawals` موجودند؛ در Withdrawal (2026-11-28) اضافه‌برداشت تا سقف مؤثر مجاز شد و ناوردای `debit - credit <= 0` روی سرفصل مشترک با قفل و NUMERIC بررسی می‌شود (بدون سرفصل بدهی جدا)؛ سیاست حداقل برداشت `MAX(product, account override)` در Withdrawal اعمال شده و فرمول minimum در Transfer طبق گزارش T1 هم‌تراز شده است؛ از T2، Begin/Commit/Rollback در Transfer ساختاراً از `UnitOfWork` می‌آید؛ مسیر موفق Transfer اکنون در همان UoW از `INITIATED` به `PROCESSING` و سپس `COMPLETED` می‌رود؛ از مرحله تجمیعی C3/C5/C7/C8، مبلغ عددی JSON بدون گردکردن بی‌صدا کنترل می‌شود، description سقف ۵۰۰ نرمال‌شده دارد، پیام خطا متن خام SQL/درایور ندارد و نبود حساب از نبود ردیف مانده تفکیک می‌شود | Transfer: تأیید کاربر 2026-10-28 با شواهد ناقص؛ T1: Build و ۷ آزمون expression-level؛ T2: فقط Build موفق و بازبینی ساختاری؛ C3/C5/C7/C8: Build و ۹ آزمون اعتبارسنجی API؛ گذار وضعیت: Build، آزمون متمرکز QSQLITE و آزمون واقعی API شامل انتقال موفق/عدد/رشته/replay/تعارض/مقصد ناموجود با تأیید SELECT مانده و Journal؛ Withdrawal: آزمون واقعی API در History 18.26/18.27؛ fixture اختصاصی حساب‌های 3/4 با ماندهٔ 150/250 از API ساخته شد (History 18.34)؛ آزمون Rule کف مانده اجرا نشد (History 18.33/18.34: جدول‌های Rule خالی و API ساخت Rule وجود ندارد، پیش‌نیاز ثبت شد) | اضافه‌برداشت Withdrawal در هسته پیاده و با چهار fake/read-only بررسی شد؛ Migration 019 اعمال و catalog-verified شد، اما آزمون HTTP مالی آن روی `corebanking` و Rule واقعی PostgreSQL اجرا نشده؛ `ACCOUNT_BALANCE_NOT_INITIALIZED` و خطاهای واقعی DB آزمون runtime ندارند؛ State Machine کامل (C4)، هم‌زمانی واقعی و Recovery باقی است | آزمون ایزوله/مجاز برای `ACCOUNT_BALANCE_NOT_INITIALIZED` و خطاهای DB؛ اعمال Rule مجاز و اجرای سه سناریوی کف مانده Withdrawal؛ تکمیل State Machine و آزمون هم‌زمانی |
| ۱۲ | Reversal | `POST /api/v1/transactions/{id}/reversals` برای برگشت کامل واریز `COMPLETED` بدون کارمزد: تراکنش `REVERSAL` با `reverses_transaction_id`، Journal معکوس و گذار اصلی به `REVERSED`؛ کنترل برگشت دوگانه از طریق قفل سطر اصلی. هستهٔ داخلی `reverseWithdrawal` برای برگشت کامل برداشت (بدون کارمزد) پیاده شده ولی از مسیر HTTP قابل‌فراخوانی نیست؛ صلاحیت برگشت فقط با تأیید صریح فراخوانندهٔ داخلی برای همان شناسهٔ برداشت (`WithdrawalReversalAuthorization`) برقرار می‌شود و شکل Journal مدرک عدم مصرف اضافه‌برداشت نیست؛ fingerprint برداشت از واریز متمایز است تا مسیر HTTP نتیجهٔ برگشت برداشت را هم بازپخش نکند | Build موفق و آزمون واقعی API در History 18.35 (برگشت موفق، Replay، Conflict، برگشت دوگانه، هم‌زمانی، موجودی ناکافی، ناموجود، غیرقابل‌برگشت) با تأیید SELECT مانده و Journal؛ هستهٔ داخلی برگشت برداشت: Build موفق و تست سرویس لینک/اجراشده با fake UoW (۱۵ سناریو، خروجی ۰) در History 18.36 | برگشت برداشت/انتقال/جزئی و واریز دارای کارمزد از مسیر HTTP آزمون نشده؛ هستهٔ داخلی برداشت فقط با fake، بدون تأیید PostgreSQL/رقابت قفل؛ کف مانده فعال، Fault Injection و Rollback/Commit نامشخص آزمون نشده | تصمیم مستقل برای فعال‌سازی HTTP برگشت برداشت با تأیید جداگانه |
| ۱۳ | استعلام و گزارش‌گیری مالی | استعلام خواندنی یک تراکنش (`TransactionQueryService::queryById` + مسیر HTTP `GET /api/v1/transactions/{transactionId}`)، و صورتحساب خواندنی یک حساب (`AccountStatementService::query` + مسیر HTTP `GET /api/v1/accounts/{accountId}/statement?from=...&to=...`، گردش بدون ماندهٔ تاریخی) و استعلام خواندنی دفتر کل (`LedgerInquiryService::queryEntries` + مسیر HTTP `GET /api/v1/ledger-accounts/{ledgerAccountId}/entries?from=...&to=...`، صفحه‌بندی‌شده) و تراز آزمایشی خواندنی (`TrialBalanceService::queryTrialBalance` + مسیر HTTP `GET /api/v1/trial-balance?currencyId=&from=&to=`، تک‌ارزی روی POSTEDها) با خروجی فیلدهای مجاز | سه شاهد جدا در History 18.37 (تراکنش) و 18.38 (صورتحساب هسته): Build برنامه (سرویس‌ها در target اصلی کامپایل/لینک‌شده)، تست مستقل fake (۶ و ۱۴ تابع آزمون، خروجی ۰)، شواهد `SELECT` read-only با `corebanking_reader`؛ برای مسیر HTTP صورتحساب در History 18.39: Build برنامه، تست fake هسته و آزمون واقعی HTTP با curl (موفق ۵ ردیف، بازهٔ خالی، ورودی ناقص/تکراری/نامعتبر، `from >= to`، حساب ناموجود، نمایش مستقل اصل `REVERSED` و `REVERSAL`)؛ برای مسیر HTTP استعلام سند در History 18.41: Build برنامه و آزمون واقعی HTTP با curl (سندهای ۴/۷/۸ با ترتیب آرتیکل/دقت مبلغ/account null/جهت معکوس اصل-معکوس، و 400 صفر/منفی/غیرعددی/سرریز و 404 ناموجود)؛ برای مسیر HTTP استعلام تراکنش در History 18.42: Build برنامه و آزمون واقعی HTTP با curl (تراکنش‌های ۱/۴/۸/۹ با دقت مبلغ 5.12345678 و `reversesTransactionId` فقط برای REVERSAL و وضعیت `REVERSED` اصل، و 400 صفر/منفی/غیرعددی/سرریز و 404 ناموجود)؛ برای مسیر HTTP استعلام دفتر کل در History 18.43: Build برنامه، تست مستقل سرویس با fake (۱۰ تابع، خروجی ۰) و آزمون واقعی HTTP با curl (۲۰۰ با دقت 5.12345678، اصل/معکوس با جهت مخالف، بازهٔ خالی، مرزهای half-open، دو صفحهٔ `limit=1` بدون تکرار/پرش، 400ها و 404)؛ برای مسیر HTTP تراز آزمایشی در History 18.44: Build برنامه، تست مستقل سرویس با fake (۷ تابع، خروجی ۰) و آزمون واقعی HTTP با curl (۲۰۰ غیرخالی با دقت 5.12345678 و `isBalanced=true`، مرز half-open، ماندهٔ منتقل‌شده با گردش صفر، بازهٔ خالی، ماتریس 400، 404 ارز ناموجود، عدم پسرفت GL/Journal) و تطبیق شش ستون و جمع‌ها با SELECT مستقل | مسیر HTTP استعلام تراکنش فعال است (`GET /api/v1/transactions/{transactionId}` خواندنی، بدون احراز هویت/مجوز، نه آمادهٔ انتشار)؛ مسیر HTTP صورتحساب فقط برای محیط توسعهٔ محلی و بدون احراز هویت/مجوز فعال است (نه آمادهٔ انتشار)؛ Journal Inquiry فعال است (`GET /api/v1/journals/{journalId}` خواندنی، بدون احراز هویت/مجوز)؛ GL Inquiry فعال است (`GET /api/v1/ledger-accounts/{ledgerAccountId}/entries` خواندنی و صفحه‌بندی‌شده، بدون احراز هویت/مجوز)؛ Trial Balance پیاده‌سازی و آزمون HTTP پایان‌به‌پایان شد (هستهٔ داخلی + مسیر HTTP، بدون احراز هویت/مجوز)؛ ماندهٔ تاریخی (opening/closing/balanceAfter) در صورتحساب/گزارش‌های دیگر بازسازی نمی‌شود | طراحی/تأیید لایهٔ دسترسی (احراز هویت/مجوز) پیش از انتشار عمومی گزارش‌های خواندنی |
| ۱۴ | Overdraft / Fees | Overdraft در Withdrawal (2026-11-28) تا سقف مؤثر مجاز است و بدهی همان ماندهٔ منفی سرفصل سپرده است؛ در Transfer همچنان با `OVERDRAFT_SETTLEMENT_NOT_CONFIGURED` رد می‌شود؛ `FeeService` opt-in فقط برای Withdrawal اضافه شد: کارمزد ثابت، سرفصل درآمد resolve شده با کد، Journal سه‌خطی، یک `transaction_fee`، بدون تراکنش FEE جدا؛ wiring پیش‌فرض fee-disabled | Withdrawal: Build + چهار تست fake + بررسی NUMERIC read-only؛ Migration 019 اعمال و catalog-verified؛ چهار harness PostgreSQL فقط کامپایل و اجرانشده؛ HTTP مالی و Rule واقعی اجرا نشده؛ Fee Service v1: Build و سه تست fake (شامل ۳ سناریوی جدید و رگرسیون `TRANSACTION_HAS_FEES`) پاس شد؛ DB/HTTP اجرا و تأیید نشده | تسویه/بازپرداخت بدهی، سرفصل مطالبات جدا (منسوخ برای این مرحله)، فعال‌سازی Fee، انتخاب tariff/currency/سرفصل درآمد، افشای کارمزد، برگشت برداشت کارمزددار | تصمیم کسب‌وکار و فاز مستقل برای تسویه و فعال‌سازی Fee |
| ۱۵ | Reconciliation / پایان روز / بستن دوره | Internal Reconciliation v1 به‌صورت گزارش داخلی و فقط‌خواندنی برای یک شناسهٔ تراکنش پیاده‌سازی شد: بررسی ورودی‌های تراکنش، Journalها، کارمزد اختیاری برداشت و برگشت‌های پشتیبانی‌شدهٔ واریز/برداشت؛ بدون ترمیم داده، بدون بررسی مانده‌های projected/balance، بدون Job پایان روز یا بستن دوره و بدون endpoint HTTP. | Build برنامه موفق و مجموعهٔ تست fake/parser آفلاین پاس شد؛ اجرای واقعی snapshot SQL و رفتار PostgreSQL/QPSQL تأییدنشده و pending است. | این نسخه آیتم گستردهٔ پایان روز/بستن دوره را کامل نمی‌کند؛ تطبیق جامع مانده‌ها/دفتر کل و اجرای SQL واقعی باقی است. پذیرش رفتاری اضافه‌برداشت جدا و ناتمام است. | طراحی و تأیید مستقل برای ادامهٔ دامنه (EOD/بستن دوره و تطبیق گسترده) |

### وضعیت مرحله طراحی Balance (پیش از تکمیل Deposit) — 2026-11-16

- در آن مرحله صرفاً بررسی کد، طراحی و مستندسازی انجام شد؛ وضعیت فعلی Deposit در بخش «وضعیت جاری» و History بخش 18.25 ثبت شده است.
- در آن مرحله هیچ پیاده‌سازی جدید، Build، آزمون اجرایی، Migration یا تغییر داده مربوط به Deposit انجام نشد.
- زیرمرحله پیشنهادی Balance (1B.2) هنوز تأیید یا اجرا نشده است.
- Balance Slice با تولید گزارش طراحی «شروع‌شده» یا «انجام‌شده» محسوب نمی‌شود.
- ادامه 1C با این درخواست خودکار مجاز نمی‌شود.
- گزارش طراحی: [BALANCE_DEPOSIT_NEXT_STEP_DESIGN.md](opencode-reports/BALANCE_DEPOSIT_NEXT_STEP_DESIGN.md).


## 1. هدف، وضعیت و معماری جاری

Core Banking یک سامانه بانکداری هسته‌ای با backend مبتنی بر C++، Qt، PostgreSQL و HTTP/JSON است.

دامنه پروژه شامل مدیریت اطلاعات ضروری مشتری، جغرافیا و شعب، ارز، انواع حساب، محصولات بانکی، نگاشت دفتر کل، افتتاح حساب، روابط مالکیت و اختیارات، مانده‌ها، تراکنش‌ها، ثبت حسابداری، کارمزد، انتقال وجه، برگشت، اضافه‌برداشت، مسدودی وجه، محدودیت‌های عملیاتی و کنترل یکپارچگی مالی است.

پروژه در حال توسعه است و نباید آماده بهره‌برداری واقعی بانکی فرض شود. وجود Schema، Trigger، سرویس یا API به‌تنهایی به معنای تکمیل و صحت تمام قابلیت‌های مالی نیست.

### 1.1 معماری جاری

- لایه‌ها: Domain، Application/Service، Infrastructure/Repository و Web/HTTP.
- اتصال دیتابیس: یک Connection مشترک Qt SQL با نام `CoreBankingConnection` که مالک ساخت/بازکردن/بستن آن `Database` است. سرویس‌ها و Repositoryها کپی همان Connection را برای طول عمر پروسه نگه می‌دارند.
- مالکیت تراکنش: در مسیر 1A (Deposit) مالک `begin/commit/rollback` لایه Use Case از طریق `UnitOfWork` است. `TransactionService`، `TransactionRepository`، `BalanceRepository`، `JournalRepository`، `AccountStateRepository` و `HoldRepository` Commit/Rollback مستقل ندارند. از T2، `TransferService` نیز `begin/commit/rollback` را از `UnitOfWork` می‌گیرد، اما Queryهای مالی خود را مستقیماً اجرا می‌کند و از Repositoryها استفاده نمی‌کند. سایر سرویس‌های legacy هنوز مستقیماً روی Connection مشترک تراکنش مدیریت می‌کنند.
- Idempotency: Transaction با `idempotency_key` و `request_fingerprint`؛ Hold و Eventهای Hold قواعد جداگانه دارند.
- ثبت مالی: Transaction، Journal و تغییر مانده‌ها باید در یک تراکنش دیتابیس و با کنترل توازن Debit/Credit انجام شوند.
- HTTP: Router مسیرها را به Controllerها متصل می‌کند؛ خطاهای سرویس به کدهای پایدار HTTP نگاشت می‌شوند.

### 1.2 وضعیت توسعه و اعتبارسنجی

- آخرین وضعیت Git و Schema باید پیش از هر کار جدید read-only بررسی شود.
- آزمون یکپارچه‌سازی از طریق HTTP API واقعی انجام می‌شود؛ SQL مستقیم جایگزین آزمون مسیر کسب‌وکار نیست.
- نتیجه‌ای که اجرا یا مشاهده نشده، موفق اعلام نمی‌شود.
- وجود route به‌تنهایی اثبات‌کننده صحت Service/Repository یا پوشش همه سناریوها نیست.
- شرح تاریخی بازبینی 2026-10-28 و جزئیات Router/API در `PROJECT_HISTORY.md` بخش 16 نگهداری می‌شود.

## 2. منابع معتبر

- مخزن GitHub: `https://github.com/ahmadbabayi/Core-Banking`
- مسیر محلی: `/home/it4850/Projects/CoreBanking`
- شاخه اصلی: `main`
- Schema جاری: `database/CURRENT_SCHEMA.sql`
- Migrationها: `database/schema/*.sql`
- قواعد و تصمیم‌های پروژه: `docs/PROJECT_CONTEXT.md`
- تاریخچه آزمون و تغییرات: `docs/PROJECT_HISTORY.md`
- گزارش‌های تفصیلی: `docs/opencode-reports/`

### ترتیب اعتبار منابع

1. تصمیم‌های کسب‌وکار تأییدشده در این سند.
2. Schema جاری برای تشخیص ساختار واقعی دیتابیس.
3. کد جاری و قراردادهای API برای تشخیص رفتار پیاده‌سازی‌شده.
4. Migrationها برای شناخت تاریخچه ساختار.
5. History و گزارش‌ها برای شواهد تاریخی آزمون‌ها و تغییرات.

در صورت اختلاف، قاعده مصوب، ساختار دیتابیس و رفتار برنامه باید جداگانه بررسی شوند. وجود یک قید یا پیاده‌سازی قدیمی مجوز تغییر تصمیم کسب‌وکار نیست.

## 3. محیط توسعه و قواعد همکاری

محیط ثبت‌شده:

- Debian 12
- C++ و Qt 5.15.8
- GCC 12.2
- CMake 3.25
- PostgreSQL 15.x
- مسیر پروژه: `/home/it4850/Projects/CoreBanking`
- مسیر Build: `/home/it4850/Projects/build-CoreBanking-Desktop-Debug`
- دیتابیس اصلی: `corebanking`
- پورت HTTP: `8080`
- OpenCode: نسخه `2.3.0` — نسخه اعلام‌شده کاربر؛ مستقل بررسی نشده است.

این مشخصات باید در صورت بروز مسئله وابسته به محیط، با وضعیت واقعی همان زمان تطبیق داده شوند.

### گزارش انتقال محیط — 2026-11-17

- پروژه همراه با تغییرات Commit‌نشده از محیط قبلی منتقل شده است؛ موارد زیر گزارش کاربر هستند و بررسی مستقل نشده‌اند:
  - Build موفق در Qt Creator.
  - لاگ کاربر اتصال موفق دیتابیس و شروع HTTP server روی پورت `8080` را نشان می‌دهد.
  - ایجاد دیتابیس `corebanking` و نقش‌های `corebanking` و `corebanking_reader` و اجرای `CURRENT_SCHEMA.sql`.
  - اصلاح اتصال OpenCode توسط کاربر؛ تنظیمات اتصال در این مرحله تغییر داده نشد.
- در مرحله انتقال، Build، اجرای برنامه، آزمون HTTP/API، اتصال به دیتابیس و بررسی داده اجرا نشد.
- این گزارش‌ها تأیید صحت Schema، مجوزهای کامل دیتابیس، درستی APIهای مالی یا ایمنی Commit/Rollback نیستند.
- وضعیت T1 و محدودیت‌های ثبت‌شده آن بدون تغییر باقی است و T2 آغاز نشده است.

### اتصال به PostgreSQL

روش اتصال ثبت‌شده:

```bash
psql -U corebanking -h localhost -d corebanking -W
```

کاربر دیتابیس `corebanking` با کاربر سیستم‌عامل `ahmad` متفاوت است. استفاده از `psql -d corebanking` بدون تعیین کاربر ممکن است با خطای `role "ahmad" does not exist` روبه‌رو شود.

### انتخاب دیتابیس

در روند عادی، از دیتابیس اصلی `corebanking` استفاده شود. کاربر استفاده از دیتابیس `corebanking_test` را به‌عنوان روند معمول نمی‌خواهد و ترجیح می‌دهد پیش از تغییرات مهم از دیتابیس اصلی نسخه پشتیبان تهیه شود.

پیش از تغییر Schema:

1. وضعیت Git و Schema واقعی بررسی شود.
2. از دیتابیس اصلی نسخه پشتیبان تهیه و موفقیت آن بررسی شود.
3. Migration افزایشی و سازگار طراحی شود.
4. تغییر اجرا و آزمون شود.
5. پس از تأیید، `database/CURRENT_SCHEMA.sql` دوباره تولید و بازبینی شود.

برای تولید snapshot:

```bash
pg_dump -U corebanking -h localhost -d corebanking -W \
  --schema-only --no-owner --no-privileges \
  --file=database/CURRENT_SCHEMA.sql
```

`CURRENT_SCHEMA.sql` نمای ساختار جاری دیتابیس است، نه Migration؛ آن را مستقیماً برای ارتقای دیتابیس موجود اجرا نکنید.

برای انتخاب دیتابیس برنامه، روش ترجیحی فعلی تغییر نام دیتابیس در `src/infrastructure/database.cpp` است. بدون درخواست صریح، انتخاب دیتابیس مبتنی بر متغیرهای محیطی اضافه نشود.

### قواعد توسعه

- ابتدا کد واقعی، Schema و وضعیت Git بررسی شوند.
- فایل‌ها برای جایگزینی به‌صورت کامل ارائه شوند، نه قطعه‌کدهای پراکنده.
- آزمون یکپارچه‌سازی از طریق HTTP API واقعی انجام شود؛ SQL مستقیم جایگزین آزمون مسیر کسب‌وکار نیست.
- آزمون‌های موقت و حجیم به `main.cpp` برگردانده نشوند.
- Build، تست HTTP، کنترل نتایج مالی و وضعیت Git جداگانه گزارش شوند.
- نتیجه‌ای که اجرا یا مشاهده نشده، موفق اعلام نشود.
- پیش از Commit، Build و آزمون‌های لازم باید موفق باشند.
- Commit و Push فقط پس از تأیید کاربر انجام شوند.
- تغییرات کد، Schema و مستندات در Commitهای جداگانه نگهداری شوند، مگر اینکه کاربر صریحاً تصمیم دیگری بگیرد.
- مستندات بدون درخواست صریح کاربر به‌روزرسانی یا Commit نشوند.

## 4. مشتری

- سامانه Customer Management از Core Banking جدا است.
- Core Banking باید اطلاعات ضروری مشتری را برای عملیات بانکی عادی نگهداری کند؛ عملیات عادی نباید به استعلام لحظه‌ای از سامانه مدیریت مشتری وابسته باشد.
- شناسه داخلی مشتری `BIGINT` است، نه UUID.
- شماره مشتری ۱۰ رقمی و یکتا است.
- انواع مشتری `INDIVIDUAL` و `LEGAL_ENTITY` هستند.
- اطلاعات شخص حقیقی و حقوقی در جداول جداگانه نگهداری می‌شوند.
- `nationality_code` سه‌رقمی و مرتبط با `country(code)` است.
- وضعیت‌های مشتری: `ACTIVE`، `INACTIVE`، `BLOCKED` و `CLOSED`.
- مالکیت مشترک، رابطه‌ای در سطح حساب است؛ نوع جداگانه‌ای از مشتری نیست.

## 5. جغرافیا، شعب و ارز

- کد کشور سه‌رقمی است.
- کد شهر در کل جدول شهرها یکتا است.
- کد شعبه هفت‌رقمی است: سه رقم کد بانک و چهار رقم کد شعبه.
- ارز دارای کد الفبایی سه‌حرفی و کد عددی سه‌رقمی است.
- حساب، محصول و سرفصل دفتر کل باید از نظر ارز سازگار باشند.

قواعد تولید کدها باید در یک محل معتبر پیاده‌سازی شوند. طول و یکتایی داده‌ها در Schema و قواعد معناشناختی آن‌ها در منطق کسب‌وکار کنترل می‌شوند.

## 6. نوع حساب، محصول و شماره حساب

### کد انواع حساب

| کد | نوع |
|---|---|
| `01` | جاری |
| `02` | کوتاه‌مدت |
| `03` | پس‌انداز |
| `04` | بلندمدت |
| `21` | دولتی |
| `31` | شهرداری |
| `41` | مدارس و سازمان‌های دولتی |

این کدها بخشی از قرارداد شماره‌گذاری حساب هستند. تغییر آن‌ها مستلزم بررسی داده‌های موجود، تولید شماره، اعتبارسنجی و سازگاری نسخه‌هاست.

### تفاوت نوع حساب و محصول

- `Account Type` نوع حساب را مشخص می‌کند.
- `Product` شرایط و قواعد بانکی حساب را تعریف می‌کند.
- `Ledger Account` برای ثبت آثار مالی در دفتر کل استفاده می‌شود.

هر محصول به یک نوع حساب متصل است. ارز محصول باید با ارز نوع حساب سازگار باشد. محصولات مختلف می‌توانند به یک نوع حساب متصل شوند، اما شرایط مستقل داشته باشند.

محصول دارای کد یکتا، نام، نوع حساب، ارز، وضعیت و بازه اعتبار است. تاریخ پایان می‌تواند خالی باشد؛ در صورت وجود، نباید پیش از تاریخ شروع قرار گیرد.

### شماره حساب

شماره حساب ۱۳ رقمی است:

1. دو رقم نخست: کد نوع حساب.
2. ده رقم بعدی: سریال حساب که برای هر نوع حساب مستقل است.
3. رقم آخر: رقم کنترلی.

برای تولید و اعتبارسنجی، از `AccountNumberGenerator` موجود استفاده شود. الگوریتم نباید حدس زده یا به چند پیاده‌سازی ناسازگار تقسیم شود.

شماره حساب عمومی با شناسه داخلی حساب در دیتابیس یکسان نیست.

### افتتاح حساب

افتتاح حساب باید محصول، نوع حساب، ارز، شعبه، مشتریان مالک، نگاشت معتبر محصول به سرفصل و سرفصل دفتر کل را کنترل کند.

ایجاد حساب، روابط مالکیت و مانده اولیه صفر باید اتمیک باشد. در صورت شکست هر مرحله، تراکنش باید Rollback شود.

برای افتتاح حساب با مانده صفر، Journal ساختگی ایجاد نمی‌شود. واریز اولیه، در صورت نیاز، باید یک عملیات مالی مستقل و معتبر باشد.

## 7. مالکیت، نمایندگی و اختیارات حساب

مدل رابطه حساب باید نیازهای زیر را پوشش دهد:

- مالکیت مشترک.
- وکالت و نمایندگی.
- سرپرستی قانونی افراد صغیر.
- نمایندگی اشخاص حقوقی.
- اعضای هیئت‌مدیره و سهام‌داران.
- امضاداران مجاز و قواعد تعداد امضا.

انواع ثبت‌شده مجوز حساب شامل مواردی مانند `POWER_OF_ATTORNEY`، `LEGAL_GUARDIAN`، `LEGAL_REPRESENTATIVE` و `AUTHORIZED_SIGNATORY` هستند؛ برای نام‌ها و محدودیت‌های دقیق، Schema جاری مرجع است.

در API فعلی افتتاح حساب، فیلد `ownerCustomerIds` برای مشتریان مالک استفاده می‌شود. وجود این قابلیت به معنای کامل‌بودن ارزیابی وکالت، نمایندگی حقوقی یا چندامضایی نیست.

اعتبار زمانی اختیار، نوع عملیات، سطح دسترسی و تعداد امضاهای لازم باید در سرویس مربوط کنترل شود.

## 8. حساب‌های دفتر کل و نگاشت محصول

### حساب دفتر کل

کد سرفصل دفتر کل دقیقاً هشت‌رقمی است.

دسته‌بندی‌ها:

- `ASSET`
- `LIABILITY`
- `EQUITY`
- `REVENUE`
- `EXPENSE`

وضعیت‌های سرفصل `ACTIVE` و `INACTIVE` هستند. سرفصل می‌تواند سرفصل والد داشته باشد.

نمونه‌های تاریخی:

- `10100101`: سرفصل دارایی مرتبط با تسویه یا وجه نقد.
- `20100101`: سرفصل بدهی سپرده مشتری.

این نمونه‌ها نباید جایگزین بررسی تنظیمات جاری شوند.

### نگاشت محصول به دفتر کل

نگاشت محصول به سرفصل دفتر کل زمان‌مند است. هنگام افتتاح حساب، نگاشت معتبر در زمان مربوط باید پیدا شود. حساب، مطابق Schema، شناسه نگاشت انتخاب‌شده و شناسه سرفصل مرتبط را نگهداری می‌کند.

- شناسه سرفصل نباید در منطق عمومی عملیات مالی هاردکد شود.
- بازه اعتبار باید در انتخاب نگاشت رعایت شود.
- تغییر تنظیمات جدید نباید تاریخچه نگاشت‌های قبلی را بازنویسی کند.
- قیدهای هم‌پوشانی باید مطابق Schema واقعی رعایت شوند.
- سرفصل غیرفعال نباید بدون مجوز قواعد مربوط برای ثبت جدید انتخاب شود.

## 9. مانده حساب و قواعد مالی

### مانده سپرده مشتری

`ledger_balance` مانده ثبت‌شده سپرده مشتری است و طبق تصمیم کسب‌وکار نباید منفی شود.

Schema جاری ستون `ledger_balance` را در `account_balance` نگهداری می‌کند و قید نامنفی‌بودن دارد.

بدهی ناشی از اضافه‌برداشت نباید با منفی‌کردن مانده سپرده مشتری شبیه‌سازی شود.

### مانده قابل برداشت

`available_balance` تحت تأثیر مانده سپرده، مسدودی‌های فعال و اعتبار باقی‌مانده اضافه‌برداشت است.

فرمول مفهومی:

`available_balance = ledger_balance - active_holds + remaining_overdraft_limit`

در این رابطه:

- `ledger_balance`: مانده سپرده ثبت‌شده.
- `active_holds`: مجموع مبالغ مسدود فعال در زمان محاسبه.
- `remaining_overdraft_limit`: اعتبار مجاز اضافه‌برداشت که هنوز مصرف نشده است.

این فرمول باید با حداقل مانده، قواعد فعال محصول، Override معتبر حساب، وضعیت حساب و سیاست اضافه‌برداشت سازگار باشد.

Schema جاری `available_balance` را ذخیره می‌کند و فرمول فوق به‌صورت ستون محاسباتی یا قید پایگاه داده تضمین نشده است. بنابراین ذخیره این ستون به‌تنهایی تضمین‌کننده صحت آن نیست. `available_balance` یک Cache کهنه‌شونده است و برای تصمیم مالی جدید نباید بدون بازمحاسبه معتبر مبنا قرار گیرد.

موجودی قابل برداشت می‌تواند منفی باشد؛ این موضوع با منفی‌شدن مانده سپرده متفاوت است.

### قواعد مانده محصول

ساختارهای اصلی:

- `product_balance_rule`
- `account_balance_rule_override`

قواعد حداقل مانده و اضافه‌برداشت مستقل‌اند. اضافه‌برداشت تنها در صورت مجازبودن توسط قواعد معتبر محصول و حساب، و در محدوده سقف آن، قابل استفاده است.

- بازه اعتبار قواعد باید رعایت شود.
- قواعد زمان‌مند نباید با ویرایش گذشته بازنویسی شوند.
- Override حساب نباید ممنوعیت پایه محصول برای اضافه‌برداشت را دور بزند.
- **حداقل مانده (تصمیم قطعی 2026-11-16):** حداقل محصول کف الزام‌آور برداشت است و Override حساب فقط می‌تواند حداقل را افزایش دهد: `effective_minimum = MAX(product_minimum, account_override_minimum)`. `LEAST` برای این سیاست استفاده نمی‌شود. نبود Override حداقل محصول را حذف نمی‌کند؛ نبود Rule محصول پایه صفر دارد و Override مؤثر مثبت اعمال می‌شود. کاهش حداقل با معافیت مستقل خارج از دامنه است. فرمول minimum در Transfer طبق گزارش T1 هم‌تراز شده است؛ آزمون یکپارچه Query تولیدی و قواعد واقعی PostgreSQL و بازبینی ایمنی Commit/Rollback همچنان باقی است.
- نباید ادعا شود تمام بازه‌های Override با یک قید واحد از هم‌پوشانی منع شده‌اند؛ محدودیت واقعی به ستون‌ها و قیود تعریف‌شده در Schema بستگی دارد.

**شکاف باز پیش از Balance Slice:** `FOR SHARE` فقط ردیف موجود را قفل می‌کند. اگر Override یا قاعده مؤثر موجود نباشد، Exclusion Constraint به‌تنهایی مانع درج قاعده جدید مؤثر نمی‌شود. این شکاف هم‌زمانی پیش از Balance Slice باید تعیین تکلیف شود.

### سیاست اضافه‌برداشت

اضافه‌برداشت در این پروژه به معنای مجوز استفاده از اعتبار است، نه اجازه منفی‌شدن مانده سپرده.

بدهی مشتری و مطالبات بانک ناشی از اضافه‌برداشت باید جداگانه ثبت و حسابداری شوند. نمای کلی وضعیت مشتری می‌تواند شامل مانده سپرده، بدهی اضافه‌برداشت، مبلغ استفاده‌شده، اعتبار باقی‌مانده و مانده قابل برداشت باشد؛ اما این اعداد نباید با یکدیگر اشتباه شوند.

چرخه زیر باید مستقل پیاده‌سازی و آزمون شود:

- تعیین و کنترل سقف.
- ثبت مصرف اعتبار.
- ایجاد بدهی مشتری و مطالبات بانک.
- محاسبه اعتبار باقی‌مانده.
- بازپرداخت و تسویه.
- برگشت تراکنش مربوط به اضافه‌برداشت.

طبق آخرین وضعیت ثبت‌شده، انتقالی که به تسویه اضافه‌برداشت نیاز داشته باشد با خطای `OVERDRAFT_SETTLEMENT_NOT_CONFIGURED` رد می‌شود. این مسیر تا پیاده‌سازی و آزمون کامل نباید قابلیت تکمیل‌شده محسوب شود. فعال‌سازی اضافه‌برداشت بدون تصمیم و آزمون مستقل مجاز نیست.

### مانده دفتر کل

قرارداد حسابداری پروژه:

`balance = debit_total - credit_total`

در این قرارداد، مانده حساب‌های بدهی که ماهیت بستانکار دارند ممکن است منفی نشان داده شود. این امر با ممنوعیت منفی‌شدن مانده سپرده مشتری تناقض ندارد؛ این‌ها دو سطح مالی متفاوت‌اند.

`ledger_account_balance` مجموع بدهکار، مجموع بستانکار و مانده را نگهداری می‌کند. Schema به‌تنهایی تضمین نمی‌کند که مقدار `balance` همواره برابر اختلاف دو مجموع باشد؛ منطق ثبت، کنترل سازگاری و آزمون نیز باید این ناوردا را حفظ کنند.

## 10. تراکنش، Journal و ثبت حسابداری

### وضعیت‌های تراکنش

وضعیت‌های تعریف‌شده در مدل کسب‌وکار:

- `INITIATED`
- `PROCESSING`
- `COMPLETED`
- `REJECTED`
- `FAILED`
- `CANCELLED`
- `REVERSED`

چرخه عمر:

- `INITIATED` می‌تواند به `PROCESSING` یا `CANCELLED` برود.
- `PROCESSING` می‌تواند به وضعیت نهایی مناسب، از جمله `COMPLETED`، `REJECTED`، `FAILED` یا `CANCELLED` برود.
- `COMPLETED` فقط پس از ثبت موفق عملیات معکوس می‌تواند `REVERSED` شود.
- وضعیت نهایی نباید دوباره وارد چرخه اجرای عادی شود.
- `REJECTED` به معنای رد کسب‌وکاری، `FAILED` به معنای خطای فنی و `CANCELLED` به معنای لغو است.
- علت رد یا شکست باید ساخت‌یافته ثبت شود.

نام وضعیت‌ها در مدل هدف باید با Schema و کد جاری تطبیق داده شود؛ تغییر مستندات به‌تنهایی وضعیت جدیدی به دیتابیس اضافه نمی‌کند.

### چرخه عمر Journal

- `DRAFT` به `POSTED` پس از اعتبارسنجی و ثبت اتمیک می‌رود.
- `POSTED` فقط از مسیر برگشت معتبر می‌تواند به وضعیت برگشتی منتقل شود.
- Journal ثبت‌شده نباید به `DRAFT` بازگردانده شود.
- مجموع بدهکار و بستانکار هر سند باید برابر باشد.
- ثبت Journal، تغییر مانده‌ها و تکمیل تراکنش کسب‌وکاری باید در یک تراکنش دیتابیس انجام شوند.

### اصول حسابداری عملیات

- واریز نقدی: بدهکار صندوق، بستانکار بدهی سپرده مشتری.
- برداشت نقدی: بدهکار بدهی سپرده مشتری، بستانکار صندوق.
- انتقال داخلی: بدهکار بدهی سپرده حساب مبدأ، بستانکار بدهی سپرده حساب مقصد.
- کارمزد: بدهکار بدهی سپرده مشتری، بستانکار درآمد کارمزد.
- اضافه‌برداشت در Withdrawal (تصمیم 2026-11-28): همان سند دوآرتیکلی برداشت روی همان سرفصل سپردهٔ مشتری حفظ می‌شود؛ بدهکار بدهی سپرده مشتری (که می‌تواند منفی شود)، بستانکار سرفصل تسویه. هیچ سرفصل مطالبات/بدهی جدا ساخته نمی‌شود. ماندهٔ سرفصل مشترک در دفتر کل (`debit - credit`) باید `<= 0` بماند. طرح قدیمی «بدهکار مطالبات بانک» برای این مرحله منسوخ است.

ثبت واقعی اضافه‌برداشت فقط در دامنهٔ تأییدشدهٔ همین مرحله (Withdrawal) مجاز است؛ Transfer همچنان مسیر تسویه را رد می‌کند.

کارمزدهای وابسته باید در همان عملیات مالی اتمیک ثبت شوند. سرفصل کارمزد باید از تنظیمات معتبر انتخاب شود، نه شناسه ثابت در کد.

### کارمزد برداشت — Fee Service v1 (پیاده‌شده، غیرفعال؛ Build و تست fake پاس‌شده، DB/HTTP تأییدنشده)

- دامنه فقط برداشت است؛ Deposit، Transfer، Reversal و سیاست اضافه‌برداشت تغییر نمی‌کنند.
- کارمزد ثابت و opt-in است: `FeeService` با `(currencyId, fixedFeeAmount, revenueLedgerAccountCode)` ساخته می‌شود. مبلغ پیش‌فرض، شناسهٔ ثابت سرفصل، کارمزد ورودی کاربر و جدول تعرفه وجود ندارد.
- wiring فعلی برنامه/HTTP با `FeeService()` غیرفعال است؛ هیچ endpoint، فیلد API یا سوئیچ محیطی جدیدی اضافه نشده است.
- replay پیش از ارزیابی کارمزد resolve می‌شود؛ نتیجهٔ ذخیره‌شده بازپخش می‌شود و کارمزد دوباره محاسبه یا ثبت نمی‌شود.
- پیکربندی نامعتبر (`FEE_CONFIGURATION_INVALID`)، ناسازگاری ارز (`FEE_CURRENCY_MISMATCH`) و نبود سرفصل درآمد معتبر (`REVENUE_LEDGER_NOT_CONFIGURED`) fail-closed هستند.
- سرفصل درآمد باید ACTIVE، postable، از دستهٔ `REVENUE`، هم‌ارز حساب و متمایز از سرفصل سپرده و تسویه باشد.
- برداشت کارمزددار فقط با موجودی سپرده پس از Hold و حداقل مانده (اصل+کارمزد) مجاز است؛ ظرفیت اضافه‌برداشت مصرف نمی‌شود.
- `transaction.amount` همان اصل است؛ `transaction_entry` از نوع SOURCE مبلغ واقعی بدهکار (اصل+کارمزد) را ثبت می‌کند؛ یک ردیف `transaction_fee` که `amount` آن فقط کارمزد است به تراکنش اصلی متصل می‌شود؛ Journal سه‌خطی است: بدهکار سپردهٔ مشتری (اصل+کارمزد)، بستانکار تسویه (اصل)، بستانکار درآمد (کارمزد). تراکنش `FEE` جدا ساخته نمی‌شود.
- بررسی ظرفیت سرفصل مشتری روی مجموع بدهکار (اصل+کارمزد) انجام می‌شود؛ همهٔ نوشتن‌ها در همان UnitOfWork و با حفظ Savepoint/ترتیب قفل موجود هستند. کوئری‌های جدید fee برای هر تکرار placeholder یک نام و یک bind مستقل دارند.
- **وضعیت (closeout 2026-12-02):** Build برنامه و هر سه مجموعهٔ تست fake (Withdrawal/Deposit/Reversal) پاس شدند، شامل سه سناریوی جدید fee و رگرسیون `TRANSACTION_HAS_FEES`. مسیر کارمزددار در wiring عادی برنامه/HTTP همچنان فعال نیست؛ DB، Migration، HTTP و رفتار PostgreSQL تأییدنشده‌اند (fakeها محاسبات SQL یا ردیف‌های ذخیره‌شده را نمی‌آزمایند). هیچ تغییر Schema لازم نیست: `transaction_fee` و `ledger_account` موجودند و `database/CURRENT_SCHEMA.sql` در snapshot فعلی (HEAD `3424a3f`) سه جدول Migration 019 را از قبل شامل می‌شود؛ مرحلهٔ fee آن را تغییر نداد.

## 11. انتقال وجه، برگشت و ارز

انتقال داخلی در مرحله فعلی باید بین حساب‌های هم‌ارز انجام شود. تبدیل ارز نیازمند مسیر مستقل FX، قواعد نرخ تبدیل، گردکردن و ثبت‌های حسابداری مربوط است.

در انتقال:

- حساب مبدأ و مقصد، وضعیت، ارز و محدودیت‌های آن‌ها بررسی شوند.
- قواعد موجودی، مسدودی، حداقل مانده و اضافه‌برداشت رعایت شوند.
- وجه قابل برداشت باید برای اصل مبلغ و کارمزد کافی باشد.
- در صورت رد یا شکست، ثبت مالی ناقص مجاز نیست.

برگشت تراکنش، یک تراکنش جدید از نوع `REVERSAL` همراه با Journal معکوس است؛ تراکنش اصلی نباید حذف یا بازنویسی شود.

برای هر تراکنش اصلی حداکثر یک برگشت موفق مجاز است. کنترل هم‌زمانی باید از برگشت دوگانه جلوگیری کند. وضعیت `REVERSED` فقط پس از موفقیت ثبت معکوس اعمال می‌شود.

برگشت باید آثار جانبی مربوط به مسدودی، کارمزد، محدودیت‌ها و بدهی اضافه‌برداشت را نیز در نظر بگیرد.

## 12. Idempotency و هم‌زمانی

تکرار درخواست مالی، برای مثال در اثر Timeout شبکه، نباید عملیات مالی را دوباره اجرا کند.

فیلدهای ثبت‌شده در تراکنش:

- `idempotency_key`
- `request_fingerprint`
- `result_code`
- `result_message`

نام شاخص ثبت‌شده:

- `uq_transaction_api_idempotency`

قرارداد درخواست تکراری:

- همان کلید و همان محتوا باید نتیجه عملیات اولیه را بازگرداند.
- همان کلید با محتوای متفاوت باید رد شود.
- نتیجه نهایی عملیات باید قابل بازیابی باشد.
- کنترل تکرار باید در برابر درخواست‌های هم‌زمان نیز درست عمل کند.

وجود فیلد و شاخص به‌تنهایی رفتار کامل Idempotency را تضمین نمی‌کند؛ کد سرویس و آزمون‌های مناسب نیز لازم‌اند.

برای رویدادهای آزادسازی مسدودی، اگر `effective_at` در تشخیص تکرار یکسان نقش دارد، Retry باید همان زمان مؤثر درخواست اصلی را حفظ کند.

آزمون هم‌زمانی باید علاوه بر پاسخ HTTP، مانده نهایی حساب‌ها، تعداد تراکنش‌ها و Journalهای ایجادشده را بررسی کند.

**قاعده 1A برای نتیجه نامعلوم:** بستن اتصال یا restart نتیجه Commit قبلی را تعیین نمی‌کند. Retry باید با همان `idempotencyKey` انجام شود و نتیجه پایدار را از دیتابیس بازیابی کند؛ عملیات مالی خودکار با کلید جدید مجاز نیست.

## 13. مسدودی وجه (Hold)

ساختارهای ثبت‌شده:

- `account_hold`
- `account_hold_events`
- `account_hold_status`

مسدودی وجه مانع استفاده از بخشی از موجودی می‌شود و به‌خودی‌خود نباید `ledger_balance` را تغییر دهد.

وضعیت جاری مسدودی از اطلاعات اصلی آن، رویدادهای آزادسازی و زمان مؤثر به‌دست می‌آید. مبلغ فعال باید حتی پس از رسیدن زمان انقضا، بدون وابستگی به اجرای به‌موقع Job، از محاسبه مسدودی حذف شود.

اطلاعات اصلی مسدودی و رویدادهای ثبت‌شده باید تاریخچه قابل اتکا داشته باشند.

انواع ثبت‌شده آزادسازی:

- `PARTIAL_RELEASE`
- `FULL_RELEASE`
- `EXPIRY_RELEASE`
- `CANCELLATION_RELEASE`

قواعد:

- مجموع آزادسازی از مبلغ اولیه بیشتر نشود.
- آزادسازی جزئی، فقط مبلغ باقی‌مانده را کاهش دهد.
- آزادسازی کامل، انقضا و لغو از یکدیگر قابل تشخیص باشند.
- درخواست آزادسازی کلید Idempotency داشته باشد.
- کلید یکسان با محتوای متفاوت رد شود.
- آزادسازی هم‌زمان روی یک مسدودی سریالی شود.
- رویدادهای تاریخی آزادسازی تغییرناپذیر باشند.
- بستن حساب دارای مسدودی حل‌نشده طبق قواعد کسب‌وکار کنترل شود.

### قواعد جاری پیاده‌سازی Hold

- `HoldService` در `src/application/holdservice.*` شامل `createHold`، `createEvent`، `getHoldById`، `getHoldsByAccount` و `getHoldEvents` است.
- ترتیب قفل: Account → Account Balance → Account Hold؛ هم‌راستا با Deposit و Transfer.
- `AvailableForHold = ledger_balance - active holds` است و از اضافه‌برداشت برای Hold استفاده نمی‌شود.
- Hold و Event هیچ تغییری در `ledger_balance` یا `available_balance` نمی‌دهند.
- Idempotency Hold روی `account_hold` با `idempotency_key` و `request_fingerprint` و ایندکس `uq_hold_api_idempotency` انجام می‌شود.
- Idempotency Event روی `(hold_id, idempotency_key)` است و پیش از اعتبارسنجی وضعیت/مبلغ بررسی می‌شود؛ بنابراین Retry پس از `FULL_RELEASE` نیز نتیجه قبلی را برمی‌گرداند.
- زمان پیش‌فرض از `CURRENT_TIMESTAMP` دیتابیس داخل همان تراکنش خوانده و به میلی‌ثانیه Truncate می‌شود؛ زمان پیش‌فرض سرور وارد Fingerprint نمی‌شود.
- `HoldResult` و `HoldEventResult` فیلد `replayed` و Snapshot دارند؛ Snapshot پیش از Commit و داخل همان تراکنش خوانده می‌شود.
- مسیرهای Replay، Conflict، Unique Conflict با Savepoint و Trigger RETURN NULL حفظ شده‌اند. شکست `ROLLBACK TO SAVEPOINT` باعث پایان امن تراکنش می‌شود.
- اگر Trigger درج رویداد کاملاً تکراری را با `RETURN NULL` متوقف کند، سرویس باید رویداد قبلی را با `(hold_id, idempotency_key)` بازیابی و نتیجه قبلی را برگرداند.
- نگاشت خطا با SQLSTATE، `databaseText()`/`text()` و نام Constraint/Index انجام می‌شود؛ خطاهای Trigger اعتبارسنجی به `Rejected` و Immutability/ناشناخته به `Failed` نگاشت می‌شوند.
- Canonicalizer نسخه ۱ در `src/application/holdeventfingerprint.h` شامل Trim با Unicode White_Space، UTF-8 byte length، Canonical Amount، Timestamp به UTC با دقت میلی‌ثانیه و Payload با Length-Prefix است.
- `request_fingerprint`، `fingerprint_version = 1` و `effective_at_provided` در Event ذخیره می‌شوند. Metadata ناقص و Version ناشناخته Fail-Closed هستند؛ Legacy Fallback با مقایسه فیلد‌به‌فیلد حفظ شده است.
- Timestamp صریح باید Timezone داشته باشد؛ Timestamp بدون Timezone یا نامعتبر رد می‌شود. U+0000 در ورودی‌های متنی Hold و Event رد می‌شود.
- تفکیک `IDEMPOTENCY_CONFLICT` و `IDEMPOTENCY_KEY_REUSED` مطابق رفتار ثبت‌شده حفظ می‌شود.
- Hold API در دامنه مصوب خود بسته است. آزمون SQL مستقیم بخش ۸ برنامه آزمون Hold، آزمون بار، مرزهای اضافه و رویه Restore/Rollback اجرا نشده‌اند و موفق اعلام نمی‌شوند.

شرح تفصیلی اجراها، Buildها، آزمون‌های API، داده‌های آزمایشی و محدودیت‌های تاریخی در `PROJECT_HISTORY.md` بخش‌های 18.7 تا 18.16 و گزارش‌های Hold در `docs/opencode-reports/` نگهداری می‌شود.

## 14. محدودیت‌های عملیاتی حساب

محدودیت عملیاتی با مسدودی وجه یکی نیست.

محدودیت عملیاتی نوع عملیات مجاز را کنترل می‌کند؛ مسدودی وجه مبلغ مشخصی را از دسترس خارج می‌کند.

- دستورهای عدم واریز، عدم برداشت و عدم انجام هر دو باید از هم قابل تفکیک باشند.
- محدودیت‌های مستقل می‌توانند هم‌زمان وجود داشته باشند.
- لغو یک محدودیت نباید سایر محدودیت‌ها را لغو کند.
- محدودیت‌ها باید با توجه به ماهیت عملیات اعمال شوند، نه صرفاً کانال یا درخواست‌کننده.
- انتقال باید محدودیت مبدأ و مقصد را مطابق نقش آن‌ها بررسی کند.
- کارمزد و برداشت خودکار نیز باید تابع قواعد مرتبط باشند.
- برگشت و اصلاح نباید راه دورزدن محدودیت فراهم کنند.
- بستن حساب دارای دستور حل‌نشده باید طبق قواعد مربوط کنترل شود.

کامل‌بودن این بخش باید با بررسی Schema، سرویس‌ها و آزمون واقعی تأیید شود.

## 15. وضعیت حساب

وضعیت‌های حساب:

- `ACTIVE`
- `DORMANT`
- `BLOCKED`
- `CLOSED`

انتقال وضعیت باید در سرویس حساب اعتبارسنجی شود. مقدار وضعیت معتبر به‌تنهایی به معنای مجازبودن انتقال از وضعیت فعلی نیست.

برای بستن حساب باید وضعیت مانده، مسدودی‌ها و وابستگی‌های مالی بررسی شود. بستن حساب نباید اضافه‌برداشت جدید ایجاد یا بدهی موجود را پاک کند. حداقل مانده نیز نباید مانع برداشت وجوه مثبت در چارچوب مجازِ بستن حساب شود.

پس از بسته‌شدن حساب، فعال‌سازی مجدد باید تابع قواعد چرخه عمر باشد.

## 16. قراردادهای API و وضعیت تکمیل

### 16.1 APIهای تکمیل و تست‌شده — تأیید کاربر در 2026-10-28

موارد زیر به‌طور صریح از سوی کاربر به‌عنوان پیاده‌سازی‌شده و تست‌شده تأیید شده‌اند. جزئیات مسیرها از `src/web/httprouter.cpp` استخراج شده‌اند. این فهرست به معنی تأیید همه سناریوهای هم‌زمانی، خطا، Rollback یا آمادگی بهره‌برداری بانکی نیست.

| گروه API | مسیرهای ثبت‌شده در Router | وضعیت |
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
| Withdrawals | `POST /api/v1/withdrawals` | پیاده‌سازی‌شده و آزمون واقعی API در دامنه محدود؛ وابسته به تصمیم قواعد حداقل/Override و فاقد آزمون Overdraft واقعی |
| Internal Transfers | `POST /api/v1/transfers` | تکمیل و تست‌شده |
| Reversals (برگشت واریز) | `POST /api/v1/transactions/{id}/reversals` | پیاده‌سازی‌شده و آزمون واقعی API در دامنه محدود (فقط برگشت کامل واریز بدون کارمزد)؛ برگشت برداشت/انتقال/جزئی و واریز دارای کارمزد خارج از دامنه. هستهٔ داخلی برگشت کامل برداشت در `ReversalService::reverseWithdrawal` با پیش‌شرط صریح تأیید صلاحیت از فراخوانندهٔ داخلی پیاده شده، اما از این مسیر HTTP قابل‌فراخوانی نیست و مسیر HTTP همچنان فقط واریز را می‌پذیرد |

**محدودیت شواهد:** History حاوی گزارش جزئی برخی تست‌ها است، اما خروجی کامل همه تست‌های مورد تأیید کاربر، مخصوصاً گروه‌های جغرافیا و شعب و آخرین تست Transfer، در این فایل ثبت نشده است. هنگام اجرای دوباره تست‌ها، تاریخ، SHA، دیتابیس، درخواست، پاسخ و کنترل مانده/Journal به History اضافه شود. از این کمبود مستندات نباید نتیجه گرفت APIها تست نشده‌اند؛ وضعیت تکمیل و تست آن‌ها طبق تأیید کاربر پذیرفته شده است.

### 16.1.1 Hold API

| گروه API | مسیرهای ثبت‌شده در Router | وضعیت |
|---|---|---|
| Holds | `POST /api/v1/holds`؛ `GET /api/v1/holds/{id}`؛ `GET /api/v1/holds?accountId={id}`؛ `POST /api/v1/holds/{id}/events`؛ `GET /api/v1/holds/{id}/events` | پیاده‌سازی و آزمون API در دامنه مصوب؛ بسته‌شده |

جزئیات آزمون‌های Hold، هم‌زمانی، Legacy Retry، Expiry/Cancellation و داده‌های آزمایشی در `PROJECT_HISTORY.md` بخش‌های 18.14 و 18.15 و `opencode-reports/HOLD_018_COREBANKING_TEST_PLAN.md` نگهداری می‌شود.

### 16.2 مسیرهای موجود در Router که تست مستقیمشان در History ثبت نشده است

این مسیرها در Router متصل به Controller هستند، اما سند تاریخچه فعلی شواهد کافی از اجرای تست HTTP مستقیم و کامل آن‌ها ندارد. بنابراین آن‌ها را «API مفقود» نمی‌دانیم؛ فقط لازم است شواهد آزمونشان ثبت یا تأیید شود.

**Provinces**

- `POST /api/v1/provinces`
- `GET /api/v1/provinces`
- `GET /api/v1/provinces/{id}`

**Account Types**

- `POST /api/v1/account-types`
- `GET /api/v1/account-types` با فیلترهای `status` و `currencyId`
- `GET /api/v1/account-types/{id}`
- `PATCH /api/v1/account-types/{id}/status`

**Product–Ledger Mappings**

- `POST /api/v1/product-ledger-mappings`
- `GET /api/v1/product-ledger-mappings` با فیلترهای `status`، `productId` و `ledgerAccountId`
- `GET /api/v1/product-ledger-mappings/{id}`
- `PATCH /api/v1/product-ledger-mappings/{id}/status`
- `PATCH /api/v1/product-ledger-mappings/{id}/effective-to`

History استفاده از یک نگاشت فعال در آزمون افتتاح حساب را ثبت می‌کند؛ این موضوع به‌تنهایی همه endpointهای مدیریت نگاشت را پوشش نمی‌دهد.

### 16.3 فیلترهای APIهای موجود

- Products: `status`، `accountTypeId`، `currencyId`.
- Ledger Accounts: `status`، `category`، `currencyId`.
- Account Types: `status`، `currencyId`.
- Product–Ledger Mappings: `status`، `productId`، `ledgerAccountId`.
- Customers: پارامتر `nationalId` برای مسیر `GET /api/v1/customers` اجباری است.
- Holds: پارامتر `accountId` برای مسیر `GET /api/v1/holds` اجباری است.

فیلدهای شناخته‌شده ایجاد محصول: `code`، `name`، `accountTypeId`، `currencyId`، `effectiveFrom` و `effectiveTo`؛ مقدار `effectiveTo` می‌تواند `null` باشد. برای افتتاح حساب، فیلدهای `productId`، `openingBranchId` و `ownerCustomerIds` ثبت شده‌اند. قرارداد کامل body و پاسخ باید در صورت تغییر از Controller مربوطه استخراج شود؛ این فهرست جایگزین قرارداد کامل JSON نیست.

### 16.4 مسیرهایی که در Router فعلی مشاهده نشده‌اند

در `src/web/httprouter.cpp` بررسی‌شده، مسیر HTTP مستقیمی برای موارد زیر وجود ندارد؛ وجود جدول، Migration یا منطق داخلی را نباید با وجود API اشتباه گرفت:

- دریافت مانده حساب از مسیر اختصاصی.
- دریافت فهرست/جزئیات تراکنش و Journal.
- مدیریت قواعد مانده محصول (`product_balance_rule`) و Override سطح حساب (`account_balance_rule_override`) از طریق endpoint مستقل.
- مدیریت روابط حساب، مالکیت و اختیارات/مجوزهای صاحبان حساب از طریق endpoint مستقل.
- مدیریت محدودیت‌های عملیاتی حساب از طریق endpoint مستقل.

اگر بخشی از این موارد در مرحله بعدی موردنیاز باشد، ابتدا باید قرارداد endpoint، دسترسی‌ها، تراکنش اتمیک و قواعد حسابداری طراحی شود؛ مسیرهای پیشنهادی را بدون تأیید به‌عنوان قرارداد فعلی معرفی نکنید.

### 16.5 الزامات مشترک عملیات مالی

- اعتبارسنجی داده و وضعیت حساب قبل از ثبت مالی.
- پاسخ سازگار با نتیجه واقعی تراکنش.
- عدم تغییر مستقیم مانده از مسیر API.
- Idempotency، شامل رفتار کلید یکسان با payload متفاوت.
- ثبت اتمیک Transaction، Journal و تغییر مانده‌ها.
- رعایت ارز، حداقل مانده، Holdها، اضافه‌برداشت و محدودیت‌های معتبر.
- کنترل حسابداری با توازن Debit/Credit و تطبیق `ledger_account_balance`.
- پاسخ خطای پایدار در حالت پیکربندی‌نشدن سرویس وابسته؛ خطا نباید به ثبت جزئی منجر شود.

وجود route به‌تنهایی اثبات‌کننده صحت منطق Service/Repository یا پوشش کامل همه سناریوها نیست. در عین حال، طبق تأیید کاربر، گروه‌های بخش 16.1 از نظر پیاده‌سازی و تست API تکمیل شده‌اند؛ کارهای باقی‌مانده در بخش 18 مربوط به APIهای مالی هنوز route نشده، هم‌ترازی سرویس‌های مالی قدیمی با Schema جدید و پوشش جامع سناریوهای ایمنی/یکپارچگی است.

### 16.6 مرز attribution توسعه‌ای عامل `test` (2026-12-15)

- **حالت:** فقط توسعه‌ای و **OFF پیش‌فرض**. فعال‌سازی با گزینهٔ CMake با نام `COREBANKING_ENABLE_DEVELOPMENT_TEST_ACTOR_ATTRIBUTION` (پیش‌فرض `OFF`) است که فقط برای هدف `CoreBanking` ماکروی `COREBANKING_ENABLE_DEVELOPMENT_TEST_ACTOR_ATTRIBUTION=1` را تعریف می‌کند؛ `main.cpp` با `#if defined(...)` مقدار `kEnableDevelopmentTestActorAttribution` را تعیین می‌کند. با OFF هیچ resolver ساخته نمی‌شود و رفتار همهٔ مسیرها legacy می‌ماند.
- **فعال/غیرفعال کردن (ساخت محلی):** در Qt Creator: `Projects → Build Settings → CMake` و افزودن `COREBANKING_ENABLE_DEVELOPMENT_TEST_ACTOR_ATTRIBUTION=ON` (برای خاموش‌کردن: `=OFF` یا حذف). معادل خط فرمان برای فعال‌سازی: `cmake -DCOREBANKING_ENABLE_DEVELOPMENT_TEST_ACTOR_ATTRIBUTION=ON /home/it4850/Projects/build-CoreBanking-Desktop-Debug` و سپس `cmake --build /home/it4850/Projects/build-CoreBanking-Desktop-Debug -j2`؛ برای غیرفعال‌سازی همان دستور با `=OFF`. **پس از تغییر گزینه، rebuild لازم است.** هیچ preset فعالی commit نمی‌شود و پیش‌فرض `OFF` می‌ماند.
- **دامنه:** فقط مسیرهای ایجاد تراکنش مالی — `POST /api/v1/deposits`، `POST /api/v1/withdrawals`، `POST /api/v1/transfers` و `POST /api/v1/transactions/{id}/reversals`. مسیرهای خواندنی و غیرمالی دست‌نخورده‌اند. بازکردن حساب تراکنش مالی نمی‌سازد و attribution نمی‌گیرد.
- **جداسازی از authorization:** پارامتر `attribution` کاملاً از پارامتر `actor` مجوزدهی جدا است. `DepositService` مسیر `actor` را با قرارداد fail-closed قبلی (نیاز به decider و تصمیم `Allowed`) حفظ می‌کند، اما مسیر attribution را بدون مشورت با decider ذخیره می‌کند و هرگز نتیجهٔ عملیات، idempotency یا قواعد مالی را تغییر نمی‌دهد.
- **مرز قابل‌جایگزینی:** `HttpBoundary::resolveFinancialIdentity` تنها نقطهٔ اتصال resolver است و از `IActorContextResolver` و `TestActorContextResolver` موجود استفاده می‌کند؛ جایگزینی با resolver هویت مورد اعتماد آینده فقط از همین نقطه انجام می‌شود.
- **عدم fallback:** عامل `test` هرگز از هدر/بدنه/query خوانده نمی‌شود و هنگام نبود/شکست احراز هویت به‌عنوان fallback انتخاب نمی‌شود. حالت OFF هیچ هویتی نمی‌سازد.
- **محدودیت:** مبنا فقط peer سوکت و حضور هدر `Authorization` است؛ proxy محلی می‌تواند loopback دیده شود، لذا این حالت فقط برای توسعهٔ محلی مستقیم است. عامل `test` فقط attribution است و هیچ مجوز/مالکیت/binding نمی‌گیرد. **هشدار:** build با گزینهٔ ON فقط برای توسعهٔ محلی است؛ آن را deploy نکنید و پشت reverse proxy یا tunnelی که ترافیک راه‌دور را loopback نشان می‌دهد اجرا نکنید.

## 17. Migrationها و تغییرات Schema

Migrationهای تاریخی شناخته‌شده:

- `001_geography_currency.sql`
- `002_remove_legacy_tables.sql`
- `003_customer.sql`
- `004_customer_number_and_indexes.sql`
- `005_account_product_ledger.sql`
- `006_account_relationships.sql`
- `007_balances.sql`
- `008_transaction.sql`
- `009_journal.sql`
- `010_financial_consistency.sql`
- `011_city_code_global_unique.sql`
- `012_product_ledger_mapping.sql`
- `013_account_type_serial.sql`
- `014_product_balance_rules.sql`
- `015_account_holds.sql`
- `016_allow_overdraft_balances.sql`
- `017_hold_idempotency.sql`
- `018_hold_event_fingerprint.sql`
- `019_withdrawal_overdraft_policy.sql`
- `020_transaction_actor.sql`
- `021_audit_event.sql`

این فهرست سابقه تغییرات است؛ وضعیت اعمال Migration در هر محیط باید جداگانه تأیید شود. جزئیات اجرا، تاریخ و اشیای هر Migration در `PROJECT_HISTORY.md` بخش 3 و گزارش‌های Hold نگهداری می‌شود.

- Migration 015 ساختار مسدودی و Triggerهای مربوط را تعریف می‌کند. طبق سابقه در 2026-10-24 روی دیتابیس اصلی محلی اجرا شده است.
- Migration 016 تغییرات مانده قابل برداشت و Idempotency تراکنش را تعریف می‌کند؛ طبق سابقه اجرا شده است. جزئیات قطعی باید با فایل Migration و Schema جاری تطبیق داده شود.
- Migration 017 ستون‌های Idempotency Hold و ایندکس `uq_hold_api_idempotency` را اضافه می‌کند؛ اجرای موفق در 2026-11-01 تأیید شده است.
- Migration 018 ستون‌های Metadata، Constraintها، توابع Canonicalization و Trigger جدید Event را اضافه می‌کند؛ اجرای موفق با COMMIT در 2026-11-11 تأیید شده، `CURRENT_SCHEMA.sql` از دیتابیس واقعی به‌روز شده و دامپ پیش از 018 در `database/backups` موجود است.
- Migration 019 سه جدول سیاست اضافه‌برداشت فقط‌برداشت (`product_overdraft_activation`، `product_overdraft_policy`، `account_overdraft_grant`) و Trigger/Constraintهای آن را اضافه می‌کند؛ روی دیتابیس توسعه اعمال و در برابر catalogها تأیید شده است. `database/CURRENT_SCHEMA.sql` در snapshot فعلی (HEAD `3424a3f`) این سه جدول و Trigger/Constraintهای نگهبان آن‌ها را شامل می‌شود و در مرحلهٔ Fee Service v1 تغییر نکرد.
- Migration 020 سه ستون `actor_identity_namespace`، `actor_kind` و `actor_id` را به `public."transaction"` اضافه می‌کند؛ هر سه nullable‌اند، هیچ backfill انجام نشده و دو قید `transaction_actor_all_or_none_chk` و `transaction_actor_values_chk` اعمال می‌شوند. روی دیتابیس توسعه اعمال شد و وجود آن با پرس‌وجوهای فقط‌خواندنی تأیید شد؛ `database/CURRENT_SCHEMA.sql` جداگانه با تعریف Migration تطبیق داده شد.
- Migration 021 جدول `public.audit_event`، Sequence هویت `audit_event_id_seq`، کلید اصلی و ایندکس `audit_event_resource_history_idx` را می‌سازد. روی دیتابیس توسعه اعمال شد و وجود جدول و ایندکس با پرس‌وجوهای فقط‌خواندنی تأیید شد؛ `database/CURRENT_SCHEMA.sql` جداگانه با تعریف Migration تطبیق داده شد و این تطبیق تأیید مالکیت یا مجوزها نیست. مالک جدول `corebanking` و مجوز مستقیم `corebanking_reader` فقط `SELECT` است. **مورد باز:** `REVOKE` از `PUBLIC` دسترسی نقش مالک `corebanking` را به `INSERT` محدود نمی‌کند؛ پیش از فعال‌سازی نوشتن حسابرسی از برنامه، نقش اجرایی نویسنده باید غیرمالک باشد و روی `audit_event` فقط مجوز مؤثر `INSERT` داشته باشد. این شرط هنوز برآورده نشده است.

## 18. وضعیت قابلیت‌ها و کارهای باقی‌مانده

### 18.1 APIهای تکمیل و تست‌شده

طبق تأیید صریح کاربر در 2026-10-28: Health، Countries، Currencies، Cities، Branches، Customers، Products، Ledger Accounts، Account Opening، Account Status، Deposits و Internal Transfers پیاده‌سازی و تست شده‌اند. مسیرهای HTTP آن‌ها در بخش 16.1 فهرست شده‌اند. این تأیید، انجام تست API را مشخص می‌کند، نه تکمیل همه تست‌های هم‌زمانی/بار و نه آماده‌بودن برای بانکداری واقعی.

Hold API نیز پس از اجرای Migration 018 و آزمون یکپارچه‌سازی API در 2026-11-11 در دامنه مصوب خود بسته شد؛ جزئیات در History بخش‌های 18.14 و 18.15 و گزارش‌های Hold آمده است.

### 18.2 مسیرهای پیاده‌سازی‌شده با شواهد آزمون ناکافی در سند

- Province API.
- Account Type API.
- Product–Ledger Mapping API: کاربرد نگاشت در تست افتتاح حساب ثبت شده، اما آزمون مستقیم همه عملیات مدیریت نگاشت در History مستند نیست.

برای این موارد، کد route وجود دارد؛ ابتدا شواهد آزمون موجود بررسی شود و فقط اگر تست واقعاً اجرا نشده بود، تست HTTP اضافه شود. پیاده‌سازی مجدد بدون نیاز انجام نشود.

### 18.3 قابلیت‌های/APIهای باقی‌مانده

1. **Withdrawal API:** `POST /api/v1/withdrawals` پیاده‌سازی و آزمون واقعی شده است (موفق، Replay، Conflict، موجودی ناکافی، Hold، حساب CLOSED/ناموجود، مبلغ نامعتبر). ثبت: بدهکار سپرده مشتری / بستانکار سرفصل تسویه، در همان UoW. سیاست حداقل مانده قطعی و اعمال‌شده است: `MAX(product_minimum, account_override_minimum)` با Override فقط افزایش‌دهنده. اضافه‌برداشت (2026-11-28) تا سقف مؤثر مجاز شد و ماندهٔ منفی همان سرفصل سپرده است؛ ناوردای `debit - credit <= 0` روی سرفصل مشترک با قفل سطر و NUMERIC بررسی می‌شود. محدودیت‌های باز: آزمون HTTP مالی اضافه‌برداشت روی `corebanking` (نیازمند تأیید جداگانه و Rule اضافه‌برداشت؛ جدول‌های Rule/Override خالی‌اند)، Rule واقعی PostgreSQL، هم‌زمانی واقعی و Fault Injection اجرا نشده‌اند؛ فرمول minimum در Transfer طبق گزارش T1 هم‌تراز شده است؛ آزمون یکپارچه Query تولیدی و بازبینی ایمنی Commit/Rollback همچنان باقی است.
2. **Reversal API:** `POST /api/v1/transactions/{id}/reversals` پیاده‌سازی و آزمون واقعی شده است، اما فقط در دامنهٔ **برگشت کاملِ واریز `COMPLETED` بدون کارمزد**. برگشت، تراکنش `REVERSAL` جدید با `reverses_transaction_id` و Journal معکوس می‌سازد، تراکنش اصلی را حذف/بازنویسی نمی‌کند و پس از ثبت کامل، اصلی را `REVERSED` می‌کند. **بیرون از دامنه:** برگشت برداشت، برگشت انتقال، برگشت جزئی و برگشت واریز دارای کارمزد. هستهٔ داخلی برگشت کامل برداشت (`ReversalService::reverseWithdrawal`) با قرارداد جدید `findSettlementLedgerById` و **پیش‌شرط صریح تأیید صلاحیت از فراخوانندهٔ داخلی برای همان شناسهٔ برداشت** پیاده و با fake UoW لینک/اجرا شده است (شکل Journal صرفاً اعتبارسنجی حسابداری است و مدرک عدم مصرف اضافه‌برداشت نیست)، اما از این مسیر HTTP فعال نیست و مسیر HTTP همچنان فقط واریز را می‌پذیرد. همچنین کف مانده فعال، هم‌زمانی واقعی دیتابیس، Fault Injection و Rollback/Commit نامشخص آزمون نشده‌اند.
3. **Balance/Transaction/Journal read APIs:** پرس‌وجوی خواندنی یک تراکنش با `GET /api/v1/transactions/{transactionId}` (History 18.42)، یک سند با `GET /api/v1/journals/{journalId}` (History 18.41) و دفتر کلِ صفحه‌بندی‌شده با `GET /api/v1/ledger-accounts/{ledgerAccountId}/entries` (History 18.43) فعال شده‌اند. endpoint اختصاصی برای دریافت مانده در Router فعلی دیده نشده است؛ مشخص شود برای کلاینت/عملیات لازم است یا خیر.
4. **چرخه اضافه‌برداشت:** در Withdrawal، اضافه‌برداشت به‌صورت ماندهٔ منفی همان سرفصل سپرده (بدون سرفصل جدا) پیاده شده است. تسویه/بازپرداخت بدهی، ثبت جداگانهٔ مطالبات بانک، و مسیر Transfer نیازمند تسویه همچنان تکمیل/تأیید نشده‌اند؛ Transfer با `OVERDRAFT_SETTLEMENT_NOT_CONFIGURED` رد می‌شود.
5. **مانده قابل برداشت:** حفظ فرمول مفهومی `ledger_balance - active_holds + remaining_overdraft_limit` در تمام مسیرهای مالی لازم است؛ صرف ذخیره شدن `available_balance` کافی نیست و این Cache برای تصمیم مالی جدید قابل اتکا نیست.
6. **Reconciliation:** تطبیق `account_balance`، تراکنش، Journal و `ledger_account_balance` و بررسی ناورداهای مالی باید پوشش جامع داشته باشد.
7. **بازنویسی/هم‌ترازی سرویس‌های مالی قدیمی:** سرویس‌ها و Repositoryهای قدیمی مربوط به مانده حساب، تراکنش و ثبت دفتر کل را با Schema و قواعد بازطراحی‌شده هماهنگ یا در صورت لزوم بازنویسی کنید. کد قدیمی نباید مرجع معماری جدید فرض شود؛ سازگاری آن باید با `database/CURRENT_SCHEMA.sql`، قواعد Hold، Idempotency، Journal و اضافه‌برداشت اثبات شود. زیرمرحله‌های 1A، 1B.1، 1C.1 و 1C.2 مسیر Transaction/Idempotency، Balance، Journal/Ledger، Account currency lookup/row lock و Hold row lock در Deposit را به زیرساخت جدید منتقل کرده‌اند؛ Transfer، HoldService و سایر سرویس‌ها هنوز در دامنه این بازنویسی باقی مانده‌اند.
8. **تست‌های تکمیلی مالی:** آزمون رقابت هم‌زمان، کلید Idempotency تکراری با محتوای متفاوت، rollback در نقاط شکست، موجودی ناکافی، و اطمینان از عدم ایجاد Transaction/Journal تکراری.
9. **قواعد دسترسی و محدودیت‌ها:** بررسی شود وضعیت حساب، رابطه مالکیت/اختیار و محدودیت عملیاتی در تمام عملیات مالی اثر می‌گذارند؛ API مستقل برخی تنظیمات در Router دیده نمی‌شود.
10. **شواهد تست‌ها:** تاریخ، SHA، دیتابیس، درخواست/پاسخ و نتیجه بررسی مانده/Journal برای APIهای تأییدشده و به‌خصوص آخرین تست Transfer در History کامل شود.

### 18.4 اصول وضعیت‌دهی

- **تصمیم طراحی:** قاعده کسب‌وکار تصویب شده است.
- **پیاده‌سازی‌شده:** کد قابلیت وجود دارد.
- **تست API تأییدشده:** تست HTTP/عملکرد API اجرا شده و وضعیت آن از سوی کاربر یا شواهد آزمون تأیید شده است.
- **تست‌شده روی دیتابیس اصلی:** فقط وقتی نام محیط و نتیجه واقعی روشن باشد این برچسب استفاده شود.
- **آزمون جامع مالی:** سناریوهای شکست، هم‌زمانی، Idempotency و تطبیق دفتر کل نیز پوشش داده شده‌اند.
- **آماده بهره‌برداری:** فقط پس از بررسی جامع مالی، امنیتی، عملیاتی، هم‌زمانی و آزمون‌های مرتبط؛ API تست‌شده لزوماً آماده بهره‌برداری نیست.

### 18.5 وضعیت و پذیرش محدود 1A

- `UnitOfWork` در `src/infrastructure/unitofwork.h` و `.cpp` اضافه شده است. مالک `begin/commit/rollback` لایه Use Case است؛ `TransactionService` و Repositoryها Commit مستقل ندارند.
- شکست `commit` به‌صورت `CommitOutcomeUnknown` نگهداری می‌شود. پس از آن هیچ Rollback خودکاری انجام نمی‌شود. شکست Rollback به وضعیت مستقل `RollbackFailed` می‌رود و Retry خودکار ندارد.
- `RolledBack` فقط پس از موفقیت واقعی rollback ثبت می‌شود.
- پس از `CommitOutcomeUnknown`، `RollbackFailed` یا شکست BEGIN روی اتصال باز، اتصال مشترک در مرز امن بسته می‌شود و بدون بازگشایی خودکار بسته می‌ماند؛ دسترسی دیتابیس سرویس تا restart متوقف می‌شود. این fail-closed موقت است، نه معماری نهایی.
- مدل `Transaction` در `src/domain/transaction.*` بازنویسی شد: `REJECTED`، فیلدهای Idempotency/نتیجه و جدول انتقال مجاز `INITIATED -> PROCESSING -> COMPLETED/REJECTED`.
- در مسیر Deposit فقط زنجیره `INITIATED -> PROCESSING -> COMPLETED/REJECTED` استفاده می‌شود؛ مدل Domain همچنان جدول انتقال بخش 10 (شامل `INITIATED -> CANCELLED`) را حفظ می‌کند. این تفکیک برای رفع ابهام مستنداتی است و رفتار جدیدی ایجاد نمی‌کند.
- `TransactionRepository` و `ITransactionRepository` بازنویسی شدند: Lookup و Find با نتیجه Typed، تبدیل وضعیت/نوع/کانال به‌صورت Fail-Closed و Update وضعیت با Expected Status.
- `TransactionService` در `src/application/transactionservice.*` اضافه شد: Advisory Lock روی کلید API، Lookup پیش از اعتبارسنجی شرایط متغیر حساب، ایجاد `INITIATED` و انتقال به `PROCESSING`، تکمیل و رد.
- `DepositService` فقط برای Transaction و Idempotency از زیرساخت جدید استفاده می‌کند. SQL مربوط به Balance، Journal، TransactionEntry، LedgerBalance و بررسی توازن در این مرحله بازنویسی نشد.
- الگوریتم Fingerprint، Canonicalization، دامنه Idempotency و قرارداد HTTP فعلی Deposit تغییر نکرد. Retry کلیدهای ثبت‌شده پیش از این مرحله نیز آزموده شد.
- 1A در دامنه محدود پذیرفته شده است. گزارش: [1A_ACCEPTANCE_WITH_LIMITATIONS.md](opencode-reports/1A_ACCEPTANCE_WITH_LIMITATIONS.md).
- محدودیت‌های باز: رفتار واقعی QPSQL/PostgreSQL در قطع ارتباط و Retry پس از Commit نامعلوم آزموده نشده؛ آزمون قطعی Rollback میانی بدون Fault Injection انجام نشد؛ آزمون «هم‌زمانی» به دلیل سرور تک‌ریسمانی و Connection مشترک، هم‌پوشانی واقعی دو تراکنش دیتابیس را اثبات نمی‌کند.
- مسیرهای legacy (Transfer/Hold/AccountOpening/AccountService و چند Repository) خارج از اصلاح 1A هستند و ریسک مشترک اتصال دارند.
- `available_balance` همچنان Cache کهنه‌شونده است و در 1A تصمیم مالی جدیدی بر آن بنا نشد.
- شکاف قفل قواعد مؤثر ناموجود برای مرحله Balance باز باقی است: `FOR SHARE` فقط ردیف موجود را قفل می‌کند و اگر Override یا قاعده مؤثر موجود نباشد، Exclusion Constraint به‌تنهایی مانع درج قاعده جدید مؤثر نمی‌شود. این موضوع پیش از Balance Slice باید تعیین تکلیف شود.
- پذیرش محدود 1A معادل آمادگی کامل برای بهره‌برداری بانکی نیست. 1B و Balance Slice شروع نشده‌اند.

#### 1A.1 — انتقال قرارداد Transaction/UoW — 2026-11-12

- `ITransactionRepository` به `src/application/contracts/` منتقل شد و `TransactionService` به همان قرارداد Application وابسته است.
- `ITransactionUnitOfWork` و `ITransactionUnitOfWorkFactory` در Application تعریف شدند؛ `UnitOfWork` و `UnitOfWorkFactory` پیاده‌سازی Infrastructure هستند.
- هر فراخوانی Deposit یک UnitOfWork مستقل از factory می‌گیرد؛ `TransactionRepository` همان scope و همان Connection/تراکنش را استفاده می‌کند.
- `DepositService` دیگر `UnitOfWork` یا `TransactionRepository` concrete نمی‌سازد و `database()` از قرارداد UoW حذف شده است.
- SQL مربوط به `transaction_entry` با همان SQL، پارامترها و ترتیب قبلی به `TransactionRepository` منتقل شد.
- قرارداد جدید Transaction/UoW از `OperationError` امن استفاده می‌کند؛ کدهای API حفظ شده‌اند و متن خام SQL در این قراردادها نشت نمی‌کند.
- رفتار F1/F2 حفظ شده است: `CommitOutcomeUnknown` و `RollbackFailed` جدا، بدون rollback خودکار پس از commit ناموفق، و fail-closed فعلی.
- انتقالی تا 1C: `QSqlDatabase` تزریق‌شده و SQLهای Balance/Journal در آن مرحله در `DepositService` باقی ماندند. در 1B.1 بخش Balance و در 1C.1 بخش Journal/Ledger خارج شدند؛ `QSqlDatabase` انتقالی فقط برای Account/Hold/currency SQL باقی است.

#### 1B.1 — استخراج ساختاری Balance از Deposit — 2026-11-13

- `IBalanceRepository` و مدل‌های `BalanceAccountSnapshot`/`BalanceSnapshotResult` در `src/application/contracts/ibalancerepository.h` تعریف شدند. قرارداد هیچ `QSqlDatabase`، `QSqlQuery`، SQL یا متن خام خطای دیتابیس منتشر نمی‌کند.
- `BalanceRepository` در `src/infrastructure/repository/balancerepository.*` سه عملیات موردنیاز Deposit را پیاده‌سازی می‌کند: قفل ردیف `account_balance`، خواندن Snapshot قفل‌شده ورودی‌های محاسبه موجودی، و اعمال افزایش واریز روی `account_balance`.
- `balances()` به `ITransactionUnitOfWork` اضافه شد. `UnitOfWork` همان `QSqlDatabase` و همان scope را به `BalanceRepository` می‌دهد؛ Connection یا تراکنش مستقل ایجاد نشد.
- `DepositService` فقط از `IBalanceRepository` استفاده می‌کند و SQLهای Balance از آن خارج شدند. اعتبارسنجی‌ها و شاخه‌های تصمیم Use Case در Deposit باقی ماندند.
- SQL، bindها، ترتیب Queryها و قفل‌ها، `CURRENT_TIMESTAMP`/`CURRENT_DATE`، precision رشته‌ای NUMERIC و فرمول فعلی `available_balance` تغییر نکردند. `available_balance` کش‌شده جایگزین منبع محاسبه نشد.
- متن خام خطاهای Balance با پیام‌های امن ثابت جایگزین شد؛ کدهای API مانند `ACCOUNT_BALANCE_LOCK_FAILED`، `ACCOUNT_LOCK_OR_READ_FAILED` و `ACCOUNT_BALANCE_UPDATE_FAILED` حفظ شدند.
- خارج از دامنه و بدون تغییر: Journal، Transfer، HoldService و مسیرهای نوشتن Hold، Schema/Migration/داده، معیارهای Domain و شکاف هم‌زمانی قواعد مؤثر.
- این مرحله تکمیل 1B، رفع race یا تکمیل معماری Deposit نیست. جزئیات آزمون‌ها و محدودیت‌ها در `PROJECT_HISTORY.md` بخش 18.21 آمده است.

#### 1C.1 — استخراج ساختاری Journal/Ledger از Deposit — 2026-11-13

- `IJournalRepository` و مدل‌های نتیجه آن در `src/application/contracts/ijournalrepository.h` تعریف شدند. قرارداد هیچ `QSqlDatabase`، `QSqlQuery`، SQL یا متن خام خطای دیتابیس منتشر نمی‌کند.
- `JournalRepository` در `src/infrastructure/repository/journalrepository.*` عملیات واقعی Deposit را پیاده‌سازی می‌کند: lookup سرفصل تسویه با `FOR SHARE`، مقداردهی اولیه `ledger_account_balance`، قفل ردیف‌های Ledger، ایجاد Journal پیش‌نویس، درج دو سطر Journal، خواندن توازن، به‌روزرسانی تجمعی Ledger و posting مشروط.
- `journals()` به `ITransactionUnitOfWork` اضافه شد. `UnitOfWork` همان `QSqlDatabase` و همان scope را به `JournalRepository` می‌دهد؛ Connection یا تراکنش مستقل ایجاد نشد.
- SQL، bindها، ترتیب عملیات و قفل‌ها، `CURRENT_DATE`/`CURRENT_TIMESTAMP`، ترتیب debit/credit و precision NUMERIC حفظ شدند.
- شاخه‌های تصمیم Use Case در Deposit باقی ماندند: رد حساب/سرفصل، بررسی تعداد ردیف‌های قفل‌شده، توازن دو سطری و نگاشت کدهای خطا.
- متن خام خطاهای Journal/Ledger با پیام‌های امن ثابت جایگزین شد؛ کدهای API حفظ شدند. جزئیات نگاشت در `PROJECT_HISTORY.md` بخش 18.22 آمده است.
- SQLهای باقی‌مانده در آن مرحله: Account currency lookup، Account row lock و Hold row lock. این سه مورد در 1C.2 منتقل شدند و `QSqlDatabase`/Qt SQL از Deposit حذف شد.
- خارج از دامنه و بدون تغییر: Domain invariants جدید، Transfer، HoldService و مسیرهای نوشتن Hold، Schema/Migration/داده، زمان مرجع، isolation و شکاف هم‌زمانی قواعد مؤثر.
- این مرحله تکمیل کل 1B/1C، رفع race یا آمادگی عملیاتی بانکی نیست.

#### 1C.2 — بسته نهایی استخراج persistence از Deposit — 2026-11-13

- `IAccountStateRepository` در Application برای Account currency lookup و Account row lock و `IHoldRepository` برای Hold row lock تعریف شدند. قراردادها SQL، `QSqlDatabase`، `QSqlQuery` یا خطای خام دیتابیس منتشر نمی‌کنند.
- `AccountStateRepository` و `HoldRepository` در Infrastructure همان SQL، bindها، ترتیب و طول عمر قفل‌های قبلی را حفظ می‌کنند.
- `accounts()` و `holds()` به `ITransactionUnitOfWork` اضافه شدند؛ هر دو Repository متعلق به همان UoW و همان Connection هستند. `begin/commit/rollback` فقط تحت UoW باقی ماند.
- `DepositService` دیگر هیچ SQL اجرایی، `QSqlDatabase`، `QSqlQuery`، `QSqlError` یا include مستقیم Infrastructure ندارد. تشخیص `DATABASE_UNAVAILABLE` از طریق `ITransactionUnitOfWorkFactory::isConnectionAvailable()` انجام می‌شود تا کد API و ترتیب کنترل قبلی حفظ شود.
- ترتیب کامل عملیات و قفل‌ها، fingerprint/canonicalization/replay/conflict/retry، F1/F2، `CommitOutcomeUnknown`، عدم rollback پس از commit نامعلوم و fail-closed حفظ شدند.
- متن خام خطاهای Account/Hold با پیام‌های امن ثابت جایگزین شد؛ کدهای API حفظ شدند. جزئیات نگاشت در `PROJECT_HISTORY.md` بخش 18.23 آمده است.
- این مرحله استخراج ساختاری است و Domain rules، رفع race، زمان مرجع، محاسبات دقیق یا آمادگی عملیاتی بانکی را تکمیل نمی‌کند.

شرح تفصیلی اجرای 1A، 1A.1، 1B.1، 1C.1 و 1C.2 و شواهد آن در `PROJECT_HISTORY.md` بخش‌های 18.17، 18.18، 18.20، 18.21، 18.22 و 18.23 نگهداری می‌شود.

### 18.6 قرارداد توکن Keycloak برای تولید — مستندسازی آمادگی (2026-12-15)

**وضعیت:** این بخش قرارداد پیشنهادی، اصلاح محل بررسی نوع توکن، و شکاف‌های تأییدنشده را ثبت می‌کند. بررسی نوع توکن اکنون از payload امضاشده انجام می‌شود و با آزمون آفلاین تأیید شده است؛ `AccessTokenValidator` همچنان unwired است و **سازگاری با توکن واقعی Keycloak تأییدنشده** باقی می‌ماند، چون هیچ realm مستقر و هیچ شاهد توکن واقعی در دسترس نیست. نسخهٔ مستندات رسمی بررسی‌شده **Keycloak 26.8.2** است؛ نسخه، URL و تنظیمات محیط تولید ناشناخته‌اند و نباید حدس زده شوند. هیچ wiring، HTTP، دیتابیس، principal/binding یا Migration در این مرحله تغییر نکرد. وضعیت actor/audit واریز بدون تغییر و همچنان **Implemented; not verified through the API against the main database** است.

**مبنا:** `src/application/accesstokenvalidator.h/.cpp`، `src/application/contracts/iaccesstokenvalidator.h`، `tests/access_token_validator_test.cpp`، و مستندات رسمی Keycloak 26.8.2 (Server Administration Guide: OIDC endpoints/discovery، audience support، service accounts، token exchange، key rotation/passive keys، session revocation). این بخش تصمیم جدیدی را «اعمال‌شده» اعلام نمی‌کند.

#### 18.6.1 واقعیت‌های تأییدشده از پیاده‌سازی فعلی

- فقط compact JWT سه‌بخشی با `alg=RS256` پذیرفته می‌شود؛ `none`، `HS256` و سایر الگوریتم‌ها رد می‌شوند.
- کلید فقط از map صریح `kid -> PEM` انتخاب می‌شود. هیچ discovery، JWKS، `jku`، `x5u`، `jwk` یا URL/metadata از توکن خوانده یا fetch نمی‌شود.
- `iss` باید دقیقاً برابر issuer پیکربندی‌شده باشد؛ `aud` به‌صورت string یا array و شامل audience پیکربندی‌شده؛ `azp` دقیقاً برابر sign-in client؛ `sub` رشتهٔ غیرblank؛ `exp` الزامی و معتبر؛ `nbf` و `iat` در صورت وجود عددی و بررسی‌شده.
- اعتبارسنج پس از تأیید امضا، **payload `typ`** را می‌خواند و دقیقاً `Bearer` می‌خواهد؛ `typ=ID` را `IdTokenRejected` و غایب/غیررشته/دیگر را `MalformedToken` می‌کند. JOSE header `typ` شرط نیست و به‌عنوان شاهد نوع توکن استفاده نمی‌شود.
- خروجی موفق فقط `(iss, sub)` است؛ هیچ نقش، scope، PERSON status، binding 023، ownership یا مجوز واریز استنتاج نمی‌شود.
- هیچ token، credential یا `Authorization` header لاگ نمی‌شود.
- fixture تست از issuer `https://issuer.test/realms/corebanking`، audience `corebanking-api` و sign-in client `corebanking-web` استفاده می‌کند؛ header پیش‌فرض `typ=JWT` است (یا در یک آزمون حذف می‌شود) و `typ=Bearer` در payload امضاشده قرار دارد. هیچ issuer/کلید تولیدی در برنامه وجود ندارد.

#### 18.6.2 قرارداد پیشنهادی تولید (پیشنهاد؛ نیازمند تأیید و پیاده‌سازی جداگانه)

**الف) pin کردن issuer و تأیید discovery**

- issuer باید دقیقاً همان مقدار `issuer` باشد که realm منتشر می‌کند: `<root>/realms/{realm-name}`. هیچ normalization، حذف/افزودن `/` انتهایی، alias host، `http` به‌جای `https` یا issuer جایگزین پذیرفته نشود.
- discovery endpoint مورد انتظار: `<root>/realms/{realm-name}/.well-known/openid-configuration`. پیش از wiring، `issuer` و `jwks_uri` این سند با مقادیر pin‌شده مقایسه شوند؛ اختلاف = توقف، نه fallback.
- اعتبارسنج فعلی discovery را fetch نمی‌کند. مقدار pin‌شده باید از شواهد deployment گرفته شود، نه از توکن یا حدس. URL واقعی realm و نسخهٔ Keycloak همچنان ناشناخته‌اند و در این سند جای‌نگهدار باقی می‌مانند.

**ب) دریافت کلید از `jwks_uri` مورد اعتماد، refresh/rotation و fail-closed**

- در تولید، کلیدها فقط از `jwks_uri` پیکربندی‌شده/تأییدشده از discovery دریافت شوند؛ هرگز از `jku`/`x5u`/`jwk` داخل توکن یا URL ارسالی مهاجم.
- فقط کلیدهای RSA با کاربرد امضا و سازگار با `RS256` پذیرفته شوند؛ `kid` الزامی است و تطبیق `alg`/`kid`/کلید باید صریح باشد.
- کلیدها با `kid` cache شوند. `kid` ناشناخته باید حداکثر یک refresh کنترل‌شده (با محدودیت نرخ) را trigger کند؛ اگر پس از refresh هم ناشناخته بود، رد شود. خطای شبکه، پاسخ نامعتبر، JWKS خالی یا کلید نامعتبر باید fail-closed باشد؛ fallback به کلید تأییدنشده یا ادامه با cache نامعتبر مجاز نیست.
- rotation در Keycloak با کلید active و کلیدهای passive انجام می‌شود. کلید قدیمی باید حداقل تا انقضای همهٔ توکن‌های صادرشده با آن (به‌علاوهٔ clock skew مصوب) نگه داشته شود و سپس حذف شود. توکن‌های قدیمی تا `exp` معتبر می‌مانند.
- برای کلید compromised، سیاست not-before/revocation در Keycloak جایگزین بررسی امضا نیست؛ Core باید کلید را از trust حذف کند و توکن‌های امضاشده با آن را رد کند. اعتبارسنج فعلی not-before سراسری Keycloak را بررسی نمی‌کند؛ این شکاف باید با عمر کوتاه توکن و/یا تصمیم صریح مالک پوشش داده شود.

**ج) کلاینت‌ها و audience موردنظر**

- `corebanking-web` کلاینت sign-in مرورگر است و باید مقدار `azp` توکن باشد. `corebanking-api` resource/audience است و باید در `aud` حضور داشته باشد.
- audience با audience mapper در Keycloak اضافه می‌شود: روی کلاینت `corebanking-web` (یا client scope متصل به آن) یک mapper از نوع audience با custom audience `corebanking-api` تعریف شود. `azp` همچنان `corebanking-web` می‌ماند.
- اعتبارسنج باید هم‌زمان `aud` شامل `corebanking-api` و `azp` دقیقاً `corebanking-web` را بخواهد. وجود `resource_access` یا نقش‌ها جایگزین `aud` نیست. audienceهای اضافی نباید این شرط را سست کنند.
- محل دقیق mapper، نوع کلاینت (public/confidential)، flowها و دامنهٔ audience باید در realm واقعی تأیید شوند.

**د) بررسی claimها و تفکیک payload `typ` از JOSE header `typ`**

- `iss` دقیق؛ `aud` شامل audience موردنظر؛ `azp` دقیق؛ `sub` غیرblank؛ `exp` الزامی و `now < exp`؛ `nbf` و `iat` در صورت وجود عددی و در محدوده؛ تاریخ رشته‌ای پذیرفته نشود.
- نشانگر access token در Keycloak claim **payload** با نام `typ` و مقدار `Bearer` است؛ ID token مقدار `typ=ID` دارد. JOSE header `typ` یک فیلد جداگانه است که مقدارش را signer تعیین می‌کند و نشانگر access token نیست.
- **وضعیت اصلاح‌شده:** اعتبارسنج دیگر JOSE header `typ` را شرط نمی‌کند و پس از تأیید امضا فقط payload `typ` را بررسی می‌کند. payload `typ` باید دقیقاً و case-sensitive برابر `Bearer` باشد؛ `ID`، غایب، غیررشته، `bearer` (سوئیچ deprecated lower-case در Keycloak باید خاموش بماند) و هر مقدار دیگر رد می‌شود. آزمون‌های آفلاین header `typ=JWT`، header بدون `typ`، payload `typ=ID` همراه header `typ=Bearer`، و حالت‌هایی که `Bearer` فقط در header است را پوشش می‌دهند.
- clock skew فعلی صفر است و مقایسه‌ها با UTC انجام می‌شوند. مالک باید مقدار skew محدود (مثلاً ۳۰ تا ۶۰ ثانیه) و رفتار مرزهای `exp`/`nbf`/`iat` را تصویب کند؛ اعمال skew نباید توکن منقضی را بی‌نهایت معتبر کند. همگام‌سازی NTP و مبنای ساعت سرور الزامی است.
- `alg` باید دقیقاً `RS256` و `kid` trusted باشد؛ هیچ کلید یا URL از توکن پذیرفته نشود.

**ه) سیاست «فقط کاربر انسانی» و محدودیت service account / token exchange**

- فقط توکن کاربر انسانی مجاز است. توکن service account (client credentials) و توکن حاصل از token exchange نباید به واریز یا actor resolution راه پیدا کنند.
- در Keycloak، service account برای کلاینت‌ها قابل فعال‌سازی است و standard token exchange V2 به‌صورت پیش‌فرض پس از شروع سرور فعال است؛ بنابراین محدودیت باید در realm/کلاینت اعمال شود: service account برای `corebanking-web` غیرفعال، permissionهای token exchange بسته، و offline token/impersonation غیرمجاز باشد.
- اعتبارسنج به‌تنهایی نمی‌تواند «انسانی بودن» را اثبات کند. به‌عنوان defense-in-depth پیشنهاد می‌شود `sub`های با پیشوند `service-account-` و `azp` غیر از `corebanking-web` رد شوند؛ اما چون token exchange می‌تواند `azp` را تغییر دهد، این بررسی جایگزین محدودیت سمت Keycloak نیست. تصمیم نهایی و شواهد رد service-account/token-exchange همچنان لازم است.

**و) چرخهٔ `(iss, sub)` و binding Migration 023**

- کلید هویت پایدار، زوج دقیق `(issuer, subject)` است. اتصال هرگز با email، username، `preferred_username` یا `customer_id` ارسالی در request انجام نشود.
- تغییر نام کاربر در Keycloak معمولاً `sub` را تغییر نمی‌دهد؛ اما حذف و بازسازی کاربر `sub` جدید می‌سازد و نباید binding قبلی را به ارث ببرد. restore/migration realm یا تغییر issuer نیز می‌تواند زوج را بی‌اعتبار کند و نیازمند تأیید مجدد است.
- Migration 023 یک ردیف binding به‌ازای هر principal برای تمام عمر آن (حتی پس از revocation) دارد؛ چند principal مستقل می‌توانند به یک customer متصل شوند؛ expiry خودکار یا reactivation خودکار وجود ندارد و identity triple نباید reuse شود.
- revocation نشست Keycloak با deactivation در Core یکی نیست. طبق مستندات Keycloak، «Sign out all active sessions» توکن‌های access صادرشده را باطل نمی‌کند و آن‌ها تا `exp` معتبر می‌مانند. بنابراین deactivation در Core باید state authoritative جداگانه و fail-closed داشته باشد؛ عمر کوتاه توکن فاصلهٔ revocation را محدود می‌کند. introspection/revocation فعال نیست و در این دامنه پیاده‌سازی نشد.
- در این مرحله هیچ principal، binding یا customer mapping ساخته یا تأیید نشد.

**ز) عمر توکن و clock skew — تصمیم مالک**

- عمر access token، عمر session/refresh، سیاست offline token و حداکثر فاصلهٔ revocation باید توسط مالک تعیین و در realm واقعی تأیید شوند؛ مقدار پیش‌فرض Keycloak نباید بدون تأیید محیط فرض شود.
- مقدار clock skew، رفتار مرز `now == exp` (فعلاً رد می‌شود)، تحمل `nbf`/`iat` و الزام NTP باید تصویب شوند.
- تا تصویب این موارد، هیچ مقدار تولیدی در کد یا پیکربندی اضافه نشده است.

#### 18.6.3 ورودی‌ها و شواهد لازم برای رفع انسداد

1. **محیط:** base URL واقعی realm، نام realm، نسخه/بیلد Keycloak، و زنجیرهٔ TLS/trust مورد استفاده. بدون این‌ها URL و نسخه حدس زده نمی‌شوند.
2. **Discovery:** خروجی `.well-known/openid-configuration` شامل `issuer`، `jwks_uri` و الگوریتم‌های پشتیبانی‌شده؛ مقایسهٔ آن با مقدار pin‌شده.
3. **پیکربندی realm/کلاینت:** نوع `corebanking-web`، flow مجاز، غیرفعال بودن service account، بسته بودن token exchange، وجود audience mapper برای `corebanking-api`، عمر access token/session، و خاموش بودن سوئیچ lower-case bearer.
4. **JWKS و rotation:** نمونهٔ کلیدها با `kid`/`kty`/`alg`/`use`، سیاست active/passive، مدت نگهداری کلید قدیمی و رویهٔ کلید compromised.
5. **شاهد توکن واقعی:** یک توکن access واقعی فقط در محیط کنترل‌شده و بدون ثبت/ذخیرهٔ خام بررسی شود؛ header (شامل `alg`، `kid` و وجود/مقدار `typ`) و payload (شامل `iss`، `aud`، `azp`، `sub`، `typ`، `exp`، `nbf`، `iat`) ثبت شود. تأیید شود payload `typ=Bearer` است و مشخص شود JOSE header `typ` واقعاً چیست.
6. **شواهد فقط-انسانی:** رد شدن توکن service account و تلاش token exchange، و نبود offline token/impersonation در flow مجاز.
7. **تصمیم‌های مالک برای 023:** چه کسی binding را می‌نویسد/لغو می‌کند، شاهد تأیید هویت، رفتار reactivation، و رویهٔ restore/migration realm.
8. **تصمیم‌های عمر/skew:** مقدار مصوب access token lifespan، clock skew، و سیاست revocation.

تا زمانی که موارد بالا تأمین نشوند، wiring اعتبارسنج به HTTP، actor resolution، `DepositService` یا هر مسیر واریز مجاز نیست و سازگاری توکن واقعی «تأییدنشده» باقی می‌ماند.

## 19. قواعد نگهداری مستندات

`PROJECT_CONTEXT.md` باید قواعد کسب‌وکار، تصمیم‌های معماری تثبیت‌شده، وضعیت جاری و ریسک‌های باز را در خود داشته باشد. شرح اجراهای گذشته و خروجی‌های طولانی باید در `PROJECT_HISTORY.md` یا گزارش‌های `docs/opencode-reports/` نگهداری شود و Context فقط خلاصه و لینک داشته باشد.

`PROJECT_HISTORY.md` باید نتایج دقیق آزمون‌ها، درخواست‌ها و پاسخ‌های HTTP، خروجی‌های SQL و Build، اشکالات گذشته، Migrationها و Commitها را نگهداری کند.

تاریخچه آزمون‌ها مدرک اجرای آزمون در یک زمان مشخص است، نه تضمین رفتار فعلی.

هر تصمیم کسب‌وکار که تأیید می‌شود باید در Context ثبت شود؛ ارجاع به History جایگزین این کار نیست. مستندات پیش از Commit باید برای بررسی به کاربر ارائه شوند.

## 20. دستور ادامه کار

در ادامه پروژه:

1. Git، Schema و فایل‌های کد مرتبط با مرحله فعلی بررسی شوند.
2. قواعد قطعی دوباره از ابتدا مطرح نشوند، مگر اینکه تناقض واقعی پیدا شود.
3. قبل از تغییر مالی، منطق حسابداری و آثار آن مشخص شوند.
4. تغییرات در فایل‌های کامل و قابل جایگزینی ارائه شوند.
5. Build و آزمون‌های HTTP اجرا شوند.
6. برای عملیات مالی، مانده، Journal و تاریخچه رویدادها نیز بررسی شوند.
7. نتیجه واقعی و محدودیت آزمون‌ها ثبت شود.
8. پس از تأیید کاربر، تغییرات در Git ثبت و Push شوند.
