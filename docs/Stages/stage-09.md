# Stage 09 — Real-rail pilot readiness

**پیش‌نیاز:** Stage 08 تأیید و commit شده باشد و شکاف‌های لازم در PostgreSQL با همان قیدهای Stage 07 بسته شده باشند. قرارداد اتصال، تأیید مالی، امنیت و عملیات باید برای همان یک ریل موجود باشند.

**شرط عبور:** تصمیم مستند GO/NO-GO. این مرحله مجوز راه‌اندازی پایلوت نیست؛ اجرای پایلوت واقعی نیاز به تأیید و پرامپت جداگانه دارد.

## Prompt for OpenCode

```text
Stage 09 only: write a pilot-readiness assessment for the single implemented interbank rail. Read AGENTS.md and prior reviewed artifacts; report baseline and status and preserve existing work. Use only approved documents and sanitized test evidence. If the real connector contract or product/finance/security approvals are missing, write a NO-GO report identifying blockers and do not infer the contract.

Map the approved contract to state transitions, message identity and replay guarantees, timeout/status inquiry, authenticated incoming events, settlement timing, reconciliation and exception handling, privacy, and the approved posting matrix in both directions. Separate actual PostgreSQL/API evidence from simulator evidence and from unverified real connector behavior. Specify intended pilot limits, isolated fixtures and environment, monitoring and kill switch, rollback/forward correction, owner approvals, and criteria for enabling each direction. Propose narrowly scoped follow-up tasks if a connector or operational capability is missing.

Documentation only. Do not contact a real rail, enable a route, connect to a database, run migrations, write financial data, provision principals/bindings, rerun migration 023, change legacy deposits or PATCH Province, stage, commit, push, or expose secrets, raw PAN, tokens, or Authorization headers. Keep deposit actor/audit status exactly: “Implemented; not verified through the API against the main database.”

Run git diff --check. Return changed paths, GO/NO-GO rationale, blocking gaps, verification evidence, and a suggested commit message if applicable. Stop without launching a pilot.
```
