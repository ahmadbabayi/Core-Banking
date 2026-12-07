-- Prepared for review. Do not execute without explicit approval.
-- Local PostgreSQL storage for opaque Bearer credentials.
-- Raw tokens and the HMAC key are never stored in the database.
-- Independent of 020_transaction_actor.sql and 021_audit_event.sql.
BEGIN;

-- Stable operator/service identity used to attribute audit history.
-- principal_key maps to AccessControl::PrincipalRef.id and to
-- audit_event.actor_id; the tuple
-- (identity_namespace, principal_kind, principal_key) is the identity key that
-- audit rows record. Deactivation keeps the row (status = 'INACTIVE') so
-- existing audit rows remain attributable. customer and account_* tables are
-- not operator identity sources and are deliberately not referenced here.
--
-- The current SQL does NOT enforce immutability or non-reuse of this identity
-- triple, and updated_at is not maintained automatically on UPDATE. Before
-- authentication is enabled, the management path must forbid deleting or
-- changing the triple, revoke credentials in the same transaction as
-- deactivation, coordinate issuance and status changes under a lock on the
-- same principal row, and ensure reactivation never revives an old token.
-- No trigger is added here.
CREATE TABLE public.api_principal (
    id bigint GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    identity_namespace text NOT NULL
        CHECK (identity_namespace ~ '[^[:space:]]'),
    principal_kind text NOT NULL
        CHECK (principal_kind IN ('PERSON', 'SERVICE')),
    principal_key text NOT NULL
        CHECK (principal_key ~ '[^[:space:]]'),
    status text NOT NULL DEFAULT 'ACTIVE'
        CHECK (status IN ('ACTIVE', 'INACTIVE')),
    created_at timestamptz NOT NULL DEFAULT clock_timestamp(),
    updated_at timestamptz NOT NULL DEFAULT clock_timestamp(),
    CONSTRAINT api_principal_identity_uq
        UNIQUE (identity_namespace, principal_kind, principal_key)
);

-- One row per issued bearer token.
-- token_digest = HMAC-SHA-256(key, token) and is exactly 32 bytes.
-- digest_key_id is a non-secret key label embedded in the token, for example
-- cbk.<digest_key_id>.<base64url token>. The dot is not part of either part's
-- alphabet, so the boundaries are unambiguous. A future validator can select
-- the matching key from its own configuration. ON DELETE RESTRICT prevents
-- credentials from disappearing silently when a principal row is removed.
-- last_used_at is intentionally absent so the future validation path stays
-- read-only.
CREATE TABLE public.api_credential (
    id bigint GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    principal_id bigint NOT NULL
        REFERENCES public.api_principal (id) ON DELETE RESTRICT,
    digest_key_id text NOT NULL
        CHECK (digest_key_id ~ '^[A-Za-z0-9_-]{1,64}$'),
    token_digest bytea NOT NULL
        CHECK (octet_length(token_digest) = 32),
    issued_at timestamptz NOT NULL DEFAULT clock_timestamp(),
    expires_at timestamptz NOT NULL,
    revoked_at timestamptz,
    CONSTRAINT api_credential_digest_uq
        UNIQUE (digest_key_id, token_digest),
    CONSTRAINT api_credential_expiry_chk
        CHECK (isfinite(issued_at) AND isfinite(expires_at)
               AND expires_at > issued_at),
    CONSTRAINT api_credential_revoked_chk
        CHECK (revoked_at IS NULL
               OR (isfinite(revoked_at) AND revoked_at >= issued_at))
);

-- Supports "revoke every credential of this principal" without scanning.
CREATE INDEX api_credential_principal_idx
    ON public.api_credential (principal_id);

REVOKE ALL ON TABLE public.api_principal FROM PUBLIC;
REVOKE ALL ON TABLE public.api_credential FROM PUBLIC;
-- Before deployment, confirm the owner and application/reader roles. The future
-- validation path must run as a non-owner role with SELECT only on both tables;
-- issuance and revocation need INSERT/UPDATE and must stay on a separate role.
-- Running this migration revokes PUBLIC privileges on the two tables; it does
-- not create or change any role and grants no new access. This REVOKE does not
-- remove the owner's access or direct privileges held by other roles.

COMMIT;
