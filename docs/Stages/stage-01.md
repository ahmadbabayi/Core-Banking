# Stage 01 — Card lifecycle domain

**هدف:** تثبیت مدل «هر کارت یک حساب»، بدون API، دیتابیس یا انتقال وجه. اگر این فرض محصولی پذیرفته نشده، این مرحله را هنوز ارسال نکنید.

**شرط عبور:** گزارش نشان دهد مدل و تست آفلاین کامل‌اند و فایل‌ها خارج از دامنه تغییر نکرده‌اند. بعد از بررسی گزارش و تأیید diff، فقط کاربر commit می‌کند.

## Prompt for OpenCode

```text
Work in the CoreBanking repository. Implement Stage 01 only: an offline card lifecycle domain model. Start by reading AGENTS.md and relevant project docs, reporting the baseline commit and working-tree status, and preserving existing work. Stop if existing changes overlap this scope.

Model each card as linked to exactly one internal account. This is not a uniqueness rule on account_id: the same account may have multiple cards. Use ACTIVE, BLOCKED and CANCELLED, with CANCELLED terminal. Define and test the transition matrix (block, unblock, cancel, repeat/invalid actions), and prove that only ACTIVE is eligible for a card transfer. State any product assumption explicitly; do not introduce expiry policies unless already agreed. No API, database/repository, migration, PAN, financial posting, or changes to existing authorization behavior. Keep build/test wiring minimal.

Run relevant offline tests and git diff --check. Do not stage, commit, push, connect to any database, run migrations, provision principals/bindings, change legacy deposits or PATCH Province, or expose secrets, tokens, raw PAN, or Authorization headers. Keep the deposit actor/audit project status exactly: “Implemented; not verified through the API against the main database.”

Return a review report with baseline, changed paths, transition behavior, exact test commands/results, any unverified assumptions, and a suggested commit message. Stop there; do not start Stage 02.
```
