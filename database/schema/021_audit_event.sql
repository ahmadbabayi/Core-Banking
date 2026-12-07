-- Prepared for review. Do not execute without explicit approval.
-- Independent of 020_transaction_actor.sql.
BEGIN;

CREATE TABLE public.audit_event (
    id bigint GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    occurred_at timestamptz NOT NULL DEFAULT clock_timestamp(),
    event_version smallint NOT NULL DEFAULT 1 CHECK (event_version > 0),
    actor_identity_namespace text NOT NULL CHECK (actor_identity_namespace ~ '[^[:space:]]'),
    actor_kind text NOT NULL CHECK (actor_kind IN ('PERSON', 'SERVICE')),
    actor_id text NOT NULL CHECK (actor_id ~ '[^[:space:]]'),
    calling_service_identity_namespace text,
    calling_service_id text,
    action text NOT NULL CHECK (action ~ '[^[:space:]]'),
    resource_type text NOT NULL CHECK (resource_type ~ '[^[:space:]]'),
    resource_id text NOT NULL CHECK (resource_id ~ '[^[:space:]]'),
    outcome text NOT NULL CHECK (outcome = 'SUCCEEDED'),
    correlation_id text CHECK (correlation_id ~ '[^[:space:]]'),
    changes jsonb CHECK (jsonb_typeof(changes) = 'object'),
    CONSTRAINT audit_event_calling_service_chk CHECK (
        (calling_service_identity_namespace IS NULL AND calling_service_id IS NULL)
        OR (
            calling_service_identity_namespace IS NOT NULL
            AND calling_service_id IS NOT NULL
            AND calling_service_identity_namespace ~ '[^[:space:]]'
            AND calling_service_id ~ '[^[:space:]]'
        )
    )
);

CREATE INDEX audit_event_resource_history_idx
    ON public.audit_event (resource_type, resource_id, occurred_at, id);

REVOKE ALL ON TABLE public.audit_event FROM PUBLIC;
-- Before deployment, confirm the owner and application/reader roles and
-- inspect inherited/default privileges. Grant the non-owner writer INSERT
-- only; keep reading separate. Province event field allowlists and atomicity
-- with the Province update must be implemented in the application.

COMMIT;
