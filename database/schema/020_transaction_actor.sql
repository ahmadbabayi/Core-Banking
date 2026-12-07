-- -- Prepared for review. Do not execute without explicit approval.
-- Existing and legacy rows retain NULL in all three columns; no backfill.
BEGIN;

ALTER TABLE public."transaction"
    ADD COLUMN actor_identity_namespace text,
    ADD COLUMN actor_kind text,
    ADD COLUMN actor_id text,
    ADD CONSTRAINT transaction_actor_all_or_none_chk CHECK (
        (actor_identity_namespace IS NULL AND actor_kind IS NULL AND actor_id IS NULL)
        OR
        (actor_identity_namespace IS NOT NULL AND actor_kind IS NOT NULL AND actor_id IS NOT NULL)
    ),
    ADD CONSTRAINT transaction_actor_values_chk CHECK (
        (actor_identity_namespace IS NULL OR actor_identity_namespace ~ '[^[:space:]]')
        AND (actor_kind IS NULL OR actor_kind IN ('PERSON', 'SERVICE'))
        AND (actor_id IS NULL OR actor_id ~ '[^[:space:]]')
    );

COMMIT;
