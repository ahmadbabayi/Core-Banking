# Stage 06 — First simulator direction

**پیش‌نیاز:** Stage 05 تأیید و commit شده باشد. جهت و ریل از Stage 04 خوانده شوند.

**شرط عبور:** گزارش نشان دهد کدام مسیرها با شبیه‌ساز آزموده شده‌اند و کدام تضمین‌ها هنوز به PostgreSQL نیاز دارند. پس از تأیید، فقط کاربر commit کند.

## Prompt for OpenCode

```text
Implement Stage 06 only in CoreBanking on top of the reviewed Stage 04 design and Stage 05 schema artifacts. Read AGENTS.md, report baseline and working-tree status, preserve existing work, and stop on overlap or missing reviewed dependencies.

Build an offline simulator/application slice for only the selected rail and first direction. No real network calls or public routes. Implement only approved order transitions and posting/reservation boundaries. Use existing financial posting primitives and one consistent unit of work for each atomic effect. For outgoing, atomically accept the order with outbox enqueue, enforce actor/fingerprint replay rules and model unknown timeout without blind retry. For incoming, enforce message deduplication separately from financial-effect deduplication and never trust a payload actor. Support only the corresponding scenarios explicitly approved in Stage 04; document what remains for the other direction. Generate authorized customer statement entries only for actual posted effects, using safe labels and public references. No pending instructions or sensitive data in statements.

Add offline tests for allowed lifecycle, replay/duplicates, conflicts, late events, intended posting timing and UoW failure; cover return or reconciliation behavior only to the extent approved for this simulator. Report which database constraints, locking and atomicity are not proven by offline tests. Do not connect to databases, apply migrations, write financial data, use real connector credentials, expose endpoints, stage, commit, push, rerun migration 023, provision principals/bindings, or change legacy deposits or PATCH Province. Never expose secrets, PAN, tokens, or Authorization headers. Keep deposit actor/audit status exactly: “Implemented; not verified through the API against the main database.”

Run offline tests and git diff --check. Report baseline, changed paths, supported scenarios, commands/results, remaining gaps and a suggested commit message. Stop before Stage 07.
```
