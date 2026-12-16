# Stage 02 — Card persistence

**پیش‌نیاز:** گزارش Stage 01 تأیید و commit شده باشد.

**شرط عبور:** بازبینی schema، قیود و تست‌ها؛ هر تست PostgreSQL اجرا‌نشده صریحاً مشخص شود. پس از تأیید، فقط کاربر commit کند.

## Prompt for OpenCode

```text
Implement Stage 02 only in CoreBanking, on top of the reviewed Stage 01 commit. Read AGENTS.md and project docs, report the baseline and working-tree status, and preserve existing work. Stop on overlapping changes or if the reviewed dependency is missing.

Add a reviewable bank_card persistence slice: schema migration artifact and repository wiring/tests needed for card lookup and lifecycle changes. Enforce a non-null foreign key to one internal account, allow multiple cards per account, uniquely identify cards for lookup via an approved opaque identifier, and constrain lifecycle values. No raw PAN or request-supplied account mapping. Use sanitized or masked display data only if needed. Preserve terminal cancellation under concurrent lifecycle updates; document the locking or conditional-update contract that Stage 03 must share. Follow repo conventions; do not expose card issuance/lifecycle HTTP endpoints, post money, or seed cards in this stage. If safe identifier lookup or lifecycle assumptions are unresolved, report the blocker rather than inventing a production design.

Author the migration for review only; do not apply it or connect to a database. Run offline tests and git diff --check. Do not stage, commit, push, rerun migration 023, provision principals/bindings, change legacy deposits or PATCH Province, or expose PAN, secrets, tokens, or Authorization headers. Keep deposit actor/audit status exactly: “Implemented; not verified through the API against the main database.”

Report baseline, changed paths, schema/constraint rationale, concurrency contract, test commands/results, verification gaps and a suggested commit message. Do not start Stage 03.
```
