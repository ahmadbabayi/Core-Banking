# Stage 08 — Second simulator direction and reconciliation

**پیش‌نیاز:** نتایج Stage 07 تأیید شده باشند و تغییرات مربوط، اگر وجود داشتند، commit شده باشند.

**شرط عبور:** جهت دوم مستقل از جهت اول تست شده باشد و هر تغییر جدید در ثبت مالی یا schema قبل از رفتن به پایلوت همان دروازهٔ بررسی PostgreSQL مرحلهٔ قبل را بگذراند. پس از تأیید، فقط کاربر commit کند.

## Prompt for OpenCode

```text
Implement Stage 08 only: complete the opposite simulator direction for the same approved rail. Read AGENTS.md, the reviewed design and Stage 07 evidence; report baseline and status, preserve existing work, and stop on overlap or if prerequisites are missing. Do not add another rail or real connector.

Use the existing order, inbox/outbox and financial posting link model. Implement approved transitions, message authentication assumptions at the simulator boundary, separate message and financial-effect dedupe, safe outgoing replay, approved reservation/posting and return behavior, and direction-aware statements for posted customer effects. Cover unmatched or contradictory events with a review path rather than inventing a posting. Add reconciliation only to the extent supported by the approved simulator design or an approved settlement report contract. Add a reconciliation-item or batch artifact only when justified; do not assume net or batched settlement. Document any differences from a real rail.

Run offline tests and git diff --check; list new PostgreSQL verification needed. Do not connect to a database, apply migrations, perform financial writes, use a real rail, expose a public route, provision principals/bindings, rerun migration 023, change legacy deposits or PATCH Province, stage, commit, push, or expose secrets, raw PAN, tokens, or Authorization headers. Keep deposit actor/audit status exactly: “Implemented; not verified through the API against the main database.”

Return a review report with baseline, changed paths, scenarios and test results, outstanding isolated PostgreSQL checks, and a suggested commit message. Do not start Stage 09.
```
