# Stage 05 — Interbank schema artifacts

**پیش‌نیاز:** طرح Stage 04 تأیید و commit شده باشد؛ قواعد لازم برای قیود باید حداقل برای شبیه‌ساز روشن باشند.

**شرط عبور:** مرور SQL و سازگاری با schema موجود؛ عدم اجرای migration به‌عنوان شکاف راستی‌آزمایی ثبت شود. پس از تأیید، فقط کاربر commit کند.

## Prompt for OpenCode

```text
Implement Stage 05 only in CoreBanking. Read AGENTS.md, schema conventions and the reviewed Stage 04 document. Report baseline and working-tree status; preserve existing work and stop on overlap or unresolved prerequisites for enforceable schema rules.

Author PostgreSQL 15 schema/migration artifacts for the approved minimum simulator model: interbank_transfer_order, interbank_transfer_posting, interbank_ledger_mapping, interbank_outbox and interbank_inbox, adjusting names to project conventions. Include foreign keys, direction/rail constraints, outgoing idempotency uniqueness in its approved scope, inbound message identity uniqueness in its approved scope, unique transaction linkage and a separate uniqueness invariant for each financial effect. Allow zero or multiple postings per order. Keep rail authoritative on the order and transaction_entry.account_id NOT NULL. Do not persist full PAN, raw sensitive network payloads, or unneeded counterparty fields. Ensure any configured operational account and ledger/currency relationship matches the existing schema. Do not seed clearing accounts or introduce real settlement batches by assumption. Address indexes and rollback limitations: no destructive rollback after operational data exists.

Do not apply SQL, connect to a database, run migration 023, provision principals/bindings, implement connector/financial flows, change legacy deposits or PATCH Province, stage, commit, push, or expose secrets, PAN, tokens, or Authorization headers. Keep deposit actor/audit status exactly: “Implemented; not verified through the API against the main database.”

Run available offline checks and git diff --check. Report baseline, changed paths, tables and business invariants, which checks are static-only, remaining risks and a suggested commit message. Do not start Stage 06.
```
