# Stage 03 — Same-bank card-to-card

**پیش‌نیاز:** Stage 02 تأیید و commit شده باشد. تأیید آفلاین جای تأیید تراکنش واقعی PostgreSQL نیست.

**شرط عبور:** تفکیک روشن مسیر کارت درون‌بانکی از بین‌بانکی، استفادهٔ مجدد از انتقال وجه، و گزارش صریح تست‌های اجرا‌شده و اجرا‌نشده. پس از تأیید، فقط کاربر commit کند؛ commit مجوز فعال‌سازی نیست.

## Prompt for OpenCode

```text
Implement Stage 03 only in CoreBanking on top of reviewed Stage 02. Read AGENTS.md and relevant docs; report baseline and working-tree status and preserve existing work. Stop on overlapping changes or missing reviewed dependencies.

Implement a same-bank card-to-card application flow, not an interbank order or clearing flow. Resolve both card identifiers to internal account IDs server-side. Require both cards ACTIVE (and unexpired only if an approved expiry rule exists), enforce source authorization and existing account/product/balance rules, and reject a transfer between two cards mapped to the same account. Reuse TransferService posting logic without nesting independent units of work or copying ledger logic. Card eligibility and posting must share one database transaction and synchronize with lifecycle updates with deterministic lock ordering. Attribution is not authorization: never use a development actor as an auth fallback. Do not expose or enable a route unless a reviewed source-authorization path is available; if missing, stop before public exposure and report it.

Add structured INTERNAL_CARD_TRANSFER classification for posted customer entries (use a small details relation only if needed). Generate direction-aware, server-owned statement labels. Do not expose card identifiers, raw references or request text. Test successful posting, inactive source/destination, same-account rejection, authorization denial, idempotent replay versus mismatched requests, rollback, and transfer-vs-block concurrency. Distinguish actual database evidence from mocks or unrun test artifacts. Any new schema artifact is review-only. Do not connect to a database, apply migrations, or make financial writes. Run offline tests and git diff --check.

Do not stage, commit, push, rerun migration 023, provision principals/bindings, change legacy deposits or PATCH Province, or expose secrets, PAN, tokens, or Authorization headers. Keep deposit actor/audit status exactly: “Implemented; not verified through the API against the main database.” Report baseline, paths, authorization/UoW design, test commands/results and gaps, route exposure status, and a suggested commit message. Stop before Stage 04.
```
