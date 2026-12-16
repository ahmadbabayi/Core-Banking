# Stage 04 — Design one interbank rail

**پیش‌نیاز:** Stage 03 بازبینی و commit شده باشد. قبل از ارسال، نام ریل انتخابی و مسیر اولیهٔ شبیه‌ساز را در پرامپت جایگزین کنید.

**شرط عبور:** تأیید طرح، قواعد ثبت دوطرفه و نقاط تصمیم‌گیری. هر فرض تأییدنشده با برچسب «فقط شبیه‌ساز» بماند؛ طراحی تولید بدون قرارداد معتبر تأیید نمی‌شود. پس از تأیید، فقط کاربر commit کند.

## Prompt for OpenCode

```text
Stage 04 only — documentation, not implementation. Selected rail: [REPLACE WITH ONE OF CARD_INTERBANK / PAYA / SATNA / POL]. First simulator direction: [REPLACE WITH OUTGOING OR INCOMING]. If either placeholder is not replaced, stop and report it. Read AGENTS.md, project docs, current schema and applicable code. Report baseline and working-tree status. Preserve existing work; stop on overlap or if the prior reviewed stage is missing.

Write a versioned design document for this rail. Model both directions but scope the first simulator to the selected direction. Separate order/instruction, network message, financial posting and settlement. Define a legal state transition matrix (including unknown timeout, late response, rejection, settlement and return), a proposed balanced debit/credit matrix with explicit reservation/posting boundaries and account/ledger/statement impacts, and inbox/outbox/idempotency rules. Separate transport deduplication from deduplication of financial effects. For outgoing replay, require the same server-resolved actor and normalized request fingerprint; use a generic conflict for a different actor, historical record without actor, or changed request. Define authentication/authorization boundaries; distinguish attribution and authorization audit. Explain handling of unmatched incoming payments, reconciliation and corrective postings. Do not copy or infer any real connector contract; label unconfirmed assumptions simulator-only.

Specify proposed tables interbank_transfer_order, interbank_transfer_posting, interbank_ledger_mapping, interbank_outbox and interbank_inbox. Defer reconciliation items/batches unless the simulator requirements or an approved report contract justify them. Keep transaction_entry.account_id NOT NULL, keep rail authoritative on the order, and keep PAN out of CoreBanking. Specify customer statement labels only for posted effects, with safe public references.

Documentation changes only. No SQL migration, seeds, code, API, database connection or financial writes. Do not stage, commit, push, rerun migration 023, provision principals/bindings, change legacy deposits or PATCH Province, or expose secrets, PAN, tokens, or Authorization headers. Keep deposit actor/audit status exactly: “Implemented; not verified through the API against the main database.”

Run git diff --check. Report baseline, changed paths, checkout/schema facts versus assumptions, open product/finance/security decisions, and a suggested commit message. Do not start Stage 05.
```
