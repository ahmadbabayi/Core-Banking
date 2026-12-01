# Withdrawal ledger Savepoint — runtime evidence guide

Status: **documentation only; nothing executed.** This file explains how to
collect runtime proof of the withdrawal ledger Savepoint sequence on an
explicitly approved target. It does not change logging configuration, does not
contain credentials, and does not contain financial payloads.

## What must be proven

`src/infrastructure/repository/journalrepository.cpp` issues, in this order:

1. `SAVEPOINT withdrawal_ledger_guard`
2. `ROLLBACK TO SAVEPOINT withdrawal_ledger_guard`
3. `RELEASE SAVEPOINT withdrawal_ledger_guard`

inside the withdrawal transaction, and only then the outer `COMMIT` of the
`REJECTED` transaction. The acceptance assertion is the **order**:

```
ROLLBACK TO SAVEPOINT withdrawal_ledger_guard
RELEASE SAVEPOINT withdrawal_ledger_guard
... outer COMMIT
```

Source review proves the code intends this order. The final row state (no
journal, no journal entry, GL row absent) proves the effect, not the order: a
different sequence could produce the same final rows. Therefore the HTTP
acceptance script's Savepoint-order assertion stays **UNVERIFIED** unless
runtime statement evidence is captured.

## Hard constraints

- Do not change logging configuration as part of a normal run.
- Do not expose credentials or financial payload values.
- Do not send any financial request outside the explicitly approved HTTP case.
- A backup is not test isolation.

## Option A — session-scoped statement logging on an approved disposable target

Preferred when a disposable database and a dedicated test role are approved.
This is scoped to one role/database, not the server default, and must be
explicitly approved before use.

1. Confirm the target is the approved disposable database (not the main
   `corebanking`) and that the dedicated role owns/uses only that database.
2. Tag the application session without code changes by setting `PGAPPNAME`
   for the application process (libpq reads it as `application_name`):
   ```
   PGAPPNAME=withdrawal-savepoint-trace <approved app launch>
   ```
3. As a superuser on the **disposable** database only, enable statement logging
   for the dedicated test role in that database:
   ```
   ALTER ROLE <test_role> IN DATABASE <disposable_db> SET log_statement = 'all';
   ```
4. Send the single approved withdrawal request (the existing acceptance script,
   unchanged).
5. From the server log, select lines for that `application_name` / backend pid
   and verify the order of the Savepoint statements relative to `COMMIT`.
   `log_statement` logs the statement text; the app uses prepared statements, so
   bind parameter **values** are not included. The Savepoint statements carry no
   financial payload.
6. Revert the scoped setting immediately:
   ```
   ALTER ROLE <test_role> IN DATABASE <disposable_db> RESET log_statement;
   ```

Notes:
- `log_statement` is a superuser-only GUC; the scoped `ALTER ROLE ... IN
  DATABASE` form is what keeps this from being a global change.
- This step changes logging configuration, so it requires separate approval and
  must never be done on the main database as part of this project's normal test
  plan.
- If the server log is not accessible to the operator, this option is not
  usable.

## Option B — local wire-protocol filter on an approved disposable target

If changing server logging is not allowed, a local proxy between the app and the
approved disposable database can log only transaction-control commands
(`SAVEPOINT`, `ROLLBACK TO SAVEPOINT`, `RELEASE SAVEPOINT`, `COMMIT`) and drop
all other statement text and all bind parameters. This keeps financial payloads
out of the trace and needs no server configuration change. It is more work and
must be reviewed before use; it is not implemented by this project.

## Main database

On the main `corebanking` database neither option is approved. The Savepoint
order assertion therefore remains **UNVERIFIED**. Do not infer it from source
review or final row state.
