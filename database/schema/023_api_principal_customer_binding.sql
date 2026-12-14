-- Prepared for review. Do not execute without explicit approval.
-- Schema 023: core-owned binding from an authenticated principal to a customer.
-- Requires public.api_principal from migration 022 and public.customer.
-- The trusted intermediary attests the actor's identity; Core Banking is the
-- authority for the customer binding. This migration does not change the API,
-- account_owner, operator authorization, or the legacy deposit path.
-- No seed data, development binding, credential, role, or grant is added.
--
-- Proposed policy for approval: one binding row per principal for its lifetime,
-- including after revocation. Multiple independently verified principals may
-- bind to one customer. There is no scheduled expiry or automatic reactivation.
--
-- Before authorization uses these rows: enforce principal identity immutability
-- and non-reuse; define the approved binding writer and verification evidence;
-- require an eligible active PERSON and active customer; prevent reactivation
-- of a principal from restoring access through an unrevoked binding.
-- These lifecycle requirements are not enforced by this migration. The future
-- adapter must check account_owner separately, using an approved date boundary
-- and business timezone.

BEGIN;

CREATE TABLE public.api_principal_customer_binding (
    id bigint GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    principal_id bigint NOT NULL,
    customer_id bigint NOT NULL,
    status text NOT NULL DEFAULT 'ACTIVE',
    created_at timestamptz NOT NULL,
    created_by text NOT NULL,
    verification_reference text NOT NULL,
    revoked_at timestamptz,
    revoked_by text,
    revoke_reason text,

    CONSTRAINT uq_apcb_principal UNIQUE (principal_id),
    CONSTRAINT fk_apcb_principal FOREIGN KEY (principal_id)
        REFERENCES public.api_principal (id) ON DELETE RESTRICT,
    CONSTRAINT fk_apcb_customer FOREIGN KEY (customer_id)
        REFERENCES public.customer (id) ON DELETE RESTRICT,
    CONSTRAINT ck_apcb_status CHECK (status IN ('ACTIVE', 'REVOKED')),
    CONSTRAINT ck_apcb_created_by CHECK (created_by ~ '[^[:space:]]'),
    CONSTRAINT ck_apcb_verification_reference
        CHECK (verification_reference ~ '[^[:space:]]'),
    CONSTRAINT ck_apcb_revoke_state CHECK (
        (status = 'ACTIVE'
            AND revoked_at IS NULL
            AND revoked_by IS NULL
            AND revoke_reason IS NULL)
        OR
        (status = 'REVOKED'
            AND revoked_at IS NOT NULL
            AND revoked_by IS NOT NULL AND revoked_by ~ '[^[:space:]]'
            AND revoke_reason IS NOT NULL AND revoke_reason ~ '[^[:space:]]')
    )
);

-- The unique constraint already indexes principal_id for the forward lookup.
CREATE INDEX ix_apcb_customer
    ON public.api_principal_customer_binding (customer_id);

CREATE FUNCTION public.trg_apcb_guard() RETURNS trigger
LANGUAGE plpgsql AS $$
BEGIN
    IF TG_OP IN ('DELETE', 'TRUNCATE') THEN
        RAISE EXCEPTION 'principal-customer binding history cannot be removed';
    END IF;

    IF TG_OP = 'INSERT' THEN
        IF NEW.status IS DISTINCT FROM 'ACTIVE'
           OR NEW.revoked_at IS NOT NULL
           OR NEW.revoked_by IS NOT NULL
           OR NEW.revoke_reason IS NOT NULL THEN
            RAISE EXCEPTION 'new binding must be ACTIVE without revocation fields';
        END IF;

        -- Event time, not commit time. Ignore any supplied creation time.
        NEW.created_at := clock_timestamp();
        RETURN NEW;
    END IF;

    IF NEW.id IS DISTINCT FROM OLD.id
       OR NEW.principal_id IS DISTINCT FROM OLD.principal_id
       OR NEW.customer_id IS DISTINCT FROM OLD.customer_id
       OR NEW.created_at IS DISTINCT FROM OLD.created_at
       OR NEW.created_by IS DISTINCT FROM OLD.created_by
       OR NEW.verification_reference IS DISTINCT FROM OLD.verification_reference THEN
        RAISE EXCEPTION 'binding identity and creation evidence cannot change';
    END IF;

    IF OLD.status IS DISTINCT FROM 'ACTIVE'
       OR NEW.status IS DISTINCT FROM 'REVOKED' THEN
        RAISE EXCEPTION 'only the ACTIVE to REVOKED transition is permitted';
    END IF;

    -- Record wall-clock event time, ignoring any supplied revocation time.
    -- A clock rollback must not prevent revocation. REVOKED, not timestamp
    -- ordering, determines whether the binding has been revoked.
    NEW.revoked_at := clock_timestamp();
    RETURN NEW;
END;
$$;

CREATE TRIGGER trg_apcb_guard
BEFORE INSERT OR UPDATE OR DELETE ON public.api_principal_customer_binding
FOR EACH ROW EXECUTE FUNCTION public.trg_apcb_guard();

CREATE TRIGGER trg_apcb_guard_truncate
BEFORE TRUNCATE ON public.api_principal_customer_binding
FOR EACH STATEMENT EXECUTE FUNCTION public.trg_apcb_guard();

-- Only affects the new table. Access for future readers and writers requires
-- separate review. Table owners and privileged administrators remain trusted.
REVOKE ALL ON TABLE public.api_principal_customer_binding FROM PUBLIC;

COMMIT;

