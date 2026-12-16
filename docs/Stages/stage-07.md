# Stage 07 — Isolated PostgreSQL verification

**پیش‌نیاز:** Stage 06 بازبینی و commit شده باشد. پیش از ارسال، کاربر باید صریحاً محیط ایزوله، fixture قابل‌حذف و محدودهٔ عملیات مجاز را تأیید کند. تأیید یا نام بانک اطلاعاتی را حدس نزنید و اطلاعات اتصال را در پرامپت یا گزارش نگذارید.

**شرط عبور:** گزارش نتایج واقعی PostgreSQL، جدا از تست آفلاین، به‌همراه وضعیت پاک‌سازی fixtureها. اگر محیط تأیید نشده یا آزمون لازم ناقص است، مرحله فقط گزارش مسدودی دارد و وارد مرحلهٔ بعد نمی‌شویم. اگر تغییر فایلی لازم نبود، commit خالی نزنید.

## Prompt for OpenCode

```text
Stage 07 only: verify the reviewed same-bank card flow and first interbank simulator direction against PostgreSQL 15. Read AGENTS.md, report baseline and working-tree status, preserve existing work and stop on overlap. Before any database connection, require explicit user approval for a verified isolated disposable database, disposable fixtures, and permitted commands. If approval, isolation or target identity is absent or ambiguous, do not connect; return BLOCKED. Never use shared/main data. Never print connection strings, secrets, tokens, raw PAN, or Authorization headers.

Within the approved scope only, verify isolated schema prerequisites and apply only the explicitly approved new migration artifacts. Do not rerun migration 023 or provision principals/bindings; if prerequisites cannot be met under these limits, stop. Verify relevant PK/FK/unique/check behavior, source/destination card eligibility and transfer-vs-block concurrency, rollback, posting and balance/journal consistency, and simulator transport/effect dedupe plus safe customer statements. Use supported authorization test paths without exposing a route or bypassing authorization; mark unavailable API tests explicitly. Record fixture cleanup outcomes. Do not use real rails, alter shared data, change legacy deposits or PATCH Province, stage, commit, or push. Do not reinterpret this as a request to verify old actor flows. Keep deposit actor/audit status exactly: “Implemented; not verified through the API against the main database.”

If needed, add only reviewed-scope integration test artifacts, not unrelated fixes. Run git diff --check. Return a sanitized report separating offline, PostgreSQL and API evidence, commands with secrets omitted, expected versus actual results, gaps, cleanup, changed paths and a commit suggestion only if files changed. Do not start Stage 08.
```
