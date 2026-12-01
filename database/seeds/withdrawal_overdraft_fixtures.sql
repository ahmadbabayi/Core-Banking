-- ============================================================
-- Core Banking — TEST-ONLY seed for withdrawal-overdraft acceptance
--
-- This is a SEED FILE, not a migration. It is not part of the
-- schema chain and must never be applied by a migration runner.
--
-- Target: the local development database (localhost:5432/corebanking).
-- That database contains test data, not production data.
--
-- Migration 019 is assumed to be already installed. This seed does
-- not create, alter, or drop any schema object.
--
-- What this seed creates (8 rows total):
--   4 x public.product
--   4 x public.product_ledger_mapping
--
-- What this seed deliberately does NOT create:
--   * accounts (they must be opened through POST /api/v1/accounts,
--     the normal account-opening flow, not by SQL);
--   * account_owner / account_balance / ledger entries;
--   * product_balance_rule / account_balance_rule_override;
--   * any product_overdraft_activation / policy / grant;
--   * any Case F trigger/function on a shared table;
--   * any HTTP withdrawal fixture.
--
-- Fixture map (product code -> purpose):
--   TST-OD-CAPGUARD-01        cap-INSERT-guard harness; NO account
--   TST-OD-POLICY-01          PostgreSQL policy harness cases A-E; 1 account
--   TST-OD-RACE-ACTIVATION-01 activation-wins race; 1 account
--   TST-OD-RACE-WITHDRAWAL-01 withdrawal-wins (reverse) race; 1 account
--
-- Prerequisites reused (not modified):
--   currency      IRR
--   account_type  03 (must belong to IRR)
--   ledger       20600101 (ACTIVE, postable, IRR)
--   branch       0000001 (used only when opening accounts via the API)
--   customer     an existing ACTIVE customer (used only via the API)
--
-- Failure behaviour:
--   The first DO block raises before any INSERT if any fixture product
--   code already exists, or if a required prerequisite is missing or
--   mismatched. The whole file runs in one transaction. With
--   ON_ERROR_STOP the script stops on the first error and the open
--   transaction is rolled back when the session ends, so no existing
--   row is changed.
--
-- Execution (credentials are supplied by the operator, never here):
--   psql -h <HOST> -p <PORT> -U <ROLE> -d <DATABASE> \
--        -v ON_ERROR_STOP=1 \
--        -f database/seeds/withdrawal_overdraft_fixtures.sql
--
--   Use a role allowed to INSERT into public.product and
--   public.product_ledger_mapping. Do NOT use corebanking_reader
--   (it is read-only).
-- ============================================================

\set ON_ERROR_STOP on

BEGIN;

-- ------------------------------------------------------------
-- 1. Fail fast: no fixture code may exist, and every reused
--    prerequisite must be present and consistent.
-- ------------------------------------------------------------
DO $$
DECLARE
    v_existing       text;
    v_currency_id    bigint;
    v_account_type   bigint;
    v_ledger_id      bigint;
BEGIN
    SELECT string_agg(code, ', ' ORDER BY code)
      INTO v_existing
      FROM public.product
     WHERE code IN (
         'TST-OD-CAPGUARD-01',
         'TST-OD-POLICY-01',
         'TST-OD-RACE-ACTIVATION-01',
         'TST-OD-RACE-WITHDRAWAL-01'
     );

    IF v_existing IS NOT NULL THEN
        RAISE EXCEPTION
            'fixture product code(s) already exist: %; no rows changed',
            v_existing;
    END IF;

    SELECT id
      INTO v_currency_id
      FROM public.currency
     WHERE code = 'IRR'
       AND status = 'ACTIVE';

    IF v_currency_id IS NULL THEN
        RAISE EXCEPTION
            'required ACTIVE currency IRR is missing; no rows changed';
    END IF;

    SELECT id
      INTO v_account_type
      FROM public.account_type
     WHERE code = '03'
       AND status = 'ACTIVE'
       AND currency_id = v_currency_id;

    IF v_account_type IS NULL THEN
        RAISE EXCEPTION
            'required ACTIVE account_type 03 for IRR is missing; no rows changed';
    END IF;

    SELECT id
      INTO v_ledger_id
      FROM public.ledger_account
     WHERE code = '20600101'
       AND status = 'ACTIVE'
       AND is_postable
       AND currency_id = v_currency_id;

    IF v_ledger_id IS NULL THEN
        RAISE EXCEPTION
            'required ACTIVE postable ledger_account 20600101 for IRR is missing; no rows changed';
    END IF;
END
$$;

-- ------------------------------------------------------------
-- 2. Insert the four dedicated products and their active
--    product-ledger mappings. No accounts, balances, or ledger
--    entries are fabricated.
-- ------------------------------------------------------------
WITH new_products AS (
    INSERT INTO public.product (
        code,
        name,
        account_type_id,
        currency_id,
        status,
        effective_from
    )
    SELECT
        v.code,
        v.name,
        acct_type.id,
        c.id,
        'ACTIVE',
        DATE '2026-01-01'
    FROM (VALUES
        ('TST-OD-CAPGUARD-01',
         'TEST ONLY - overdraft cap-insert guard (no account)'),
        ('TST-OD-POLICY-01',
         'TEST ONLY - overdraft policy harness A-E'),
        ('TST-OD-RACE-ACTIVATION-01',
         'TEST ONLY - activation-wins race'),
        ('TST-OD-RACE-WITHDRAWAL-01',
         'TEST ONLY - withdrawal-wins reverse race')
    ) AS v(code, name)
    CROSS JOIN public.account_type acct_type
    CROSS JOIN public.currency c
    WHERE acct_type.code = '03'
      AND c.code = 'IRR'
    RETURNING id, code, account_type_id, currency_id
)
INSERT INTO public.product_ledger_mapping (
    product_id,
    account_type_id,
    currency_id,
    ledger_account_id,
    status,
    effective_from
)
SELECT
    np.id,
    np.account_type_id,
    np.currency_id,
    la.id,
    'ACTIVE',
    DATE '2026-01-01'
FROM new_products np
CROSS JOIN public.ledger_account la
WHERE la.code = '20600101';

-- ------------------------------------------------------------
-- 3. Verify the seed produced exactly the expected rows; any
--    shortfall aborts the transaction.
-- ------------------------------------------------------------
DO $$
DECLARE
    v_products  integer;
    v_mappings  integer;
BEGIN
    SELECT count(*)
      INTO v_products
      FROM public.product
     WHERE code IN (
         'TST-OD-CAPGUARD-01',
         'TST-OD-POLICY-01',
         'TST-OD-RACE-ACTIVATION-01',
         'TST-OD-RACE-WITHDRAWAL-01'
     );

    IF v_products <> 4 THEN
        RAISE EXCEPTION
            'expected 4 fixture products, found %; rolling back',
            v_products;
    END IF;

    SELECT count(*)
      INTO v_mappings
      FROM public.product_ledger_mapping plm
      JOIN public.product p ON p.id = plm.product_id
     WHERE p.code IN (
         'TST-OD-CAPGUARD-01',
         'TST-OD-POLICY-01',
         'TST-OD-RACE-ACTIVATION-01',
         'TST-OD-RACE-WITHDRAWAL-01'
     )
       AND plm.status = 'ACTIVE';

    IF v_mappings <> 4 THEN
        RAISE EXCEPTION
            'expected 4 active fixture mappings, found %; rolling back',
            v_mappings;
    END IF;
END
$$;

-- ------------------------------------------------------------
-- 4. Print the product ids and mapping ids for the operator.
--    linked_accounts is 0 immediately after the seed; it becomes
--    1 for the three account-bearing fixtures after the API calls.
-- ------------------------------------------------------------
SELECT
    p.id AS product_id,
    p.code,
    CASE p.code
        WHEN 'TST-OD-CAPGUARD-01'
            THEN 'cap-insert guard (no account)'
        WHEN 'TST-OD-POLICY-01'
            THEN 'policy harness A-E'
        WHEN 'TST-OD-RACE-ACTIVATION-01'
            THEN 'activation-wins race'
        WHEN 'TST-OD-RACE-WITHDRAWAL-01'
            THEN 'withdrawal-wins reverse race'
    END AS fixture,
    p.status AS product_status,
    plm.id AS product_ledger_mapping_id,
    (SELECT count(*)
       FROM public.account a
      WHERE a.product_id = p.id) AS linked_accounts
FROM public.product p
JOIN public.product_ledger_mapping plm
  ON plm.product_id = p.id
 AND plm.status = 'ACTIVE'
WHERE p.code IN (
    'TST-OD-CAPGUARD-01',
    'TST-OD-POLICY-01',
    'TST-OD-RACE-ACTIVATION-01',
    'TST-OD-RACE-WITHDRAWAL-01'
)
ORDER BY p.code;

COMMIT;

-- ============================================================
-- Account opening (normal flow; NOT part of this SQL seed)
--
-- Open one account for each of these three products only:
--   TST-OD-POLICY-01
--   TST-OD-RACE-ACTIVATION-01
--   TST-OD-RACE-WITHDRAWAL-01
--
-- Leave TST-OD-CAPGUARD-01 without an account.
--
-- Use the real API so the account number, account_owner,
-- account_balance (zero), and serial counter are produced by the
-- business flow:
--
--   POST /api/v1/accounts
--   Content-Type: application/json
--   {
--     "productId": <PRODUCT_ID_FROM_SEED_OUTPUT>,
--     "openingBranchId": <EXISTING_ACTIVE_BRANCH_ID>,
--     "ownerCustomerIds": [<EXISTING_ACTIVE_CUSTOMER_ID>]
--   }
--
-- The 201 response contains data.id (the ACCOUNT_ID), data.accountNumber,
-- data.productLedgerMappingId, etc. Record those ids.
--
-- Do not INSERT into account, account_owner, account_balance, or
-- account_type_account_serial by SQL.
--
-- Read-only lookup of the resulting ids:
--
--   SELECT p.code,
--          p.id AS product_id,
--          a.id AS account_id,
--          a.account_number,
--          a.status
--     FROM public.product p
--     LEFT JOIN public.account a ON a.product_id = p.id
--    WHERE p.code IN (
--        'TST-OD-CAPGUARD-01',
--        'TST-OD-POLICY-01',
--        'TST-OD-RACE-ACTIVATION-01',
--        'TST-OD-RACE-WITHDRAWAL-01'
--    )
--    ORDER BY p.code;
-- ============================================================
