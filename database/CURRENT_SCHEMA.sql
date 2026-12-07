--
-- PostgreSQL database dump
--

\restrict x5YsEwZWnj5XJNLeMd6dwUcdyKN5uPe8fHXcNub1HNKET9TFSvCzbkVQvs9uVhj

-- Dumped from database version 15.20 (Debian 15.20-0+deb12u1)
-- Dumped by pg_dump version 15.20 (Debian 15.20-0+deb12u1)

SET statement_timeout = 0;
SET lock_timeout = 0;
SET idle_in_transaction_session_timeout = 0;
SET client_encoding = 'UTF8';
SET standard_conforming_strings = on;
SELECT pg_catalog.set_config('search_path', '', false);
SET check_function_bodies = false;
SET xmloption = content;
SET client_min_messages = warning;
SET row_security = off;

--
-- Name: btree_gist; Type: EXTENSION; Schema: -; Owner: -
--

CREATE EXTENSION IF NOT EXISTS btree_gist WITH SCHEMA public;


--
-- Name: EXTENSION btree_gist; Type: COMMENT; Schema: -; Owner: -
--

COMMENT ON EXTENSION btree_gist IS 'support for indexing common datatypes in GiST';


--
-- Name: hold_event_canonical_amount(numeric); Type: FUNCTION; Schema: public; Owner: -
--

CREATE FUNCTION public.hold_event_canonical_amount(p_amount numeric) RETURNS numeric
    LANGUAGE plpgsql IMMUTABLE STRICT
    AS $_$
DECLARE
    v_text TEXT;
BEGIN
    v_text := p_amount::text;

    IF v_text IN ('NaN', 'Infinity', '-Infinity') THEN
        RAISE EXCEPTION 'ACCOUNT_HOLD_EVENT_INVALID_AMOUNT'
            USING ERRCODE = '23514';
    END IF;

    IF position('.' IN v_text) > 0 THEN
        v_text := regexp_replace(v_text, '0+$', '');
        v_text := regexp_replace(v_text, '[.]$', '');
    END IF;

    RETURN v_text::numeric;
END;
$_$;


--
-- Name: hold_event_fingerprint(smallint, bigint, text, numeric, boolean, timestamp with time zone, text, text, text); Type: FUNCTION; Schema: public; Owner: -
--

CREATE FUNCTION public.hold_event_fingerprint(p_version smallint, p_hold_id bigint, p_event_type text, p_amount numeric, p_effective_at_provided boolean, p_effective_at timestamp with time zone, p_reason_code text, p_reference_type text, p_reference_id text) RETURNS text
    LANGUAGE plpgsql STABLE
    AS $$
BEGIN
    IF p_version = 1 THEN
        RETURN hold_event_fingerprint_v1(
            p_hold_id,
            p_event_type,
            p_amount,
            p_effective_at_provided,
            p_effective_at,
            p_reason_code,
            p_reference_type,
            p_reference_id
        );
    END IF;

    RAISE EXCEPTION 'ACCOUNT_HOLD_EVENT_FINGERPRINT_VERSION_UNSUPPORTED'
        USING ERRCODE = '0A000';
END;
$$;


--
-- Name: hold_event_fingerprint_v1(bigint, text, numeric, boolean, timestamp with time zone, text, text, text); Type: FUNCTION; Schema: public; Owner: -
--

CREATE FUNCTION public.hold_event_fingerprint_v1(p_hold_id bigint, p_event_type text, p_amount numeric, p_effective_at_provided boolean, p_effective_at timestamp with time zone, p_reason_code text, p_reference_type text, p_reference_id text) RETURNS text
    LANGUAGE plpgsql STABLE
    AS $$
DECLARE
    v_event_type TEXT;
    v_reason_code TEXT;
    v_reference_type TEXT;
    v_reference_id TEXT;
    v_amount_text TEXT;
    v_amount_provided TEXT;
    v_effective_text TEXT;
    v_payload TEXT;
BEGIN
    IF p_effective_at_provided IS NULL THEN
        RAISE EXCEPTION 'ACCOUNT_HOLD_EVENT_FINGERPRINT_INVALID'
            USING ERRCODE = '23514';
    END IF;

    v_event_type := hold_event_fp_trim(p_event_type);
    v_reason_code := hold_event_fp_trim(p_reason_code);
    v_reference_type := NULLIF(hold_event_fp_trim(p_reference_type), '');
    v_reference_id := NULLIF(hold_event_fp_trim(p_reference_id), '');

    IF v_event_type IS NULL OR v_event_type = '' THEN
        RAISE EXCEPTION 'ACCOUNT_HOLD_EVENT_FINGERPRINT_INVALID'
            USING ERRCODE = '23514';
    END IF;

    IF v_reason_code IS NULL OR v_reason_code = '' THEN
        RAISE EXCEPTION 'ACCOUNT_HOLD_EVENT_FINGERPRINT_INVALID'
            USING ERRCODE = '23514';
    END IF;

    IF v_event_type = 'PARTIAL_RELEASE' THEN
        IF p_amount IS NULL THEN
            RAISE EXCEPTION 'ACCOUNT_HOLD_EVENT_INVALID_AMOUNT'
                USING ERRCODE = '23514';
        END IF;

        v_amount_provided := '1';
        v_amount_text := hold_event_canonical_amount(p_amount)::text;
    ELSE
        v_amount_provided := '0';
        v_amount_text := '';
    END IF;

    IF p_effective_at_provided THEN
        IF p_effective_at IS NULL THEN
            RAISE EXCEPTION 'ACCOUNT_HOLD_EVENT_INVALID_EFFECTIVE_AT'
                USING ERRCODE = '23514';
        END IF;

        v_effective_text := to_char(
            date_trunc('milliseconds', p_effective_at) AT TIME ZONE 'UTC',
            'YYYY-MM-DD"T"HH24:MI:SS.MS"Z"'
        );
    ELSE
        v_effective_text := '';
    END IF;

    v_payload :=
        'HOLD_EVENT_FP' || chr(10) ||
        '1' || chr(10) ||
        'holdId=' || p_hold_id::text || chr(10) ||
        'eventType=' ||
            octet_length(convert_to(v_event_type, 'UTF8'))::text ||
            ':' || v_event_type || chr(10) ||
        'amountProvided=' || v_amount_provided || chr(10) ||
        'amount=' ||
            octet_length(convert_to(v_amount_text, 'UTF8'))::text ||
            ':' || v_amount_text || chr(10) ||
        'effectiveAtProvided=' ||
            CASE WHEN p_effective_at_provided THEN '1' ELSE '0' END ||
            chr(10) ||
        'effectiveAt=' ||
            octet_length(convert_to(v_effective_text, 'UTF8'))::text ||
            ':' || v_effective_text || chr(10) ||
        'reasonCode=' ||
            octet_length(convert_to(v_reason_code, 'UTF8'))::text ||
            ':' || v_reason_code || chr(10) ||
        'referenceType=' ||
            octet_length(convert_to(COALESCE(v_reference_type, ''), 'UTF8'))::text ||
            ':' || COALESCE(v_reference_type, '') || chr(10) ||
        'referenceId=' ||
            octet_length(convert_to(COALESCE(v_reference_id, ''), 'UTF8'))::text ||
            ':' || COALESCE(v_reference_id, '');

    -- Trailing newline after the last field.
    v_payload := v_payload || chr(10);

    RETURN encode(sha256(convert_to(v_payload, 'UTF8')), 'hex');
END;
$$;


--
-- Name: hold_event_fp_trim(text); Type: FUNCTION; Schema: public; Owner: -
--

CREATE FUNCTION public.hold_event_fp_trim(p_value text) RETURNS text
    LANGUAGE sql IMMUTABLE STRICT
    AS $$
    SELECT btrim(
        p_value,
        U&'\0009\000A\000B\000C\000D\0020\0085\00A0\1680\2000\2001\2002\2003\2004\2005\2006\2007\2008\2009\200A\2028\2029\202F\205F\3000'
    );
$$;


--
-- Name: prevent_account_hold_event_mutation(); Type: FUNCTION; Schema: public; Owner: -
--

CREATE FUNCTION public.prevent_account_hold_event_mutation() RETURNS trigger
    LANGUAGE plpgsql
    AS $$
BEGIN
    RAISE EXCEPTION 'ACCOUNT_HOLD_EVENTS_ARE_IMMUTABLE'
        USING ERRCODE = '23514';
END;
$$;


--
-- Name: protect_account_hold(); Type: FUNCTION; Schema: public; Owner: -
--

CREATE FUNCTION public.protect_account_hold() RETURNS trigger
    LANGUAGE plpgsql
    AS $$
BEGIN
    RAISE EXCEPTION 'ACCOUNT_HOLD_IS_IMMUTABLE'
        USING ERRCODE = '23514';
END;
$$;


--
-- Name: trg_aog_guard(); Type: FUNCTION; Schema: public; Owner: -
--

CREATE FUNCTION public.trg_aog_guard() RETURNS trigger
    LANGUAGE plpgsql
    AS $$
DECLARE
    act_product_id BIGINT;
    act_status     VARCHAR(20);
    act_from       TIMESTAMPTZ;
    act_to         TIMESTAMPTZ;
    acc_product_id BIGINT;
BEGIN
    IF TG_OP = 'DELETE' THEN
        RAISE EXCEPTION 'grant rows are immutable';
    END IF;

    IF NEW.limit_amount IS NULL
       OR NEW.limit_amount < 0
       OR NEW.limit_amount IN ('NaN'::numeric, 'Infinity'::numeric, '-Infinity'::numeric)
       OR NEW.limit_amount <> round(NEW.limit_amount, 8) THEN
        RAISE EXCEPTION 'invalid overdraft grant limit';
    END IF;

    IF TG_OP = 'INSERT' THEN
        IF NEW.state <> 'ACTIVE'
           OR NEW.superseded_at IS NOT NULL
           OR NEW.superseded_by IS NOT NULL
           OR NEW.supersede_reason IS NOT NULL
           OR NEW.revoked_at IS NOT NULL
           OR NEW.revoked_by IS NOT NULL
           OR NEW.revoke_reason IS NOT NULL THEN
            RAISE EXCEPTION 'a new grant must be ACTIVE without transition fields';
        END IF;
        IF NEW.effective_from <> NEW.created_at THEN
            RAISE EXCEPTION 'grant must start immediately at its writer timestamp';
        END IF;
        IF NEW.created_at > statement_timestamp() THEN
            RAISE EXCEPTION 'created_at cannot be future-dated';
        END IF;

        SELECT product_id, status, effective_from, effective_to
          INTO act_product_id, act_status, act_from, act_to
          FROM public.product_overdraft_activation
         WHERE id = NEW.activation_id;

        SELECT product_id
          INTO acc_product_id
          FROM public.account
         WHERE id = NEW.account_id;

        IF act_product_id IS DISTINCT FROM acc_product_id THEN
            RAISE EXCEPTION 'grant activation does not belong to the account product';
        END IF;
        IF act_status <> 'ACTIVE' THEN
            RAISE EXCEPTION 'cannot grant against a non-active activation';
        END IF;
        IF NEW.effective_from < act_from THEN
            RAISE EXCEPTION 'grant starts before the activation period';
        END IF;
        IF act_to IS NOT NULL
           AND (NEW.effective_to IS NULL OR NEW.effective_to > act_to) THEN
            RAISE EXCEPTION 'grant extends beyond the activation period';
        END IF;
        RETURN NEW;
    END IF;

    -- UPDATE: limit, identity, period and audit fields are immutable.
    IF NEW.id <> OLD.id
       OR NEW.account_id <> OLD.account_id
       OR NEW.activation_id <> OLD.activation_id
       OR NEW.limit_amount <> OLD.limit_amount
       OR NEW.effective_from <> OLD.effective_from
       OR NEW.effective_to IS DISTINCT FROM OLD.effective_to
       OR NEW.created_at <> OLD.created_at
       OR NEW.created_by <> OLD.created_by
       OR NEW.change_reason <> OLD.change_reason THEN
        RAISE EXCEPTION 'historical grant limit, identity, period and audit fields are immutable';
    END IF;
    IF OLD.state <> 'ACTIVE' THEN
        RAISE EXCEPTION 'historical grant is terminal';
    END IF;

    IF NEW.state = 'SUPERSEDED' THEN
        IF NEW.superseded_at IS NULL
           OR NEW.superseded_by IS NULL OR btrim(NEW.superseded_by) = ''
           OR NEW.supersede_reason IS NULL OR btrim(NEW.supersede_reason) = '' THEN
            RAISE EXCEPTION 'supersession requires actor and reason';
        END IF;
        IF NEW.superseded_at < OLD.created_at
           OR NEW.superseded_at > statement_timestamp() THEN
            RAISE EXCEPTION 'supersession cannot precede creation or be future-dated';
        END IF;
    ELSIF NEW.state = 'REVOKED' THEN
        IF NEW.revoked_at IS NULL
           OR NEW.revoked_by IS NULL OR btrim(NEW.revoked_by) = ''
           OR NEW.revoke_reason IS NULL OR btrim(NEW.revoke_reason) = '' THEN
            RAISE EXCEPTION 'revocation requires actor and reason';
        END IF;
        IF NEW.revoked_at < OLD.created_at
           OR NEW.revoked_at > statement_timestamp() THEN
            RAISE EXCEPTION 'revocation cannot precede creation or be future-dated';
        END IF;
    ELSE
        RAISE EXCEPTION 'an update must supersede or revoke the grant';
    END IF;
    RETURN NEW;
END;
$$;


--
-- Name: trg_poa_guard(); Type: FUNCTION; Schema: public; Owner: -
--

CREATE FUNCTION public.trg_poa_guard() RETURNS trigger
    LANGUAGE plpgsql
    AS $$
BEGIN
    IF TG_OP = 'DELETE' THEN
        RAISE EXCEPTION 'activation rows are immutable';
    END IF;

    IF TG_OP = 'INSERT' THEN
        IF NEW.status <> 'ACTIVE'
           OR NEW.revoked_at IS NOT NULL
           OR NEW.revoked_by IS NOT NULL
           OR NEW.revoke_reason IS NOT NULL THEN
            RAISE EXCEPTION 'activation must be inserted ACTIVE without revocation fields';
        END IF;
        IF NEW.effective_from <> NEW.created_at THEN
            RAISE EXCEPTION 'activation must start immediately at its writer timestamp';
        END IF;
        IF NEW.created_at > statement_timestamp() THEN
            RAISE EXCEPTION 'created_at cannot be future-dated';
        END IF;
        RETURN NEW;
    END IF;

    -- UPDATE: identity, period and creation audit are immutable,
    -- including the original scheduled expiry.
    IF NEW.id <> OLD.id
       OR NEW.product_id <> OLD.product_id
       OR NEW.effective_from <> OLD.effective_from
       OR NEW.effective_to IS DISTINCT FROM OLD.effective_to
       OR NEW.created_at <> OLD.created_at
       OR NEW.created_by <> OLD.created_by THEN
        RAISE EXCEPTION 'activation identity, period and creation audit fields are immutable';
    END IF;

    IF OLD.status = 'REVOKED' THEN
        RAISE EXCEPTION 'revocation is terminal for this activation id';
    END IF;
    IF NEW.status <> 'REVOKED' THEN
        RAISE EXCEPTION 'the only permitted transition is ACTIVE to REVOKED';
    END IF;
    IF NEW.revoked_at IS NULL
       OR NEW.revoked_by IS NULL OR btrim(NEW.revoked_by) = ''
       OR NEW.revoke_reason IS NULL OR btrim(NEW.revoke_reason) = '' THEN
        RAISE EXCEPTION 'revocation requires revoked_at, revoked_by and revoke_reason';
    END IF;
    IF NEW.revoked_at < OLD.created_at
       OR NEW.revoked_at > statement_timestamp() THEN
        RAISE EXCEPTION 'revocation cannot precede creation or be future-dated';
    END IF;
    RETURN NEW;
END;
$$;


--
-- Name: trg_pop_guard(); Type: FUNCTION; Schema: public; Owner: -
--

CREATE FUNCTION public.trg_pop_guard() RETURNS trigger
    LANGUAGE plpgsql
    AS $$
BEGIN
    IF TG_OP = 'DELETE' THEN
        RAISE EXCEPTION 'policy versions are immutable';
    END IF;

    IF NEW.limit_amount IS NULL
       OR NEW.limit_amount < 0
       OR NEW.limit_amount IN ('NaN'::numeric, 'Infinity'::numeric, '-Infinity'::numeric)
       OR NEW.limit_amount <> round(NEW.limit_amount, 8) THEN
        RAISE EXCEPTION 'invalid overdraft limit';
    END IF;

    IF TG_OP = 'INSERT' THEN
        IF NEW.superseded_at IS NOT NULL
           OR NEW.superseded_by IS NOT NULL
           OR NEW.supersede_reason IS NOT NULL THEN
            RAISE EXCEPTION 'a new policy version must be current';
        END IF;
        IF NEW.created_at > statement_timestamp() THEN
            RAISE EXCEPTION 'created_at cannot be future-dated';
        END IF;
        IF NOT EXISTS (
            SELECT 1
              FROM public.product_overdraft_activation
             WHERE id = NEW.activation_id
               AND status = 'ACTIVE') THEN
            RAISE EXCEPTION 'cannot set a current cap on a non-active activation';
        END IF;
        -- A row can still be marked ACTIVE after its scheduled expiry. A new
        -- current cap is rejected when the activation had already expired at
        -- the cap's writer timestamp; effective_to == created_at counts as
        -- expired. This mirrors the service-level editCap guard.
        IF EXISTS (
            SELECT 1
              FROM public.product_overdraft_activation
             WHERE id = NEW.activation_id
               AND effective_to IS NOT NULL
               AND effective_to <= NEW.created_at) THEN
            RAISE EXCEPTION 'cannot set a current cap on a naturally expired activation';
        END IF;
        RETURN NEW;
    END IF;

    -- UPDATE: only supersession, and every historical field is immutable.
    IF NEW.id <> OLD.id
       OR NEW.activation_id <> OLD.activation_id
       OR NEW.limit_amount <> OLD.limit_amount
       OR NEW.created_at <> OLD.created_at
       OR NEW.created_by <> OLD.created_by
       OR NEW.change_reason <> OLD.change_reason THEN
        RAISE EXCEPTION 'historical policy limit, identity and audit fields are immutable';
    END IF;
    IF OLD.superseded_at IS NOT NULL THEN
        RAISE EXCEPTION 'superseded policy version is terminal';
    END IF;
    IF NEW.superseded_at IS NULL
       OR NEW.superseded_by IS NULL OR btrim(NEW.superseded_by) = ''
       OR NEW.supersede_reason IS NULL OR btrim(NEW.supersede_reason) = '' THEN
        RAISE EXCEPTION 'the only permitted update is supersession with actor and reason';
    END IF;
    IF NEW.superseded_at < OLD.created_at
       OR NEW.superseded_at > statement_timestamp() THEN
        RAISE EXCEPTION 'supersession cannot precede creation or be future-dated';
    END IF;
    RETURN NEW;
END;
$$;


--
-- Name: validate_account_hold_event(); Type: FUNCTION; Schema: public; Owner: -
--

CREATE FUNCTION public.validate_account_hold_event() RETURNS trigger
    LANGUAGE plpgsql
    AS $_$
DECLARE
    v_hold account_hold%ROWTYPE;
    v_existing account_hold_events%ROWTYPE;
    v_released NUMERIC;
    v_remaining NUMERIC;
    v_now TIMESTAMPTZ;
    v_amount_text TEXT;
    v_expected_fingerprint TEXT;
    v_existing_is_legacy BOOLEAN;
BEGIN
    -- --------------------------------------------------------
    -- 1. New events must carry complete idempotency metadata.
    -- --------------------------------------------------------
    IF NEW.request_fingerprint IS NULL
       OR NEW.fingerprint_version IS NULL
       OR NEW.effective_at_provided IS NULL THEN
        RAISE EXCEPTION 'ACCOUNT_HOLD_EVENT_FINGERPRINT_REQUIRED'
            USING ERRCODE = '23514';
    END IF;

    IF NEW.request_fingerprint !~ '^[0-9a-f]{64}$' THEN
        RAISE EXCEPTION 'ACCOUNT_HOLD_EVENT_FINGERPRINT_INVALID'
            USING ERRCODE = '23514';
    END IF;

    IF NEW.fingerprint_version <> 1 THEN
        RAISE EXCEPTION 'ACCOUNT_HOLD_EVENT_FINGERPRINT_VERSION_UNSUPPORTED'
            USING ERRCODE = '0A000';
    END IF;

    -- --------------------------------------------------------
    -- 2. Normalize textual fields before fingerprint/business checks.
    -- --------------------------------------------------------
    NEW.event_type := hold_event_fp_trim(NEW.event_type);
    NEW.reason_code := hold_event_fp_trim(NEW.reason_code);
    NEW.reference_type := NULLIF(hold_event_fp_trim(NEW.reference_type), '');
    NEW.reference_id := NULLIF(hold_event_fp_trim(NEW.reference_id), '');

    IF NEW.event_type IS NULL
       OR NEW.event_type NOT IN (
            'PARTIAL_RELEASE',
            'FULL_RELEASE',
            'EXPIRY_RELEASE',
            'CANCELLATION_RELEASE'
       ) THEN
        RAISE EXCEPTION 'ACCOUNT_HOLD_EVENT_INVALID_EVENT_TYPE'
            USING ERRCODE = '23514';
    END IF;

    IF NEW.reason_code IS NULL OR NEW.reason_code = '' THEN
        RAISE EXCEPTION 'ACCOUNT_HOLD_EVENT_INVALID_REASON_CODE'
            USING ERRCODE = '23514';
    END IF;

    -- --------------------------------------------------------
    -- 3. Normalize effective_at.
    --    false: use the transaction default, not created_at and not
    --           clock_timestamp.
    --    true:  preserve the client timestamp, truncated to milliseconds.
    -- --------------------------------------------------------
    IF NEW.effective_at_provided THEN
        IF NEW.effective_at IS NULL THEN
            RAISE EXCEPTION 'ACCOUNT_HOLD_EVENT_INVALID_EFFECTIVE_AT'
                USING ERRCODE = '23514';
        END IF;

        NEW.effective_at := date_trunc('milliseconds', NEW.effective_at);
    ELSE
        NEW.effective_at := date_trunc('milliseconds', CURRENT_TIMESTAMP);
    END IF;

    -- --------------------------------------------------------
    -- 4. Normalize and validate the amount.
    --    Only PARTIAL_RELEASE contributes amount to the fingerprint.
    --
    --    account_hold_events.amount is unconstrained NUMERIC
    --    (atttypmod = -1), so PostgreSQL parses the input exactly and
    --    does not round it before this trigger. Keep it unconstrained.
    --    If a future migration introduces NUMERIC(p,s), PostgreSQL can
    --    round the input before this trigger and the original precision
    --    would no longer be detectable here.
    -- --------------------------------------------------------
    IF NEW.event_type = 'PARTIAL_RELEASE' THEN
        IF NEW.amount IS NULL THEN
            RAISE EXCEPTION 'ACCOUNT_HOLD_EVENT_INVALID_AMOUNT'
                USING ERRCODE = '23514';
        END IF;

        v_amount_text := hold_event_canonical_amount(NEW.amount)::text;

        IF v_amount_text !~ '^(0|[1-9][0-9]*)([.][0-9]{1,8})?$'
           OR v_amount_text !~ '[1-9]' THEN
            RAISE EXCEPTION 'ACCOUNT_HOLD_EVENT_INVALID_AMOUNT'
                USING ERRCODE = '23514';
        END IF;

        NEW.amount := v_amount_text::numeric;
    ELSE
        IF NEW.amount IS NULL
           OR NEW.amount::text IN ('NaN', 'Infinity', '-Infinity') THEN
            RAISE EXCEPTION 'ACCOUNT_HOLD_EVENT_INVALID_AMOUNT'
                USING ERRCODE = '23514';
        END IF;

        IF NEW.amount <= 0 THEN
            RAISE EXCEPTION 'ACCOUNT_HOLD_EVENT_INVALID_AMOUNT'
                USING ERRCODE = '23514';
        END IF;
    END IF;

    -- --------------------------------------------------------
    -- 5. Recompute the fingerprint from the normalized values.
    -- --------------------------------------------------------
    v_expected_fingerprint := hold_event_fingerprint(
        NEW.fingerprint_version,
        NEW.hold_id,
        NEW.event_type,
        NEW.amount,
        NEW.effective_at_provided,
        NEW.effective_at,
        NEW.reason_code,
        NEW.reference_type,
        NEW.reference_id
    );

    IF NEW.request_fingerprint IS DISTINCT FROM v_expected_fingerprint THEN
        RAISE EXCEPTION 'ACCOUNT_HOLD_EVENT_FINGERPRINT_MISMATCH'
            USING ERRCODE = '23514';
    END IF;

    -- --------------------------------------------------------
    -- 6. Lock the hold.
    -- --------------------------------------------------------
    SELECT *
      INTO v_hold
      FROM account_hold
     WHERE id = NEW.hold_id
     FOR UPDATE;

    IF NOT FOUND THEN
        RAISE EXCEPTION 'ACCOUNT_HOLD_NOT_FOUND'
            USING ERRCODE = '23503';
    END IF;

    -- Capture business-validation time only after the hold lock is held.
    -- This keeps expiry/effective-time checks based on the post-lock clock.
    v_now := clock_timestamp();

    -- --------------------------------------------------------
    -- 7. Idempotency before release validation.
    -- --------------------------------------------------------
    SELECT *
      INTO v_existing
      FROM account_hold_events
     WHERE hold_id = NEW.hold_id
       AND idempotency_key = NEW.idempotency_key;

    IF FOUND THEN
        v_existing_is_legacy := (
            v_existing.request_fingerprint IS NULL
            AND v_existing.fingerprint_version IS NULL
            AND v_existing.effective_at_provided IS NULL
        );

        -- Partially populated metadata is invalid data; fail closed.
        IF NOT v_existing_is_legacy
           AND (
               v_existing.request_fingerprint IS NULL
               OR v_existing.fingerprint_version IS NULL
               OR v_existing.effective_at_provided IS NULL
           ) THEN
            RAISE EXCEPTION 'ACCOUNT_HOLD_EVENT_FINGERPRINT_INVALID'
                USING ERRCODE = '23514';
        END IF;

        IF v_existing_is_legacy THEN
            -- Legacy rows have no fingerprint. Preserve the previous
            -- field-by-field comparison and the legacy time heuristic.
            IF v_existing.event_type = NEW.event_type
               AND v_existing.amount = NEW.amount
               AND v_existing.reference_type
                   IS NOT DISTINCT FROM NEW.reference_type
               AND v_existing.reference_id
                   IS NOT DISTINCT FROM NEW.reference_id
               AND v_existing.reason_code = NEW.reason_code
               AND (
                    (
                        NEW.effective_at_provided = FALSE
                        AND v_existing.effective_at =
                            date_trunc('milliseconds', v_existing.created_at)
                    )
                    OR
                    (
                        NEW.effective_at_provided = TRUE
                        AND v_existing.effective_at = NEW.effective_at
                        AND v_existing.effective_at <>
                            date_trunc('milliseconds', v_existing.created_at)
                    )
               ) THEN
                -- Exact Legacy retry: do not insert a duplicate event.
                RETURN NULL;
            END IF;
        ELSE
            -- Versioned rows compare only the stored version and the
            -- fingerprint. Never compare fingerprints across versions.
            IF v_existing.fingerprint_version = NEW.fingerprint_version
               AND v_existing.request_fingerprint
                   IS NOT DISTINCT FROM NEW.request_fingerprint THEN
                -- Exact retry: do not insert a duplicate event.
                RETURN NULL;
            END IF;
        END IF;

        RAISE EXCEPTION 'ACCOUNT_HOLD_IDEMPOTENCY_KEY_REUSED'
            USING ERRCODE = '23505';
    END IF;

    -- --------------------------------------------------------
    -- 8. Existing business validation (unchanged semantics).
    -- --------------------------------------------------------
    IF NEW.effective_at > v_now THEN
        RAISE EXCEPTION 'ACCOUNT_HOLD_EVENT_CANNOT_BE_FUTURE_DATED'
            USING ERRCODE = '23514';
    END IF;

    IF v_now < v_hold.effective_at THEN
        RAISE EXCEPTION 'ACCOUNT_HOLD_NOT_YET_EFFECTIVE'
            USING ERRCODE = '23514';
    END IF;

    IF NEW.effective_at < v_hold.effective_at THEN
        RAISE EXCEPTION 'ACCOUNT_HOLD_EVENT_BEFORE_EFFECTIVE_TIME'
            USING ERRCODE = '23514';
    END IF;

    IF NEW.event_type = 'EXPIRY_RELEASE' THEN
        IF v_hold.expires_at IS NULL
           OR v_now < v_hold.expires_at THEN
            RAISE EXCEPTION 'ACCOUNT_HOLD_NOT_EXPIRED'
                USING ERRCODE = '23514';
        END IF;
    ELSE
        IF v_hold.expires_at IS NOT NULL
           AND v_now >= v_hold.expires_at THEN
            RAISE EXCEPTION 'EXPIRED_HOLD_REQUIRES_EXPIRY_RELEASE'
                USING ERRCODE = '23514';
        END IF;
    END IF;

    SELECT COALESCE(SUM(amount), 0)
      INTO v_released
      FROM account_hold_events
     WHERE hold_id = NEW.hold_id;

    v_remaining := v_hold.amount - v_released;

    IF v_remaining <= 0 THEN
        RAISE EXCEPTION 'ACCOUNT_HOLD_ALREADY_FULLY_RELEASED'
            USING ERRCODE = '23514';
    END IF;

    IF NEW.amount > v_remaining THEN
        RAISE EXCEPTION 'ACCOUNT_HOLD_RELEASE_EXCEEDS_REMAINING_AMOUNT'
            USING ERRCODE = '23514';
    END IF;

    IF NEW.event_type = 'PARTIAL_RELEASE'
       AND NEW.amount >= v_remaining THEN
        RAISE EXCEPTION 'PARTIAL_RELEASE_MUST_BE_LESS_THAN_REMAINING_AMOUNT'
            USING ERRCODE = '23514';
    END IF;

    IF NEW.event_type IN (
        'FULL_RELEASE',
        'EXPIRY_RELEASE',
        'CANCELLATION_RELEASE'
    ) AND NEW.amount <> v_remaining THEN
        RAISE EXCEPTION 'FULL_RELEASE_MUST_MATCH_REMAINING_AMOUNT'
            USING ERRCODE = '23514';
    END IF;

    RETURN NEW;
END;
$_$;


SET default_tablespace = '';

SET default_table_access_method = heap;

--
-- Name: account; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.account (
    id bigint NOT NULL,
    account_number character(13) NOT NULL,
    account_type_id bigint NOT NULL,
    product_id bigint NOT NULL,
    currency_id bigint NOT NULL,
    opening_branch_id bigint NOT NULL,
    ledger_account_id bigint NOT NULL,
    status character varying(20) DEFAULT 'ACTIVE'::character varying NOT NULL,
    opened_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    closed_at timestamp without time zone,
    created_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    updated_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    product_ledger_mapping_id bigint NOT NULL,
    CONSTRAINT ck_account_closed_at CHECK (((closed_at IS NULL) OR (closed_at >= opened_at))),
    CONSTRAINT ck_account_number CHECK ((account_number ~ '^[0-9]{13}$'::text)),
    CONSTRAINT ck_account_status CHECK (((status)::text = ANY (ARRAY[('ACTIVE'::character varying)::text, ('DORMANT'::character varying)::text, ('BLOCKED'::character varying)::text, ('CLOSED'::character varying)::text])))
);


--
-- Name: account_authorization; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.account_authorization (
    id bigint NOT NULL,
    account_id bigint NOT NULL,
    customer_id bigint NOT NULL,
    authorization_type character varying(30) NOT NULL,
    valid_from date NOT NULL,
    valid_to date,
    status character varying(20) DEFAULT 'ACTIVE'::character varying NOT NULL,
    created_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    updated_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    CONSTRAINT ck_account_authorization_dates CHECK (((valid_to IS NULL) OR (valid_to >= valid_from))),
    CONSTRAINT ck_account_authorization_status CHECK (((status)::text = ANY (ARRAY[('ACTIVE'::character varying)::text, ('INACTIVE'::character varying)::text]))),
    CONSTRAINT ck_account_authorization_type CHECK (((authorization_type)::text = ANY (ARRAY[('POWER_OF_ATTORNEY'::character varying)::text, ('LEGAL_GUARDIAN'::character varying)::text, ('LEGAL_REPRESENTATIVE'::character varying)::text, ('AUTHORIZED_SIGNATORY'::character varying)::text])))
);


--
-- Name: account_authorization_id_seq; Type: SEQUENCE; Schema: public; Owner: -
--

ALTER TABLE public.account_authorization ALTER COLUMN id ADD GENERATED BY DEFAULT AS IDENTITY (
    SEQUENCE NAME public.account_authorization_id_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1
);


--
-- Name: account_balance; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.account_balance (
    account_id bigint NOT NULL,
    ledger_balance numeric DEFAULT 0 NOT NULL,
    available_balance numeric DEFAULT 0 NOT NULL,
    updated_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL
);


--
-- Name: account_balance_rule_override; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.account_balance_rule_override (
    id bigint NOT NULL,
    account_id bigint NOT NULL,
    minimum_balance numeric,
    overdraft_enabled boolean,
    overdraft_limit numeric,
    effective_from timestamp with time zone NOT NULL,
    effective_to timestamp with time zone,
    reason_code character varying(50) NOT NULL,
    reference_number character varying(100),
    created_at timestamp with time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    CONSTRAINT ck_account_balance_override_disabled CHECK (((overdraft_enabled IS DISTINCT FROM false) OR (overdraft_limit = (0)::numeric))),
    CONSTRAINT ck_account_balance_override_effective_dates CHECK (((effective_to IS NULL) OR (effective_to > effective_from))),
    CONSTRAINT ck_account_balance_override_has_setting CHECK (((minimum_balance IS NOT NULL) OR (overdraft_enabled IS NOT NULL))),
    CONSTRAINT ck_account_balance_override_limit CHECK (((overdraft_limit IS NULL) OR (overdraft_limit >= (0)::numeric))),
    CONSTRAINT ck_account_balance_override_minimum CHECK (((minimum_balance IS NULL) OR (minimum_balance >= (0)::numeric))),
    CONSTRAINT ck_account_balance_override_overdraft_pair CHECK (((overdraft_enabled IS NULL) = (overdraft_limit IS NULL))),
    CONSTRAINT ck_account_balance_override_reason CHECK ((btrim((reason_code)::text) <> ''::text))
);


--
-- Name: account_balance_rule_override_id_seq; Type: SEQUENCE; Schema: public; Owner: -
--

ALTER TABLE public.account_balance_rule_override ALTER COLUMN id ADD GENERATED BY DEFAULT AS IDENTITY (
    SEQUENCE NAME public.account_balance_rule_override_id_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1
);


--
-- Name: account_hold; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.account_hold (
    id bigint NOT NULL,
    account_id bigint NOT NULL,
    currency_id bigint NOT NULL,
    amount numeric NOT NULL,
    reason_code character varying(50) NOT NULL,
    reason_description text,
    reference_type character varying(50),
    reference_id character varying(100),
    created_at timestamp with time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    effective_at timestamp with time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    expires_at timestamp with time zone,
    idempotency_key character varying(100),
    request_fingerprint character varying(64),
    CONSTRAINT ck_account_hold_amount CHECK ((amount > (0)::numeric)),
    CONSTRAINT ck_account_hold_expiry CHECK (((expires_at IS NULL) OR (expires_at > effective_at))),
    CONSTRAINT ck_account_hold_reason CHECK ((btrim((reason_code)::text) <> ''::text)),
    CONSTRAINT ck_hold_fingerprint_length CHECK (((request_fingerprint IS NULL) OR (length((request_fingerprint)::text) = 64))),
    CONSTRAINT ck_hold_idempotency_key_length CHECK (((idempotency_key IS NULL) OR ((length(btrim((idempotency_key)::text)) >= 1) AND (length(btrim((idempotency_key)::text)) <= 100)))),
    CONSTRAINT ck_hold_idempotency_pair CHECK ((((idempotency_key IS NULL) AND (request_fingerprint IS NULL)) OR ((idempotency_key IS NOT NULL) AND (request_fingerprint IS NOT NULL))))
);


--
-- Name: account_hold_events; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.account_hold_events (
    id bigint NOT NULL,
    hold_id bigint NOT NULL,
    idempotency_key character varying(100) NOT NULL,
    event_type character varying(30) NOT NULL,
    amount numeric NOT NULL,
    effective_at timestamp with time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    created_at timestamp with time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    reference_type character varying(50),
    reference_id character varying(100),
    reason_code character varying(50) NOT NULL,
    request_fingerprint character varying(64),
    fingerprint_version smallint,
    effective_at_provided boolean,
    CONSTRAINT ck_account_hold_event_amount CHECK ((amount > (0)::numeric)),
    CONSTRAINT ck_account_hold_event_fingerprint_format CHECK (((request_fingerprint IS NULL) OR ((request_fingerprint)::text ~ '^[0-9a-f]{64}$'::text))),
    CONSTRAINT ck_account_hold_event_fingerprint_version CHECK (((fingerprint_version IS NULL) OR (fingerprint_version = 1))),
    CONSTRAINT ck_account_hold_event_idempotency_key CHECK ((btrim((idempotency_key)::text) <> ''::text)),
    CONSTRAINT ck_account_hold_event_idempotency_metadata CHECK ((((request_fingerprint IS NULL) AND (fingerprint_version IS NULL) AND (effective_at_provided IS NULL)) OR ((request_fingerprint IS NOT NULL) AND (fingerprint_version IS NOT NULL) AND (effective_at_provided IS NOT NULL)))),
    CONSTRAINT ck_account_hold_event_reason CHECK ((btrim((reason_code)::text) <> ''::text)),
    CONSTRAINT ck_account_hold_event_type CHECK (((event_type)::text = ANY (ARRAY[('PARTIAL_RELEASE'::character varying)::text, ('FULL_RELEASE'::character varying)::text, ('EXPIRY_RELEASE'::character varying)::text, ('CANCELLATION_RELEASE'::character varying)::text])))
);


--
-- Name: account_hold_events_id_seq; Type: SEQUENCE; Schema: public; Owner: -
--

ALTER TABLE public.account_hold_events ALTER COLUMN id ADD GENERATED BY DEFAULT AS IDENTITY (
    SEQUENCE NAME public.account_hold_events_id_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1
);


--
-- Name: account_hold_id_seq; Type: SEQUENCE; Schema: public; Owner: -
--

ALTER TABLE public.account_hold ALTER COLUMN id ADD GENERATED BY DEFAULT AS IDENTITY (
    SEQUENCE NAME public.account_hold_id_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1
);


--
-- Name: account_hold_status; Type: VIEW; Schema: public; Owner: -
--

CREATE VIEW public.account_hold_status AS
 WITH release_totals AS (
         SELECT h.id AS hold_id,
            COALESCE(sum(e.amount), (0)::numeric) AS released_amount,
            count(e.id) AS release_event_count,
            (array_agg(e.event_type ORDER BY e.id DESC) FILTER (WHERE (e.id IS NOT NULL)))[1] AS last_release_event_type
           FROM (public.account_hold h
             LEFT JOIN public.account_hold_events e ON ((e.hold_id = h.id)))
          GROUP BY h.id
        ), hold_amounts AS (
         SELECT h.id AS hold_id,
            h.account_id,
            h.currency_id,
            h.amount AS original_amount,
            (h.amount - r.released_amount) AS remaining_amount,
            h.reason_code,
            h.reason_description,
            h.reference_type,
            h.reference_id,
            h.created_at,
            h.effective_at,
            h.expires_at,
            r.release_event_count,
            r.last_release_event_type
           FROM (public.account_hold h
             JOIN release_totals r ON ((r.hold_id = h.id)))
        )
 SELECT hold_amounts.hold_id,
    hold_amounts.account_id,
    hold_amounts.currency_id,
    hold_amounts.original_amount,
    hold_amounts.remaining_amount,
    hold_amounts.reason_code,
    hold_amounts.reason_description,
    hold_amounts.reference_type,
    hold_amounts.reference_id,
    hold_amounts.created_at,
    hold_amounts.effective_at,
    hold_amounts.expires_at,
    hold_amounts.release_event_count,
    hold_amounts.last_release_event_type,
        CASE
            WHEN ((hold_amounts.remaining_amount = (0)::numeric) AND ((hold_amounts.last_release_event_type)::text = 'EXPIRY_RELEASE'::text)) THEN 'EXPIRED'::text
            WHEN ((hold_amounts.remaining_amount = (0)::numeric) AND ((hold_amounts.last_release_event_type)::text = 'CANCELLATION_RELEASE'::text)) THEN 'CANCELLED'::text
            WHEN (hold_amounts.remaining_amount = (0)::numeric) THEN 'RELEASED'::text
            WHEN (hold_amounts.effective_at > CURRENT_TIMESTAMP) THEN 'SCHEDULED'::text
            WHEN ((hold_amounts.expires_at IS NOT NULL) AND (hold_amounts.expires_at <= CURRENT_TIMESTAMP)) THEN 'EXPIRED'::text
            WHEN (hold_amounts.remaining_amount < hold_amounts.original_amount) THEN 'PARTIALLY_RELEASED'::text
            ELSE 'ACTIVE'::text
        END AS status,
        CASE
            WHEN (hold_amounts.effective_at > CURRENT_TIMESTAMP) THEN (0)::numeric
            WHEN ((hold_amounts.expires_at IS NOT NULL) AND (hold_amounts.expires_at <= CURRENT_TIMESTAMP)) THEN (0)::numeric
            ELSE GREATEST(hold_amounts.remaining_amount, (0)::numeric)
        END AS currently_blocked_amount
   FROM hold_amounts;


--
-- Name: account_id_seq; Type: SEQUENCE; Schema: public; Owner: -
--

ALTER TABLE public.account ALTER COLUMN id ADD GENERATED BY DEFAULT AS IDENTITY (
    SEQUENCE NAME public.account_id_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1
);


--
-- Name: account_mandate; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.account_mandate (
    id bigint NOT NULL,
    account_id bigint NOT NULL,
    name character varying(150) NOT NULL,
    valid_from date NOT NULL,
    valid_to date,
    status character varying(20) DEFAULT 'ACTIVE'::character varying NOT NULL,
    created_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    updated_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    CONSTRAINT ck_account_mandate_dates CHECK (((valid_to IS NULL) OR (valid_to >= valid_from))),
    CONSTRAINT ck_account_mandate_name CHECK (((name)::text <> ''::text)),
    CONSTRAINT ck_account_mandate_status CHECK (((status)::text = ANY (ARRAY[('ACTIVE'::character varying)::text, ('INACTIVE'::character varying)::text])))
);


--
-- Name: account_mandate_id_seq; Type: SEQUENCE; Schema: public; Owner: -
--

ALTER TABLE public.account_mandate ALTER COLUMN id ADD GENERATED BY DEFAULT AS IDENTITY (
    SEQUENCE NAME public.account_mandate_id_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1
);


--
-- Name: account_mandate_party; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.account_mandate_party (
    id bigint NOT NULL,
    mandate_id bigint NOT NULL,
    customer_id bigint NOT NULL,
    role character varying(30) DEFAULT 'SIGNATORY'::character varying NOT NULL,
    valid_from date NOT NULL,
    valid_to date,
    status character varying(20) DEFAULT 'ACTIVE'::character varying NOT NULL,
    created_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    updated_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    CONSTRAINT ck_account_mandate_party_dates CHECK (((valid_to IS NULL) OR (valid_to >= valid_from))),
    CONSTRAINT ck_account_mandate_party_role CHECK (((role)::text = 'SIGNATORY'::text)),
    CONSTRAINT ck_account_mandate_party_status CHECK (((status)::text = ANY (ARRAY[('ACTIVE'::character varying)::text, ('INACTIVE'::character varying)::text])))
);


--
-- Name: account_mandate_party_id_seq; Type: SEQUENCE; Schema: public; Owner: -
--

ALTER TABLE public.account_mandate_party ALTER COLUMN id ADD GENERATED BY DEFAULT AS IDENTITY (
    SEQUENCE NAME public.account_mandate_party_id_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1
);


--
-- Name: account_mandate_rule; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.account_mandate_rule (
    id bigint NOT NULL,
    mandate_id bigint NOT NULL,
    operation_type character varying(30) NOT NULL,
    required_signatures smallint NOT NULL,
    valid_from date NOT NULL,
    valid_to date,
    status character varying(20) DEFAULT 'ACTIVE'::character varying NOT NULL,
    created_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    updated_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    CONSTRAINT ck_account_mandate_rule_dates CHECK (((valid_to IS NULL) OR (valid_to >= valid_from))),
    CONSTRAINT ck_account_mandate_rule_operation CHECK (((operation_type)::text = ANY (ARRAY[('WITHDRAWAL'::character varying)::text, ('TRANSFER'::character varying)::text, ('PAYMENT'::character varying)::text, ('CLOSE_ACCOUNT'::character varying)::text]))),
    CONSTRAINT ck_account_mandate_rule_required_signatures CHECK ((required_signatures >= 1)),
    CONSTRAINT ck_account_mandate_rule_status CHECK (((status)::text = ANY (ARRAY[('ACTIVE'::character varying)::text, ('INACTIVE'::character varying)::text])))
);


--
-- Name: account_mandate_rule_id_seq; Type: SEQUENCE; Schema: public; Owner: -
--

ALTER TABLE public.account_mandate_rule ALTER COLUMN id ADD GENERATED BY DEFAULT AS IDENTITY (
    SEQUENCE NAME public.account_mandate_rule_id_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1
);


--
-- Name: account_overdraft_grant; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.account_overdraft_grant (
    id bigint NOT NULL,
    account_id bigint NOT NULL,
    activation_id bigint NOT NULL,
    limit_amount numeric NOT NULL,
    state character varying(20) DEFAULT 'ACTIVE'::character varying NOT NULL,
    effective_from timestamp with time zone NOT NULL,
    effective_to timestamp with time zone,
    created_at timestamp with time zone NOT NULL,
    created_by character varying(100) NOT NULL,
    change_reason character varying(200) NOT NULL,
    superseded_at timestamp with time zone,
    superseded_by character varying(100),
    supersede_reason character varying(200),
    revoked_at timestamp with time zone,
    revoked_by character varying(100),
    revoke_reason character varying(200),
    CONSTRAINT ck_aog_change_reason CHECK ((btrim((change_reason)::text) <> ''::text)),
    CONSTRAINT ck_aog_created_by CHECK ((btrim((created_by)::text) <> ''::text)),
    CONSTRAINT ck_aog_dates CHECK (((effective_to IS NULL) OR (effective_to > effective_from))),
    CONSTRAINT ck_aog_immediate_start CHECK ((effective_from = created_at)),
    CONSTRAINT ck_aog_limit_finite CHECK ((limit_amount <> ALL (ARRAY['NaN'::numeric, 'Infinity'::numeric, '-Infinity'::numeric]))),
    CONSTRAINT ck_aog_limit_nonnegative CHECK ((limit_amount >= (0)::numeric)),
    CONSTRAINT ck_aog_limit_scale CHECK ((limit_amount = round(limit_amount, 8))),
    CONSTRAINT ck_aog_state CHECK (((state)::text = ANY ((ARRAY['ACTIVE'::character varying, 'SUPERSEDED'::character varying, 'REVOKED'::character varying])::text[]))),
    CONSTRAINT ck_aog_state_shape CHECK (((((state)::text = 'ACTIVE'::text) AND (superseded_at IS NULL) AND (superseded_by IS NULL) AND (supersede_reason IS NULL) AND (revoked_at IS NULL) AND (revoked_by IS NULL) AND (revoke_reason IS NULL)) OR (((state)::text = 'SUPERSEDED'::text) AND (superseded_at IS NOT NULL) AND (superseded_by IS NOT NULL) AND (btrim((superseded_by)::text) <> ''::text) AND (supersede_reason IS NOT NULL) AND (btrim((supersede_reason)::text) <> ''::text) AND (superseded_at >= effective_from) AND (revoked_at IS NULL) AND (revoked_by IS NULL) AND (revoke_reason IS NULL)) OR (((state)::text = 'REVOKED'::text) AND (revoked_at IS NOT NULL) AND (revoked_by IS NOT NULL) AND (btrim((revoked_by)::text) <> ''::text) AND (revoke_reason IS NOT NULL) AND (btrim((revoke_reason)::text) <> ''::text) AND (revoked_at >= effective_from) AND (superseded_at IS NULL) AND (superseded_by IS NULL) AND (supersede_reason IS NULL))))
);


--
-- Name: account_overdraft_grant_id_seq; Type: SEQUENCE; Schema: public; Owner: -
--

ALTER TABLE public.account_overdraft_grant ALTER COLUMN id ADD GENERATED BY DEFAULT AS IDENTITY (
    SEQUENCE NAME public.account_overdraft_grant_id_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1
);


--
-- Name: account_owner; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.account_owner (
    id bigint NOT NULL,
    account_id bigint NOT NULL,
    customer_id bigint NOT NULL,
    valid_from date NOT NULL,
    valid_to date,
    status character varying(20) DEFAULT 'ACTIVE'::character varying NOT NULL,
    created_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    updated_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    CONSTRAINT ck_account_owner_dates CHECK (((valid_to IS NULL) OR (valid_to >= valid_from))),
    CONSTRAINT ck_account_owner_status CHECK (((status)::text = ANY (ARRAY[('ACTIVE'::character varying)::text, ('INACTIVE'::character varying)::text])))
);


--
-- Name: account_owner_id_seq; Type: SEQUENCE; Schema: public; Owner: -
--

ALTER TABLE public.account_owner ALTER COLUMN id ADD GENERATED BY DEFAULT AS IDENTITY (
    SEQUENCE NAME public.account_owner_id_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1
);


--
-- Name: account_type; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.account_type (
    id bigint NOT NULL,
    code character(2) NOT NULL,
    name character varying(100) NOT NULL,
    currency_id bigint NOT NULL,
    status character varying(20) DEFAULT 'ACTIVE'::character varying NOT NULL,
    created_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    updated_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    CONSTRAINT ck_account_type_code CHECK ((code ~ '^[0-9]{2}$'::text)),
    CONSTRAINT ck_account_type_name CHECK (((name)::text <> ''::text)),
    CONSTRAINT ck_account_type_status CHECK (((status)::text = ANY (ARRAY[('ACTIVE'::character varying)::text, ('INACTIVE'::character varying)::text])))
);


--
-- Name: account_type_account_serial; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.account_type_account_serial (
    account_type_id bigint NOT NULL,
    last_serial bigint DEFAULT 0 NOT NULL,
    updated_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    CONSTRAINT ck_account_type_account_serial_range CHECK (((last_serial >= 0) AND (last_serial <= '9999999999'::bigint)))
);


--
-- Name: account_type_id_seq; Type: SEQUENCE; Schema: public; Owner: -
--

ALTER TABLE public.account_type ALTER COLUMN id ADD GENERATED BY DEFAULT AS IDENTITY (
    SEQUENCE NAME public.account_type_id_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1
);


--
-- Name: api_credential; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.api_credential (
    id bigint NOT NULL,
    principal_id bigint NOT NULL,
    digest_key_id text NOT NULL,
    token_digest bytea NOT NULL,
    issued_at timestamp with time zone DEFAULT clock_timestamp() NOT NULL,
    expires_at timestamp with time zone NOT NULL,
    revoked_at timestamp with time zone,
    CONSTRAINT api_credential_digest_key_id_check CHECK ((digest_key_id ~ '^[A-Za-z0-9_-]{1,64}$'::text)),
    CONSTRAINT api_credential_expiry_chk CHECK ((isfinite(issued_at) AND isfinite(expires_at) AND (expires_at > issued_at))),
    CONSTRAINT api_credential_revoked_chk CHECK (((revoked_at IS NULL) OR (isfinite(revoked_at) AND (revoked_at >= issued_at)))),
    CONSTRAINT api_credential_token_digest_check CHECK ((octet_length(token_digest) = 32))
);


--
-- Name: api_credential_id_seq; Type: SEQUENCE; Schema: public; Owner: -
--

ALTER TABLE public.api_credential ALTER COLUMN id ADD GENERATED ALWAYS AS IDENTITY (
    SEQUENCE NAME public.api_credential_id_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1
);


--
-- Name: api_principal; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.api_principal (
    id bigint NOT NULL,
    identity_namespace text NOT NULL,
    principal_kind text NOT NULL,
    principal_key text NOT NULL,
    status text DEFAULT 'ACTIVE'::text NOT NULL,
    created_at timestamp with time zone DEFAULT clock_timestamp() NOT NULL,
    updated_at timestamp with time zone DEFAULT clock_timestamp() NOT NULL,
    CONSTRAINT api_principal_identity_namespace_check CHECK ((identity_namespace ~ '[^[:space:]]'::text)),
    CONSTRAINT api_principal_principal_key_check CHECK ((principal_key ~ '[^[:space:]]'::text)),
    CONSTRAINT api_principal_principal_kind_check CHECK ((principal_kind = ANY (ARRAY['PERSON'::text, 'SERVICE'::text]))),
    CONSTRAINT api_principal_status_check CHECK ((status = ANY (ARRAY['ACTIVE'::text, 'INACTIVE'::text])))
);


--
-- Name: api_principal_id_seq; Type: SEQUENCE; Schema: public; Owner: -
--

ALTER TABLE public.api_principal ALTER COLUMN id ADD GENERATED ALWAYS AS IDENTITY (
    SEQUENCE NAME public.api_principal_id_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1
);


--
-- Name: audit_event; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.audit_event (
    id bigint NOT NULL,
    occurred_at timestamp with time zone DEFAULT clock_timestamp() NOT NULL,
    event_version smallint DEFAULT 1 NOT NULL,
    actor_identity_namespace text NOT NULL,
    actor_kind text NOT NULL,
    actor_id text NOT NULL,
    calling_service_identity_namespace text,
    calling_service_id text,
    action text NOT NULL,
    resource_type text NOT NULL,
    resource_id text NOT NULL,
    outcome text NOT NULL,
    correlation_id text,
    changes jsonb,
    CONSTRAINT audit_event_action_check CHECK ((action ~ '[^[:space:]]'::text)),
    CONSTRAINT audit_event_actor_id_check CHECK ((actor_id ~ '[^[:space:]]'::text)),
    CONSTRAINT audit_event_actor_identity_namespace_check CHECK ((actor_identity_namespace ~ '[^[:space:]]'::text)),
    CONSTRAINT audit_event_actor_kind_check CHECK ((actor_kind = ANY (ARRAY['PERSON'::text, 'SERVICE'::text]))),
    CONSTRAINT audit_event_calling_service_chk CHECK ((((calling_service_identity_namespace IS NULL) AND (calling_service_id IS NULL)) OR ((calling_service_identity_namespace IS NOT NULL) AND (calling_service_id IS NOT NULL) AND (calling_service_identity_namespace ~ '[^[:space:]]'::text) AND (calling_service_id ~ '[^[:space:]]'::text)))),
    CONSTRAINT audit_event_changes_check CHECK ((jsonb_typeof(changes) = 'object'::text)),
    CONSTRAINT audit_event_correlation_id_check CHECK ((correlation_id ~ '[^[:space:]]'::text)),
    CONSTRAINT audit_event_event_version_check CHECK ((event_version > 0)),
    CONSTRAINT audit_event_outcome_check CHECK ((outcome = 'SUCCEEDED'::text)),
    CONSTRAINT audit_event_resource_id_check CHECK ((resource_id ~ '[^[:space:]]'::text)),
    CONSTRAINT audit_event_resource_type_check CHECK ((resource_type ~ '[^[:space:]]'::text))
);


--
-- Name: audit_event_id_seq; Type: SEQUENCE; Schema: public; Owner: -
--

ALTER TABLE public.audit_event ALTER COLUMN id ADD GENERATED ALWAYS AS IDENTITY (
    SEQUENCE NAME public.audit_event_id_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1
);


--
-- Name: branch; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.branch (
    id bigint NOT NULL,
    branch_code character(7) NOT NULL,
    name character varying(150) NOT NULL,
    city_id bigint NOT NULL,
    status character varying(20) DEFAULT 'ACTIVE'::character varying NOT NULL,
    created_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    updated_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    CONSTRAINT ck_branch_code CHECK ((branch_code ~ '^[0-9]{7}$'::text)),
    CONSTRAINT ck_branch_status CHECK (((status)::text = ANY (ARRAY[('ACTIVE'::character varying)::text, ('INACTIVE'::character varying)::text, ('CLOSED'::character varying)::text])))
);


--
-- Name: branch_id_seq; Type: SEQUENCE; Schema: public; Owner: -
--

ALTER TABLE public.branch ALTER COLUMN id ADD GENERATED BY DEFAULT AS IDENTITY (
    SEQUENCE NAME public.branch_id_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1
);


--
-- Name: city; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.city (
    id bigint NOT NULL,
    province_id bigint NOT NULL,
    code character varying(20) NOT NULL,
    name character varying(100) NOT NULL
);


--
-- Name: city_id_seq; Type: SEQUENCE; Schema: public; Owner: -
--

ALTER TABLE public.city ALTER COLUMN id ADD GENERATED BY DEFAULT AS IDENTITY (
    SEQUENCE NAME public.city_id_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1
);


--
-- Name: country; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.country (
    id bigint NOT NULL,
    code character(3) NOT NULL,
    name character varying(100) NOT NULL,
    CONSTRAINT ck_country_code CHECK ((code ~ '^[0-9]{3}$'::text))
);


--
-- Name: country_id_seq; Type: SEQUENCE; Schema: public; Owner: -
--

ALTER TABLE public.country ALTER COLUMN id ADD GENERATED BY DEFAULT AS IDENTITY (
    SEQUENCE NAME public.country_id_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1
);


--
-- Name: currency; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.currency (
    id bigint NOT NULL,
    code character(3) NOT NULL,
    numeric_code character(3) NOT NULL,
    name character varying(100) NOT NULL,
    minor_unit smallint NOT NULL,
    status character varying(20) DEFAULT 'ACTIVE'::character varying NOT NULL,
    created_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    updated_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    CONSTRAINT ck_currency_code CHECK ((code ~ '^[A-Z]{3}$'::text)),
    CONSTRAINT ck_currency_minor_unit CHECK (((minor_unit >= 0) AND (minor_unit <= 6))),
    CONSTRAINT ck_currency_numeric_code CHECK ((numeric_code ~ '^[0-9]{3}$'::text)),
    CONSTRAINT ck_currency_status CHECK (((status)::text = ANY (ARRAY[('ACTIVE'::character varying)::text, ('INACTIVE'::character varying)::text])))
);


--
-- Name: currency_id_seq; Type: SEQUENCE; Schema: public; Owner: -
--

ALTER TABLE public.currency ALTER COLUMN id ADD GENERATED BY DEFAULT AS IDENTITY (
    SEQUENCE NAME public.currency_id_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1
);


--
-- Name: customer; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.customer (
    id bigint NOT NULL,
    customer_number character(10) NOT NULL,
    customer_type character varying(20) NOT NULL,
    nationality_code character(3) NOT NULL,
    status character varying(20) DEFAULT 'ACTIVE'::character varying NOT NULL,
    created_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    updated_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    CONSTRAINT ck_customer_nationality_code CHECK ((nationality_code ~ '^[0-9]{3}$'::text)),
    CONSTRAINT ck_customer_number CHECK ((customer_number ~ '^[0-9]{10}$'::text)),
    CONSTRAINT ck_customer_status CHECK (((status)::text = ANY (ARRAY[('ACTIVE'::character varying)::text, ('INACTIVE'::character varying)::text, ('BLOCKED'::character varying)::text, ('CLOSED'::character varying)::text]))),
    CONSTRAINT ck_customer_type CHECK (((customer_type)::text = ANY (ARRAY[('INDIVIDUAL'::character varying)::text, ('LEGAL_ENTITY'::character varying)::text])))
);


--
-- Name: customer_id_seq; Type: SEQUENCE; Schema: public; Owner: -
--

CREATE SEQUENCE public.customer_id_seq
    START WITH 1003
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1;


--
-- Name: customer_id_seq1; Type: SEQUENCE; Schema: public; Owner: -
--

ALTER TABLE public.customer ALTER COLUMN id ADD GENERATED BY DEFAULT AS IDENTITY (
    SEQUENCE NAME public.customer_id_seq1
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1
);


--
-- Name: individual; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.individual (
    customer_id bigint NOT NULL,
    national_id character varying(20) NOT NULL,
    first_name character varying(100) NOT NULL,
    last_name character varying(100) NOT NULL,
    CONSTRAINT ck_individual_first_name CHECK (((first_name)::text <> ''::text)),
    CONSTRAINT ck_individual_last_name CHECK (((last_name)::text <> ''::text)),
    CONSTRAINT ck_individual_national_id CHECK (((national_id)::text <> ''::text))
);


--
-- Name: journal; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.journal (
    id bigint NOT NULL,
    transaction_id bigint NOT NULL,
    posting_date date DEFAULT CURRENT_DATE NOT NULL,
    value_date date DEFAULT CURRENT_DATE NOT NULL,
    status character varying(20) DEFAULT 'DRAFT'::character varying NOT NULL,
    description character varying(500),
    created_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    updated_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    CONSTRAINT ck_journal_status CHECK (((status)::text = ANY (ARRAY[('DRAFT'::character varying)::text, ('POSTED'::character varying)::text, ('REVERSED'::character varying)::text])))
);


--
-- Name: journal_entry; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.journal_entry (
    id bigint NOT NULL,
    journal_id bigint NOT NULL,
    sequence_no integer NOT NULL,
    ledger_account_id bigint NOT NULL,
    account_id bigint,
    currency_id bigint NOT NULL,
    debit_amount numeric DEFAULT 0 NOT NULL,
    credit_amount numeric DEFAULT 0 NOT NULL,
    description character varying(500),
    created_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    CONSTRAINT ck_journal_entry_credit CHECK ((credit_amount >= (0)::numeric)),
    CONSTRAINT ck_journal_entry_debit CHECK ((debit_amount >= (0)::numeric)),
    CONSTRAINT ck_journal_entry_debit_or_credit CHECK ((((debit_amount > (0)::numeric) AND (credit_amount = (0)::numeric)) OR ((debit_amount = (0)::numeric) AND (credit_amount > (0)::numeric)))),
    CONSTRAINT ck_journal_entry_sequence CHECK ((sequence_no > 0))
);


--
-- Name: journal_entry_id_seq; Type: SEQUENCE; Schema: public; Owner: -
--

ALTER TABLE public.journal_entry ALTER COLUMN id ADD GENERATED BY DEFAULT AS IDENTITY (
    SEQUENCE NAME public.journal_entry_id_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1
);


--
-- Name: journal_id_seq; Type: SEQUENCE; Schema: public; Owner: -
--

ALTER TABLE public.journal ALTER COLUMN id ADD GENERATED BY DEFAULT AS IDENTITY (
    SEQUENCE NAME public.journal_id_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1
);


--
-- Name: ledger_account; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.ledger_account (
    id bigint NOT NULL,
    code character(8) NOT NULL,
    name character varying(200) NOT NULL,
    account_category character varying(20) NOT NULL,
    parent_id bigint,
    currency_id bigint NOT NULL,
    is_postable boolean DEFAULT true NOT NULL,
    status character varying(20) DEFAULT 'ACTIVE'::character varying NOT NULL,
    created_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    updated_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    CONSTRAINT ck_ledger_account_category CHECK (((account_category)::text = ANY (ARRAY[('ASSET'::character varying)::text, ('LIABILITY'::character varying)::text, ('EQUITY'::character varying)::text, ('REVENUE'::character varying)::text, ('EXPENSE'::character varying)::text]))),
    CONSTRAINT ck_ledger_account_code CHECK ((code ~ '^[0-9]{8}$'::text)),
    CONSTRAINT ck_ledger_account_name CHECK (((name)::text <> ''::text)),
    CONSTRAINT ck_ledger_account_not_self_parent CHECK (((parent_id IS NULL) OR (parent_id <> id))),
    CONSTRAINT ck_ledger_account_status CHECK (((status)::text = ANY (ARRAY[('ACTIVE'::character varying)::text, ('INACTIVE'::character varying)::text])))
);


--
-- Name: ledger_account_balance; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.ledger_account_balance (
    ledger_account_id bigint NOT NULL,
    debit_total numeric DEFAULT 0 NOT NULL,
    credit_total numeric DEFAULT 0 NOT NULL,
    balance numeric DEFAULT 0 NOT NULL,
    updated_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    CONSTRAINT ck_ledger_account_balance_credit CHECK ((credit_total >= (0)::numeric)),
    CONSTRAINT ck_ledger_account_balance_debit CHECK ((debit_total >= (0)::numeric))
);


--
-- Name: ledger_account_id_seq; Type: SEQUENCE; Schema: public; Owner: -
--

ALTER TABLE public.ledger_account ALTER COLUMN id ADD GENERATED BY DEFAULT AS IDENTITY (
    SEQUENCE NAME public.ledger_account_id_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1
);


--
-- Name: legal_entity; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.legal_entity (
    customer_id bigint NOT NULL,
    legal_id character varying(30) NOT NULL,
    legal_name character varying(200) NOT NULL,
    registration_number character varying(50),
    CONSTRAINT ck_legal_entity_legal_id CHECK (((legal_id)::text <> ''::text)),
    CONSTRAINT ck_legal_entity_legal_name CHECK (((legal_name)::text <> ''::text))
);


--
-- Name: legal_entity_board_member; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.legal_entity_board_member (
    id bigint NOT NULL,
    legal_entity_customer_id bigint NOT NULL,
    customer_id bigint NOT NULL,
    "position" character varying(100) NOT NULL,
    start_date date NOT NULL,
    end_date date,
    status character varying(20) DEFAULT 'ACTIVE'::character varying NOT NULL,
    created_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    updated_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    CONSTRAINT ck_board_member_dates CHECK (((end_date IS NULL) OR (end_date >= start_date))),
    CONSTRAINT ck_board_member_not_same_customer CHECK ((legal_entity_customer_id <> customer_id)),
    CONSTRAINT ck_board_member_position CHECK ((("position")::text <> ''::text)),
    CONSTRAINT ck_board_member_status CHECK (((status)::text = ANY (ARRAY[('ACTIVE'::character varying)::text, ('INACTIVE'::character varying)::text])))
);


--
-- Name: legal_entity_board_member_id_seq; Type: SEQUENCE; Schema: public; Owner: -
--

ALTER TABLE public.legal_entity_board_member ALTER COLUMN id ADD GENERATED BY DEFAULT AS IDENTITY (
    SEQUENCE NAME public.legal_entity_board_member_id_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1
);


--
-- Name: legal_entity_shareholder; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.legal_entity_shareholder (
    id bigint NOT NULL,
    legal_entity_customer_id bigint NOT NULL,
    shareholder_customer_id bigint NOT NULL,
    ownership_percentage numeric(9,6),
    share_count numeric(20,6),
    start_date date NOT NULL,
    end_date date,
    status character varying(20) DEFAULT 'ACTIVE'::character varying NOT NULL,
    created_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    updated_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    CONSTRAINT ck_shareholder_dates CHECK (((end_date IS NULL) OR (end_date >= start_date))),
    CONSTRAINT ck_shareholder_not_same_customer CHECK ((legal_entity_customer_id <> shareholder_customer_id)),
    CONSTRAINT ck_shareholder_ownership_percentage CHECK (((ownership_percentage IS NULL) OR ((ownership_percentage > (0)::numeric) AND (ownership_percentage <= (100)::numeric)))),
    CONSTRAINT ck_shareholder_share_count CHECK (((share_count IS NULL) OR (share_count > (0)::numeric))),
    CONSTRAINT ck_shareholder_status CHECK (((status)::text = ANY (ARRAY[('ACTIVE'::character varying)::text, ('INACTIVE'::character varying)::text])))
);


--
-- Name: legal_entity_shareholder_id_seq; Type: SEQUENCE; Schema: public; Owner: -
--

ALTER TABLE public.legal_entity_shareholder ALTER COLUMN id ADD GENERATED BY DEFAULT AS IDENTITY (
    SEQUENCE NAME public.legal_entity_shareholder_id_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1
);


--
-- Name: product; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.product (
    id bigint NOT NULL,
    code character varying(50) NOT NULL,
    name character varying(150) NOT NULL,
    account_type_id bigint NOT NULL,
    currency_id bigint NOT NULL,
    status character varying(20) DEFAULT 'ACTIVE'::character varying NOT NULL,
    effective_from date NOT NULL,
    effective_to date,
    created_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    updated_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    CONSTRAINT ck_product_code CHECK (((code)::text <> ''::text)),
    CONSTRAINT ck_product_effective_dates CHECK (((effective_to IS NULL) OR (effective_to >= effective_from))),
    CONSTRAINT ck_product_name CHECK (((name)::text <> ''::text)),
    CONSTRAINT ck_product_status CHECK (((status)::text = ANY (ARRAY[('ACTIVE'::character varying)::text, ('INACTIVE'::character varying)::text])))
);


--
-- Name: product_balance_rule; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.product_balance_rule (
    id bigint NOT NULL,
    product_id bigint NOT NULL,
    minimum_balance numeric DEFAULT 0 NOT NULL,
    overdraft_enabled boolean DEFAULT false NOT NULL,
    overdraft_limit numeric DEFAULT 0 NOT NULL,
    effective_from timestamp with time zone NOT NULL,
    effective_to timestamp with time zone,
    created_at timestamp with time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    CONSTRAINT ck_product_balance_rule_effective_dates CHECK (((effective_to IS NULL) OR (effective_to > effective_from))),
    CONSTRAINT ck_product_balance_rule_minimum CHECK ((minimum_balance >= (0)::numeric)),
    CONSTRAINT ck_product_balance_rule_overdraft_disabled CHECK ((overdraft_enabled OR (overdraft_limit = (0)::numeric))),
    CONSTRAINT ck_product_balance_rule_overdraft_limit CHECK ((overdraft_limit >= (0)::numeric))
);


--
-- Name: product_balance_rule_id_seq; Type: SEQUENCE; Schema: public; Owner: -
--

ALTER TABLE public.product_balance_rule ALTER COLUMN id ADD GENERATED BY DEFAULT AS IDENTITY (
    SEQUENCE NAME public.product_balance_rule_id_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1
);


--
-- Name: product_id_seq; Type: SEQUENCE; Schema: public; Owner: -
--

ALTER TABLE public.product ALTER COLUMN id ADD GENERATED BY DEFAULT AS IDENTITY (
    SEQUENCE NAME public.product_id_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1
);


--
-- Name: product_ledger_mapping; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.product_ledger_mapping (
    id bigint NOT NULL,
    product_id bigint NOT NULL,
    account_type_id bigint NOT NULL,
    currency_id bigint NOT NULL,
    ledger_account_id bigint NOT NULL,
    status character varying(20) DEFAULT 'ACTIVE'::character varying NOT NULL,
    effective_from date NOT NULL,
    effective_to date,
    created_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    updated_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    CONSTRAINT ck_plm_effective_dates CHECK (((effective_to IS NULL) OR (effective_to > effective_from))),
    CONSTRAINT ck_plm_status CHECK (((status)::text = ANY (ARRAY[('ACTIVE'::character varying)::text, ('INACTIVE'::character varying)::text])))
);


--
-- Name: product_ledger_mapping_id_seq; Type: SEQUENCE; Schema: public; Owner: -
--

ALTER TABLE public.product_ledger_mapping ALTER COLUMN id ADD GENERATED BY DEFAULT AS IDENTITY (
    SEQUENCE NAME public.product_ledger_mapping_id_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1
);


--
-- Name: product_overdraft_activation; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.product_overdraft_activation (
    id bigint NOT NULL,
    product_id bigint NOT NULL,
    status character varying(20) DEFAULT 'ACTIVE'::character varying NOT NULL,
    effective_from timestamp with time zone NOT NULL,
    effective_to timestamp with time zone,
    created_at timestamp with time zone NOT NULL,
    created_by character varying(100) NOT NULL,
    revoked_at timestamp with time zone,
    revoked_by character varying(100),
    revoke_reason character varying(200),
    CONSTRAINT ck_poa_created_by CHECK ((btrim((created_by)::text) <> ''::text)),
    CONSTRAINT ck_poa_dates CHECK (((effective_to IS NULL) OR (effective_to > effective_from))),
    CONSTRAINT ck_poa_immediate_start CHECK ((effective_from = created_at)),
    CONSTRAINT ck_poa_revoke_state CHECK (((((status)::text = 'ACTIVE'::text) AND (revoked_at IS NULL) AND (revoked_by IS NULL) AND (revoke_reason IS NULL)) OR (((status)::text = 'REVOKED'::text) AND (revoked_at IS NOT NULL) AND (revoked_by IS NOT NULL) AND (btrim((revoked_by)::text) <> ''::text) AND (revoke_reason IS NOT NULL) AND (btrim((revoke_reason)::text) <> ''::text) AND (revoked_at >= effective_from)))),
    CONSTRAINT ck_poa_status CHECK (((status)::text = ANY ((ARRAY['ACTIVE'::character varying, 'REVOKED'::character varying])::text[])))
);


--
-- Name: product_overdraft_activation_id_seq; Type: SEQUENCE; Schema: public; Owner: -
--

ALTER TABLE public.product_overdraft_activation ALTER COLUMN id ADD GENERATED BY DEFAULT AS IDENTITY (
    SEQUENCE NAME public.product_overdraft_activation_id_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1
);


--
-- Name: product_overdraft_policy; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.product_overdraft_policy (
    id bigint NOT NULL,
    activation_id bigint NOT NULL,
    limit_amount numeric NOT NULL,
    created_at timestamp with time zone NOT NULL,
    created_by character varying(100) NOT NULL,
    change_reason character varying(200) NOT NULL,
    superseded_at timestamp with time zone,
    superseded_by character varying(100),
    supersede_reason character varying(200),
    CONSTRAINT ck_pop_change_reason CHECK ((btrim((change_reason)::text) <> ''::text)),
    CONSTRAINT ck_pop_created_by CHECK ((btrim((created_by)::text) <> ''::text)),
    CONSTRAINT ck_pop_limit_finite CHECK ((limit_amount <> ALL (ARRAY['NaN'::numeric, 'Infinity'::numeric, '-Infinity'::numeric]))),
    CONSTRAINT ck_pop_limit_nonnegative CHECK ((limit_amount >= (0)::numeric)),
    CONSTRAINT ck_pop_limit_scale CHECK ((limit_amount = round(limit_amount, 8))),
    CONSTRAINT ck_pop_supersede_shape CHECK ((((superseded_at IS NULL) AND (superseded_by IS NULL) AND (supersede_reason IS NULL)) OR ((superseded_at IS NOT NULL) AND (superseded_by IS NOT NULL) AND (btrim((superseded_by)::text) <> ''::text) AND (supersede_reason IS NOT NULL) AND (btrim((supersede_reason)::text) <> ''::text) AND (superseded_at >= created_at))))
);


--
-- Name: product_overdraft_policy_id_seq; Type: SEQUENCE; Schema: public; Owner: -
--

ALTER TABLE public.product_overdraft_policy ALTER COLUMN id ADD GENERATED BY DEFAULT AS IDENTITY (
    SEQUENCE NAME public.product_overdraft_policy_id_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1
);


--
-- Name: province; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.province (
    id bigint NOT NULL,
    country_id bigint NOT NULL,
    code character varying(20) NOT NULL,
    name character varying(100) NOT NULL
);


--
-- Name: province_id_seq; Type: SEQUENCE; Schema: public; Owner: -
--

ALTER TABLE public.province ALTER COLUMN id ADD GENERATED BY DEFAULT AS IDENTITY (
    SEQUENCE NAME public.province_id_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1
);


--
-- Name: transaction; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.transaction (
    id bigint NOT NULL,
    transaction_number character varying(50) NOT NULL,
    transaction_type character varying(20) NOT NULL,
    status character varying(20) DEFAULT 'INITIATED'::character varying NOT NULL,
    channel character varying(20) NOT NULL,
    amount numeric NOT NULL,
    currency_id bigint NOT NULL,
    reverses_transaction_id bigint,
    initiated_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    completed_at timestamp without time zone,
    description character varying(500),
    reference_number character varying(100),
    created_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    updated_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    idempotency_key character varying(100),
    request_fingerprint character varying(64),
    result_code character varying(100),
    result_message text,
    actor_identity_namespace text,
    actor_kind text,
    actor_id text,
    CONSTRAINT ck_transaction_amount CHECK ((amount > (0)::numeric)),
    CONSTRAINT ck_transaction_channel CHECK (((channel)::text = ANY (ARRAY[('BRANCH'::character varying)::text, ('ATM'::character varying)::text, ('MOBILE'::character varying)::text, ('INTERNET'::character varying)::text, ('API'::character varying)::text, ('SYSTEM'::character varying)::text]))),
    CONSTRAINT ck_transaction_completed_at CHECK (((completed_at IS NULL) OR (completed_at >= initiated_at))),
    CONSTRAINT ck_transaction_not_self_reversal CHECK (((reverses_transaction_id IS NULL) OR (reverses_transaction_id <> id))),
    CONSTRAINT ck_transaction_number CHECK (((transaction_number)::text <> ''::text)),
    CONSTRAINT ck_transaction_reversal_reference CHECK ((((transaction_type)::text <> 'REVERSAL'::text) OR (reverses_transaction_id IS NOT NULL))),
    CONSTRAINT ck_transaction_status CHECK (((status)::text = ANY (ARRAY[('INITIATED'::character varying)::text, ('PROCESSING'::character varying)::text, ('COMPLETED'::character varying)::text, ('REJECTED'::character varying)::text, ('FAILED'::character varying)::text, ('CANCELLED'::character varying)::text, ('REVERSED'::character varying)::text]))),
    CONSTRAINT ck_transaction_type CHECK (((transaction_type)::text = ANY (ARRAY[('DEPOSIT'::character varying)::text, ('WITHDRAWAL'::character varying)::text, ('TRANSFER'::character varying)::text, ('PAYMENT'::character varying)::text, ('FEE'::character varying)::text, ('REVERSAL'::character varying)::text]))),
    CONSTRAINT transaction_actor_all_or_none_chk CHECK ((((actor_identity_namespace IS NULL) AND (actor_kind IS NULL) AND (actor_id IS NULL)) OR ((actor_identity_namespace IS NOT NULL) AND (actor_kind IS NOT NULL) AND (actor_id IS NOT NULL)))),
    CONSTRAINT transaction_actor_values_chk CHECK ((((actor_identity_namespace IS NULL) OR (actor_identity_namespace ~ '[^[:space:]]'::text)) AND ((actor_kind IS NULL) OR (actor_kind = ANY (ARRAY['PERSON'::text, 'SERVICE'::text]))) AND ((actor_id IS NULL) OR (actor_id ~ '[^[:space:]]'::text))))
);


--
-- Name: transaction_entry; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.transaction_entry (
    id bigint NOT NULL,
    transaction_id bigint NOT NULL,
    account_id bigint NOT NULL,
    entry_type character varying(20) NOT NULL,
    amount numeric NOT NULL,
    currency_id bigint NOT NULL,
    sequence_no integer NOT NULL,
    description character varying(500),
    created_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    CONSTRAINT ck_transaction_entry_amount CHECK ((amount > (0)::numeric)),
    CONSTRAINT ck_transaction_entry_sequence CHECK ((sequence_no > 0)),
    CONSTRAINT ck_transaction_entry_type CHECK (((entry_type)::text = ANY (ARRAY[('SOURCE'::character varying)::text, ('DESTINATION'::character varying)::text])))
);


--
-- Name: transaction_entry_id_seq; Type: SEQUENCE; Schema: public; Owner: -
--

ALTER TABLE public.transaction_entry ALTER COLUMN id ADD GENERATED BY DEFAULT AS IDENTITY (
    SEQUENCE NAME public.transaction_entry_id_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1
);


--
-- Name: transaction_fee; Type: TABLE; Schema: public; Owner: -
--

CREATE TABLE public.transaction_fee (
    id bigint NOT NULL,
    transaction_id bigint NOT NULL,
    fee_type character varying(50) NOT NULL,
    amount numeric NOT NULL,
    currency_id bigint NOT NULL,
    ledger_account_id bigint NOT NULL,
    created_at timestamp without time zone DEFAULT CURRENT_TIMESTAMP NOT NULL,
    CONSTRAINT ck_transaction_fee_amount CHECK ((amount > (0)::numeric)),
    CONSTRAINT ck_transaction_fee_type CHECK (((fee_type)::text <> ''::text))
);


--
-- Name: transaction_fee_id_seq; Type: SEQUENCE; Schema: public; Owner: -
--

ALTER TABLE public.transaction_fee ALTER COLUMN id ADD GENERATED BY DEFAULT AS IDENTITY (
    SEQUENCE NAME public.transaction_fee_id_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1
);


--
-- Name: transaction_id_seq; Type: SEQUENCE; Schema: public; Owner: -
--

CREATE SEQUENCE public.transaction_id_seq
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1;


--
-- Name: transaction_id_seq1; Type: SEQUENCE; Schema: public; Owner: -
--

ALTER TABLE public.transaction ALTER COLUMN id ADD GENERATED BY DEFAULT AS IDENTITY (
    SEQUENCE NAME public.transaction_id_seq1
    START WITH 1
    INCREMENT BY 1
    NO MINVALUE
    NO MAXVALUE
    CACHE 1
);


--
-- Name: account_authorization account_authorization_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account_authorization
    ADD CONSTRAINT account_authorization_pkey PRIMARY KEY (id);


--
-- Name: account_balance account_balance_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account_balance
    ADD CONSTRAINT account_balance_pkey PRIMARY KEY (account_id);


--
-- Name: account_balance_rule_override account_balance_rule_override_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account_balance_rule_override
    ADD CONSTRAINT account_balance_rule_override_pkey PRIMARY KEY (id);


--
-- Name: account_hold_events account_hold_events_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account_hold_events
    ADD CONSTRAINT account_hold_events_pkey PRIMARY KEY (id);


--
-- Name: account_hold account_hold_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account_hold
    ADD CONSTRAINT account_hold_pkey PRIMARY KEY (id);


--
-- Name: account_mandate_party account_mandate_party_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account_mandate_party
    ADD CONSTRAINT account_mandate_party_pkey PRIMARY KEY (id);


--
-- Name: account_mandate account_mandate_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account_mandate
    ADD CONSTRAINT account_mandate_pkey PRIMARY KEY (id);


--
-- Name: account_mandate_rule account_mandate_rule_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account_mandate_rule
    ADD CONSTRAINT account_mandate_rule_pkey PRIMARY KEY (id);


--
-- Name: account_overdraft_grant account_overdraft_grant_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account_overdraft_grant
    ADD CONSTRAINT account_overdraft_grant_pkey PRIMARY KEY (id);


--
-- Name: account_owner account_owner_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account_owner
    ADD CONSTRAINT account_owner_pkey PRIMARY KEY (id);


--
-- Name: account account_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account
    ADD CONSTRAINT account_pkey PRIMARY KEY (id);


--
-- Name: account_type_account_serial account_type_account_serial_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account_type_account_serial
    ADD CONSTRAINT account_type_account_serial_pkey PRIMARY KEY (account_type_id);


--
-- Name: account_type account_type_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account_type
    ADD CONSTRAINT account_type_pkey PRIMARY KEY (id);


--
-- Name: api_credential api_credential_digest_uq; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.api_credential
    ADD CONSTRAINT api_credential_digest_uq UNIQUE (digest_key_id, token_digest);


--
-- Name: api_credential api_credential_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.api_credential
    ADD CONSTRAINT api_credential_pkey PRIMARY KEY (id);


--
-- Name: api_principal api_principal_identity_uq; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.api_principal
    ADD CONSTRAINT api_principal_identity_uq UNIQUE (identity_namespace, principal_kind, principal_key);


--
-- Name: api_principal api_principal_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.api_principal
    ADD CONSTRAINT api_principal_pkey PRIMARY KEY (id);


--
-- Name: audit_event audit_event_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.audit_event
    ADD CONSTRAINT audit_event_pkey PRIMARY KEY (id);


--
-- Name: branch branch_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.branch
    ADD CONSTRAINT branch_pkey PRIMARY KEY (id);


--
-- Name: city city_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.city
    ADD CONSTRAINT city_pkey PRIMARY KEY (id);


--
-- Name: country country_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.country
    ADD CONSTRAINT country_pkey PRIMARY KEY (id);


--
-- Name: currency currency_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.currency
    ADD CONSTRAINT currency_pkey PRIMARY KEY (id);


--
-- Name: customer customer_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.customer
    ADD CONSTRAINT customer_pkey PRIMARY KEY (id);


--
-- Name: account_balance_rule_override ex_account_balance_override_minimum_period; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account_balance_rule_override
    ADD CONSTRAINT ex_account_balance_override_minimum_period EXCLUDE USING gist (account_id WITH =, tstzrange(effective_from, effective_to, '[)'::text) WITH &&) WHERE ((minimum_balance IS NOT NULL));


--
-- Name: account_balance_rule_override ex_account_balance_override_overdraft_period; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account_balance_rule_override
    ADD CONSTRAINT ex_account_balance_override_overdraft_period EXCLUDE USING gist (account_id WITH =, tstzrange(effective_from, effective_to, '[)'::text) WITH &&) WHERE ((overdraft_enabled IS NOT NULL));


--
-- Name: product_ledger_mapping ex_plm_product_periods; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.product_ledger_mapping
    ADD CONSTRAINT ex_plm_product_periods EXCLUDE USING gist (product_id WITH =, daterange(effective_from, effective_to, '[)'::text) WITH &&);


--
-- Name: product_overdraft_activation ex_poa_period; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.product_overdraft_activation
    ADD CONSTRAINT ex_poa_period EXCLUDE USING gist (product_id WITH =, tstzrange(effective_from, LEAST(effective_to, revoked_at), '[)'::text) WITH &&);


--
-- Name: product_balance_rule ex_product_balance_rule_period; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.product_balance_rule
    ADD CONSTRAINT ex_product_balance_rule_period EXCLUDE USING gist (product_id WITH =, tstzrange(effective_from, effective_to, '[)'::text) WITH &&);


--
-- Name: individual individual_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.individual
    ADD CONSTRAINT individual_pkey PRIMARY KEY (customer_id);


--
-- Name: journal_entry journal_entry_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.journal_entry
    ADD CONSTRAINT journal_entry_pkey PRIMARY KEY (id);


--
-- Name: journal journal_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.journal
    ADD CONSTRAINT journal_pkey PRIMARY KEY (id);


--
-- Name: ledger_account_balance ledger_account_balance_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.ledger_account_balance
    ADD CONSTRAINT ledger_account_balance_pkey PRIMARY KEY (ledger_account_id);


--
-- Name: ledger_account ledger_account_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.ledger_account
    ADD CONSTRAINT ledger_account_pkey PRIMARY KEY (id);


--
-- Name: legal_entity_board_member legal_entity_board_member_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.legal_entity_board_member
    ADD CONSTRAINT legal_entity_board_member_pkey PRIMARY KEY (id);


--
-- Name: legal_entity legal_entity_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.legal_entity
    ADD CONSTRAINT legal_entity_pkey PRIMARY KEY (customer_id);


--
-- Name: legal_entity_shareholder legal_entity_shareholder_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.legal_entity_shareholder
    ADD CONSTRAINT legal_entity_shareholder_pkey PRIMARY KEY (id);


--
-- Name: product_balance_rule product_balance_rule_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.product_balance_rule
    ADD CONSTRAINT product_balance_rule_pkey PRIMARY KEY (id);


--
-- Name: product_ledger_mapping product_ledger_mapping_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.product_ledger_mapping
    ADD CONSTRAINT product_ledger_mapping_pkey PRIMARY KEY (id);


--
-- Name: product_overdraft_activation product_overdraft_activation_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.product_overdraft_activation
    ADD CONSTRAINT product_overdraft_activation_pkey PRIMARY KEY (id);


--
-- Name: product_overdraft_policy product_overdraft_policy_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.product_overdraft_policy
    ADD CONSTRAINT product_overdraft_policy_pkey PRIMARY KEY (id);


--
-- Name: product product_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.product
    ADD CONSTRAINT product_pkey PRIMARY KEY (id);


--
-- Name: province province_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.province
    ADD CONSTRAINT province_pkey PRIMARY KEY (id);


--
-- Name: transaction_entry transaction_entry_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.transaction_entry
    ADD CONSTRAINT transaction_entry_pkey PRIMARY KEY (id);


--
-- Name: transaction_fee transaction_fee_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.transaction_fee
    ADD CONSTRAINT transaction_fee_pkey PRIMARY KEY (id);


--
-- Name: transaction transaction_pkey; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.transaction
    ADD CONSTRAINT transaction_pkey PRIMARY KEY (id);


--
-- Name: account_hold_events uq_account_hold_event_idempotency; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account_hold_events
    ADD CONSTRAINT uq_account_hold_event_idempotency UNIQUE (hold_id, idempotency_key);


--
-- Name: account uq_account_id_currency; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account
    ADD CONSTRAINT uq_account_id_currency UNIQUE (id, currency_id);


--
-- Name: account uq_account_id_ledger_currency; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account
    ADD CONSTRAINT uq_account_id_ledger_currency UNIQUE (id, ledger_account_id, currency_id);


--
-- Name: account uq_account_number; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account
    ADD CONSTRAINT uq_account_number UNIQUE (account_number);


--
-- Name: account_type uq_account_type_code; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account_type
    ADD CONSTRAINT uq_account_type_code UNIQUE (code);


--
-- Name: account_type uq_account_type_id_currency; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account_type
    ADD CONSTRAINT uq_account_type_id_currency UNIQUE (id, currency_id);


--
-- Name: branch uq_branch_code; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.branch
    ADD CONSTRAINT uq_branch_code UNIQUE (branch_code);


--
-- Name: city uq_city_code; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.city
    ADD CONSTRAINT uq_city_code UNIQUE (code);


--
-- Name: country uq_country_code; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.country
    ADD CONSTRAINT uq_country_code UNIQUE (code);


--
-- Name: country uq_country_name; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.country
    ADD CONSTRAINT uq_country_name UNIQUE (name);


--
-- Name: currency uq_currency_code; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.currency
    ADD CONSTRAINT uq_currency_code UNIQUE (code);


--
-- Name: currency uq_currency_numeric_code; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.currency
    ADD CONSTRAINT uq_currency_numeric_code UNIQUE (numeric_code);


--
-- Name: customer uq_customer_number; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.customer
    ADD CONSTRAINT uq_customer_number UNIQUE (customer_number);


--
-- Name: individual uq_individual_national_id; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.individual
    ADD CONSTRAINT uq_individual_national_id UNIQUE (national_id);


--
-- Name: journal_entry uq_journal_entry_sequence; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.journal_entry
    ADD CONSTRAINT uq_journal_entry_sequence UNIQUE (journal_id, sequence_no);


--
-- Name: ledger_account uq_ledger_account_code; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.ledger_account
    ADD CONSTRAINT uq_ledger_account_code UNIQUE (code);


--
-- Name: ledger_account uq_ledger_account_id_currency; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.ledger_account
    ADD CONSTRAINT uq_ledger_account_id_currency UNIQUE (id, currency_id);


--
-- Name: legal_entity uq_legal_entity_legal_id; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.legal_entity
    ADD CONSTRAINT uq_legal_entity_legal_id UNIQUE (legal_id);


--
-- Name: product_ledger_mapping uq_plm_account_reference; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.product_ledger_mapping
    ADD CONSTRAINT uq_plm_account_reference UNIQUE (id, product_id, account_type_id, currency_id, ledger_account_id);


--
-- Name: product uq_product_code; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.product
    ADD CONSTRAINT uq_product_code UNIQUE (code);


--
-- Name: product uq_product_id_type_currency; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.product
    ADD CONSTRAINT uq_product_id_type_currency UNIQUE (id, account_type_id, currency_id);


--
-- Name: province uq_province_country_code; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.province
    ADD CONSTRAINT uq_province_country_code UNIQUE (country_id, code);


--
-- Name: transaction_entry uq_transaction_entry_sequence; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.transaction_entry
    ADD CONSTRAINT uq_transaction_entry_sequence UNIQUE (transaction_id, sequence_no);


--
-- Name: transaction uq_transaction_id_currency; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.transaction
    ADD CONSTRAINT uq_transaction_id_currency UNIQUE (id, currency_id);


--
-- Name: transaction uq_transaction_number; Type: CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.transaction
    ADD CONSTRAINT uq_transaction_number UNIQUE (transaction_number);


--
-- Name: api_credential_principal_idx; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX api_credential_principal_idx ON public.api_credential USING btree (principal_id);


--
-- Name: audit_event_resource_history_idx; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX audit_event_resource_history_idx ON public.audit_event USING btree (resource_type, resource_id, occurred_at, id);


--
-- Name: idx_account_account_type_id; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_account_account_type_id ON public.account USING btree (account_type_id);


--
-- Name: idx_account_authorization_customer_id; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_account_authorization_customer_id ON public.account_authorization USING btree (customer_id);


--
-- Name: idx_account_currency_id; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_account_currency_id ON public.account USING btree (currency_id);


--
-- Name: idx_account_ledger_account_id; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_account_ledger_account_id ON public.account USING btree (ledger_account_id);


--
-- Name: idx_account_mandate_account_id; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_account_mandate_account_id ON public.account_mandate USING btree (account_id);


--
-- Name: idx_account_mandate_party_customer_id; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_account_mandate_party_customer_id ON public.account_mandate_party USING btree (customer_id);


--
-- Name: idx_account_mandate_party_status; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_account_mandate_party_status ON public.account_mandate_party USING btree (status);


--
-- Name: idx_account_mandate_rule_status; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_account_mandate_rule_status ON public.account_mandate_rule USING btree (status);


--
-- Name: idx_account_mandate_status; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_account_mandate_status ON public.account_mandate USING btree (status);


--
-- Name: idx_account_opening_branch_id; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_account_opening_branch_id ON public.account USING btree (opening_branch_id);


--
-- Name: idx_account_owner_customer_id; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_account_owner_customer_id ON public.account_owner USING btree (customer_id);


--
-- Name: idx_account_product_id; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_account_product_id ON public.account USING btree (product_id);


--
-- Name: idx_account_product_ledger_mapping; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_account_product_ledger_mapping ON public.account USING btree (product_ledger_mapping_id);


--
-- Name: idx_account_status; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_account_status ON public.account USING btree (status);


--
-- Name: idx_account_type_currency_id; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_account_type_currency_id ON public.account_type USING btree (currency_id);


--
-- Name: idx_board_member_customer; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_board_member_customer ON public.legal_entity_board_member USING btree (customer_id);


--
-- Name: idx_board_member_legal_entity; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_board_member_legal_entity ON public.legal_entity_board_member USING btree (legal_entity_customer_id);


--
-- Name: idx_board_member_status; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_board_member_status ON public.legal_entity_board_member USING btree (status);


--
-- Name: idx_branch_city_id; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_branch_city_id ON public.branch USING btree (city_id);


--
-- Name: idx_city_province_id; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_city_province_id ON public.city USING btree (province_id);


--
-- Name: idx_customer_nationality_code; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_customer_nationality_code ON public.customer USING btree (nationality_code);


--
-- Name: idx_customer_status; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_customer_status ON public.customer USING btree (status);


--
-- Name: idx_journal_entry_account_id; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_journal_entry_account_id ON public.journal_entry USING btree (account_id);


--
-- Name: idx_journal_entry_currency_id; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_journal_entry_currency_id ON public.journal_entry USING btree (currency_id);


--
-- Name: idx_journal_entry_journal_id; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_journal_entry_journal_id ON public.journal_entry USING btree (journal_id);


--
-- Name: idx_journal_entry_ledger_account_id; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_journal_entry_ledger_account_id ON public.journal_entry USING btree (ledger_account_id);


--
-- Name: idx_journal_posting_date; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_journal_posting_date ON public.journal USING btree (posting_date);


--
-- Name: idx_journal_status; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_journal_status ON public.journal USING btree (status);


--
-- Name: idx_journal_transaction_id; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_journal_transaction_id ON public.journal USING btree (transaction_id);


--
-- Name: idx_journal_value_date; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_journal_value_date ON public.journal USING btree (value_date);


--
-- Name: idx_ledger_account_currency_id; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_ledger_account_currency_id ON public.ledger_account USING btree (currency_id);


--
-- Name: idx_ledger_account_parent_id; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_ledger_account_parent_id ON public.ledger_account USING btree (parent_id);


--
-- Name: idx_plm_ledger_account; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_plm_ledger_account ON public.product_ledger_mapping USING btree (ledger_account_id);


--
-- Name: idx_plm_product; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_plm_product ON public.product_ledger_mapping USING btree (product_id);


--
-- Name: idx_product_account_type_id; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_product_account_type_id ON public.product USING btree (account_type_id);


--
-- Name: idx_product_currency_id; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_product_currency_id ON public.product USING btree (currency_id);


--
-- Name: idx_province_country_id; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_province_country_id ON public.province USING btree (country_id);


--
-- Name: idx_shareholder_customer; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_shareholder_customer ON public.legal_entity_shareholder USING btree (shareholder_customer_id);


--
-- Name: idx_shareholder_legal_entity; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_shareholder_legal_entity ON public.legal_entity_shareholder USING btree (legal_entity_customer_id);


--
-- Name: idx_shareholder_status; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_shareholder_status ON public.legal_entity_shareholder USING btree (status);


--
-- Name: idx_transaction_channel; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_transaction_channel ON public.transaction USING btree (channel);


--
-- Name: idx_transaction_currency_id; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_transaction_currency_id ON public.transaction USING btree (currency_id);


--
-- Name: idx_transaction_entry_account_id; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_transaction_entry_account_id ON public.transaction_entry USING btree (account_id);


--
-- Name: idx_transaction_entry_currency_id; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_transaction_entry_currency_id ON public.transaction_entry USING btree (currency_id);


--
-- Name: idx_transaction_entry_transaction_id; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_transaction_entry_transaction_id ON public.transaction_entry USING btree (transaction_id);


--
-- Name: idx_transaction_fee_currency_id; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_transaction_fee_currency_id ON public.transaction_fee USING btree (currency_id);


--
-- Name: idx_transaction_fee_ledger_account_id; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_transaction_fee_ledger_account_id ON public.transaction_fee USING btree (ledger_account_id);


--
-- Name: idx_transaction_fee_transaction_id; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_transaction_fee_transaction_id ON public.transaction_fee USING btree (transaction_id);


--
-- Name: idx_transaction_initiated_at; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_transaction_initiated_at ON public.transaction USING btree (initiated_at);


--
-- Name: idx_transaction_reference_number; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_transaction_reference_number ON public.transaction USING btree (reference_number);


--
-- Name: idx_transaction_reverses_transaction_id; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_transaction_reverses_transaction_id ON public.transaction USING btree (reverses_transaction_id);


--
-- Name: idx_transaction_status; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_transaction_status ON public.transaction USING btree (status);


--
-- Name: idx_transaction_type; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX idx_transaction_type ON public.transaction USING btree (transaction_type);


--
-- Name: ix_account_balance_override_lookup; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX ix_account_balance_override_lookup ON public.account_balance_rule_override USING btree (account_id, effective_from DESC);


--
-- Name: ix_account_hold_account; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX ix_account_hold_account ON public.account_hold USING btree (account_id);


--
-- Name: ix_account_hold_events_hold; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX ix_account_hold_events_hold ON public.account_hold_events USING btree (hold_id, id);


--
-- Name: ix_account_hold_reference; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX ix_account_hold_reference ON public.account_hold USING btree (reference_type, reference_id) WHERE ((reference_type IS NOT NULL) AND (reference_id IS NOT NULL));


--
-- Name: ix_aog_lookup; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX ix_aog_lookup ON public.account_overdraft_grant USING btree (account_id, activation_id, state);


--
-- Name: ix_pop_activation; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX ix_pop_activation ON public.product_overdraft_policy USING btree (activation_id, created_at DESC);


--
-- Name: ix_product_balance_rule_lookup; Type: INDEX; Schema: public; Owner: -
--

CREATE INDEX ix_product_balance_rule_lookup ON public.product_balance_rule USING btree (product_id, effective_from DESC);


--
-- Name: uq_account_authorization_active; Type: INDEX; Schema: public; Owner: -
--

CREATE UNIQUE INDEX uq_account_authorization_active ON public.account_authorization USING btree (account_id, customer_id, authorization_type) WHERE ((status)::text = 'ACTIVE'::text);


--
-- Name: uq_account_mandate_party_active; Type: INDEX; Schema: public; Owner: -
--

CREATE UNIQUE INDEX uq_account_mandate_party_active ON public.account_mandate_party USING btree (mandate_id, customer_id) WHERE ((status)::text = 'ACTIVE'::text);


--
-- Name: uq_account_mandate_rule_active; Type: INDEX; Schema: public; Owner: -
--

CREATE UNIQUE INDEX uq_account_mandate_rule_active ON public.account_mandate_rule USING btree (mandate_id, operation_type) WHERE ((status)::text = 'ACTIVE'::text);


--
-- Name: uq_account_owner_active; Type: INDEX; Schema: public; Owner: -
--

CREATE UNIQUE INDEX uq_account_owner_active ON public.account_owner USING btree (account_id, customer_id) WHERE ((status)::text = 'ACTIVE'::text);


--
-- Name: uq_aog_one_active_per_activation; Type: INDEX; Schema: public; Owner: -
--

CREATE UNIQUE INDEX uq_aog_one_active_per_activation ON public.account_overdraft_grant USING btree (account_id, activation_id) WHERE ((state)::text = 'ACTIVE'::text);


--
-- Name: uq_hold_api_idempotency; Type: INDEX; Schema: public; Owner: -
--

CREATE UNIQUE INDEX uq_hold_api_idempotency ON public.account_hold USING btree (idempotency_key) WHERE (idempotency_key IS NOT NULL);


--
-- Name: uq_poa_one_active; Type: INDEX; Schema: public; Owner: -
--

CREATE UNIQUE INDEX uq_poa_one_active ON public.product_overdraft_activation USING btree (product_id) WHERE ((status)::text = 'ACTIVE'::text);


--
-- Name: uq_pop_current; Type: INDEX; Schema: public; Owner: -
--

CREATE UNIQUE INDEX uq_pop_current ON public.product_overdraft_policy USING btree (activation_id) WHERE (superseded_at IS NULL);


--
-- Name: uq_transaction_api_idempotency; Type: INDEX; Schema: public; Owner: -
--

CREATE UNIQUE INDEX uq_transaction_api_idempotency ON public.transaction USING btree (channel, idempotency_key) WHERE (((channel)::text = 'API'::text) AND (idempotency_key IS NOT NULL));


--
-- Name: account_hold_events trg_account_hold_event_immutable; Type: TRIGGER; Schema: public; Owner: -
--

CREATE TRIGGER trg_account_hold_event_immutable BEFORE DELETE OR UPDATE ON public.account_hold_events FOR EACH ROW EXECUTE FUNCTION public.prevent_account_hold_event_mutation();


--
-- Name: account_overdraft_grant trg_aog_guard; Type: TRIGGER; Schema: public; Owner: -
--

CREATE TRIGGER trg_aog_guard BEFORE INSERT OR DELETE OR UPDATE ON public.account_overdraft_grant FOR EACH ROW EXECUTE FUNCTION public.trg_aog_guard();


--
-- Name: product_overdraft_activation trg_poa_guard; Type: TRIGGER; Schema: public; Owner: -
--

CREATE TRIGGER trg_poa_guard BEFORE INSERT OR DELETE OR UPDATE ON public.product_overdraft_activation FOR EACH ROW EXECUTE FUNCTION public.trg_poa_guard();


--
-- Name: product_overdraft_policy trg_pop_guard; Type: TRIGGER; Schema: public; Owner: -
--

CREATE TRIGGER trg_pop_guard BEFORE INSERT OR DELETE OR UPDATE ON public.product_overdraft_policy FOR EACH ROW EXECUTE FUNCTION public.trg_pop_guard();


--
-- Name: account_hold trg_protect_account_hold; Type: TRIGGER; Schema: public; Owner: -
--

CREATE TRIGGER trg_protect_account_hold BEFORE DELETE OR UPDATE ON public.account_hold FOR EACH ROW EXECUTE FUNCTION public.protect_account_hold();


--
-- Name: account_hold_events trg_validate_account_hold_event; Type: TRIGGER; Schema: public; Owner: -
--

CREATE TRIGGER trg_validate_account_hold_event BEFORE INSERT ON public.account_hold_events FOR EACH ROW EXECUTE FUNCTION public.validate_account_hold_event();


--
-- Name: api_credential api_credential_principal_id_fkey; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.api_credential
    ADD CONSTRAINT api_credential_principal_id_fkey FOREIGN KEY (principal_id) REFERENCES public.api_principal(id) ON DELETE RESTRICT;


--
-- Name: account fk_account_account_type; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account
    ADD CONSTRAINT fk_account_account_type FOREIGN KEY (account_type_id) REFERENCES public.account_type(id);


--
-- Name: account_authorization fk_account_authorization_account; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account_authorization
    ADD CONSTRAINT fk_account_authorization_account FOREIGN KEY (account_id) REFERENCES public.account(id);


--
-- Name: account_authorization fk_account_authorization_customer; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account_authorization
    ADD CONSTRAINT fk_account_authorization_customer FOREIGN KEY (customer_id) REFERENCES public.customer(id);


--
-- Name: account_balance fk_account_balance_account; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account_balance
    ADD CONSTRAINT fk_account_balance_account FOREIGN KEY (account_id) REFERENCES public.account(id) ON DELETE CASCADE;


--
-- Name: account_balance_rule_override fk_account_balance_rule_override_account; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account_balance_rule_override
    ADD CONSTRAINT fk_account_balance_rule_override_account FOREIGN KEY (account_id) REFERENCES public.account(id) ON DELETE RESTRICT;


--
-- Name: account fk_account_currency; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account
    ADD CONSTRAINT fk_account_currency FOREIGN KEY (currency_id) REFERENCES public.currency(id);


--
-- Name: account_hold fk_account_hold_account_currency; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account_hold
    ADD CONSTRAINT fk_account_hold_account_currency FOREIGN KEY (account_id, currency_id) REFERENCES public.account(id, currency_id) ON DELETE RESTRICT;


--
-- Name: account_hold_events fk_account_hold_event_hold; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account_hold_events
    ADD CONSTRAINT fk_account_hold_event_hold FOREIGN KEY (hold_id) REFERENCES public.account_hold(id) ON DELETE RESTRICT;


--
-- Name: account fk_account_ledger_account; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account
    ADD CONSTRAINT fk_account_ledger_account FOREIGN KEY (ledger_account_id) REFERENCES public.ledger_account(id);


--
-- Name: account fk_account_ledger_currency; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account
    ADD CONSTRAINT fk_account_ledger_currency FOREIGN KEY (ledger_account_id, currency_id) REFERENCES public.ledger_account(id, currency_id);


--
-- Name: account_mandate fk_account_mandate_account; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account_mandate
    ADD CONSTRAINT fk_account_mandate_account FOREIGN KEY (account_id) REFERENCES public.account(id);


--
-- Name: account_mandate_party fk_account_mandate_party_customer; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account_mandate_party
    ADD CONSTRAINT fk_account_mandate_party_customer FOREIGN KEY (customer_id) REFERENCES public.customer(id);


--
-- Name: account_mandate_party fk_account_mandate_party_mandate; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account_mandate_party
    ADD CONSTRAINT fk_account_mandate_party_mandate FOREIGN KEY (mandate_id) REFERENCES public.account_mandate(id) ON DELETE CASCADE;


--
-- Name: account_mandate_rule fk_account_mandate_rule_mandate; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account_mandate_rule
    ADD CONSTRAINT fk_account_mandate_rule_mandate FOREIGN KEY (mandate_id) REFERENCES public.account_mandate(id) ON DELETE CASCADE;


--
-- Name: account fk_account_opening_branch; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account
    ADD CONSTRAINT fk_account_opening_branch FOREIGN KEY (opening_branch_id) REFERENCES public.branch(id);


--
-- Name: account_owner fk_account_owner_account; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account_owner
    ADD CONSTRAINT fk_account_owner_account FOREIGN KEY (account_id) REFERENCES public.account(id);


--
-- Name: account_owner fk_account_owner_customer; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account_owner
    ADD CONSTRAINT fk_account_owner_customer FOREIGN KEY (customer_id) REFERENCES public.customer(id);


--
-- Name: account fk_account_product_ledger_mapping; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account
    ADD CONSTRAINT fk_account_product_ledger_mapping FOREIGN KEY (product_ledger_mapping_id, product_id, account_type_id, currency_id, ledger_account_id) REFERENCES public.product_ledger_mapping(id, product_id, account_type_id, currency_id, ledger_account_id);


--
-- Name: account fk_account_product_type_currency; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account
    ADD CONSTRAINT fk_account_product_type_currency FOREIGN KEY (product_id, account_type_id, currency_id) REFERENCES public.product(id, account_type_id, currency_id);


--
-- Name: account_type_account_serial fk_account_type_account_serial_type; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account_type_account_serial
    ADD CONSTRAINT fk_account_type_account_serial_type FOREIGN KEY (account_type_id) REFERENCES public.account_type(id);


--
-- Name: account_type fk_account_type_currency; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account_type
    ADD CONSTRAINT fk_account_type_currency FOREIGN KEY (currency_id) REFERENCES public.currency(id);


--
-- Name: account_overdraft_grant fk_aog_account; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account_overdraft_grant
    ADD CONSTRAINT fk_aog_account FOREIGN KEY (account_id) REFERENCES public.account(id) ON DELETE RESTRICT;


--
-- Name: account_overdraft_grant fk_aog_activation; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.account_overdraft_grant
    ADD CONSTRAINT fk_aog_activation FOREIGN KEY (activation_id) REFERENCES public.product_overdraft_activation(id) ON DELETE RESTRICT;


--
-- Name: legal_entity_board_member fk_board_member_customer; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.legal_entity_board_member
    ADD CONSTRAINT fk_board_member_customer FOREIGN KEY (customer_id) REFERENCES public.customer(id);


--
-- Name: legal_entity_board_member fk_board_member_legal_entity; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.legal_entity_board_member
    ADD CONSTRAINT fk_board_member_legal_entity FOREIGN KEY (legal_entity_customer_id) REFERENCES public.customer(id);


--
-- Name: branch fk_branch_city; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.branch
    ADD CONSTRAINT fk_branch_city FOREIGN KEY (city_id) REFERENCES public.city(id);


--
-- Name: city fk_city_province; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.city
    ADD CONSTRAINT fk_city_province FOREIGN KEY (province_id) REFERENCES public.province(id);


--
-- Name: customer fk_customer_nationality; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.customer
    ADD CONSTRAINT fk_customer_nationality FOREIGN KEY (nationality_code) REFERENCES public.country(code);


--
-- Name: individual fk_individual_customer; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.individual
    ADD CONSTRAINT fk_individual_customer FOREIGN KEY (customer_id) REFERENCES public.customer(id) ON DELETE CASCADE;


--
-- Name: journal_entry fk_journal_entry_account; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.journal_entry
    ADD CONSTRAINT fk_journal_entry_account FOREIGN KEY (account_id) REFERENCES public.account(id);


--
-- Name: journal_entry fk_journal_entry_account_currency; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.journal_entry
    ADD CONSTRAINT fk_journal_entry_account_currency FOREIGN KEY (account_id, currency_id) REFERENCES public.account(id, currency_id);


--
-- Name: journal_entry fk_journal_entry_account_ledger_currency; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.journal_entry
    ADD CONSTRAINT fk_journal_entry_account_ledger_currency FOREIGN KEY (account_id, ledger_account_id, currency_id) REFERENCES public.account(id, ledger_account_id, currency_id);


--
-- Name: journal_entry fk_journal_entry_currency; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.journal_entry
    ADD CONSTRAINT fk_journal_entry_currency FOREIGN KEY (currency_id) REFERENCES public.currency(id);


--
-- Name: journal_entry fk_journal_entry_journal; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.journal_entry
    ADD CONSTRAINT fk_journal_entry_journal FOREIGN KEY (journal_id) REFERENCES public.journal(id) ON DELETE CASCADE;


--
-- Name: journal_entry fk_journal_entry_ledger_account; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.journal_entry
    ADD CONSTRAINT fk_journal_entry_ledger_account FOREIGN KEY (ledger_account_id) REFERENCES public.ledger_account(id);


--
-- Name: journal_entry fk_journal_entry_ledger_currency; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.journal_entry
    ADD CONSTRAINT fk_journal_entry_ledger_currency FOREIGN KEY (ledger_account_id, currency_id) REFERENCES public.ledger_account(id, currency_id);


--
-- Name: journal fk_journal_transaction; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.journal
    ADD CONSTRAINT fk_journal_transaction FOREIGN KEY (transaction_id) REFERENCES public.transaction(id);


--
-- Name: ledger_account_balance fk_ledger_account_balance_ledger_account; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.ledger_account_balance
    ADD CONSTRAINT fk_ledger_account_balance_ledger_account FOREIGN KEY (ledger_account_id) REFERENCES public.ledger_account(id) ON DELETE CASCADE;


--
-- Name: ledger_account fk_ledger_account_currency; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.ledger_account
    ADD CONSTRAINT fk_ledger_account_currency FOREIGN KEY (currency_id) REFERENCES public.currency(id);


--
-- Name: ledger_account fk_ledger_account_parent; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.ledger_account
    ADD CONSTRAINT fk_ledger_account_parent FOREIGN KEY (parent_id) REFERENCES public.ledger_account(id);


--
-- Name: ledger_account fk_ledger_account_parent_currency; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.ledger_account
    ADD CONSTRAINT fk_ledger_account_parent_currency FOREIGN KEY (parent_id, currency_id) REFERENCES public.ledger_account(id, currency_id);


--
-- Name: legal_entity fk_legal_entity_customer; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.legal_entity
    ADD CONSTRAINT fk_legal_entity_customer FOREIGN KEY (customer_id) REFERENCES public.customer(id) ON DELETE CASCADE;


--
-- Name: product_ledger_mapping fk_plm_ledger_currency; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.product_ledger_mapping
    ADD CONSTRAINT fk_plm_ledger_currency FOREIGN KEY (ledger_account_id, currency_id) REFERENCES public.ledger_account(id, currency_id);


--
-- Name: product_ledger_mapping fk_plm_product_type_currency; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.product_ledger_mapping
    ADD CONSTRAINT fk_plm_product_type_currency FOREIGN KEY (product_id, account_type_id, currency_id) REFERENCES public.product(id, account_type_id, currency_id);


--
-- Name: product_overdraft_activation fk_poa_product; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.product_overdraft_activation
    ADD CONSTRAINT fk_poa_product FOREIGN KEY (product_id) REFERENCES public.product(id) ON DELETE RESTRICT;


--
-- Name: product_overdraft_policy fk_pop_activation; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.product_overdraft_policy
    ADD CONSTRAINT fk_pop_activation FOREIGN KEY (activation_id) REFERENCES public.product_overdraft_activation(id) ON DELETE RESTRICT;


--
-- Name: product fk_product_account_type_currency; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.product
    ADD CONSTRAINT fk_product_account_type_currency FOREIGN KEY (account_type_id, currency_id) REFERENCES public.account_type(id, currency_id);


--
-- Name: product_balance_rule fk_product_balance_rule_product; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.product_balance_rule
    ADD CONSTRAINT fk_product_balance_rule_product FOREIGN KEY (product_id) REFERENCES public.product(id) ON DELETE RESTRICT;


--
-- Name: product fk_product_currency; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.product
    ADD CONSTRAINT fk_product_currency FOREIGN KEY (currency_id) REFERENCES public.currency(id);


--
-- Name: province fk_province_country; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.province
    ADD CONSTRAINT fk_province_country FOREIGN KEY (country_id) REFERENCES public.country(id);


--
-- Name: legal_entity_shareholder fk_shareholder_customer; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.legal_entity_shareholder
    ADD CONSTRAINT fk_shareholder_customer FOREIGN KEY (shareholder_customer_id) REFERENCES public.customer(id);


--
-- Name: legal_entity_shareholder fk_shareholder_legal_entity; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.legal_entity_shareholder
    ADD CONSTRAINT fk_shareholder_legal_entity FOREIGN KEY (legal_entity_customer_id) REFERENCES public.customer(id);


--
-- Name: transaction fk_transaction_currency; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.transaction
    ADD CONSTRAINT fk_transaction_currency FOREIGN KEY (currency_id) REFERENCES public.currency(id);


--
-- Name: transaction_entry fk_transaction_entry_account; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.transaction_entry
    ADD CONSTRAINT fk_transaction_entry_account FOREIGN KEY (account_id) REFERENCES public.account(id);


--
-- Name: transaction_entry fk_transaction_entry_account_currency; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.transaction_entry
    ADD CONSTRAINT fk_transaction_entry_account_currency FOREIGN KEY (account_id, currency_id) REFERENCES public.account(id, currency_id);


--
-- Name: transaction_entry fk_transaction_entry_currency; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.transaction_entry
    ADD CONSTRAINT fk_transaction_entry_currency FOREIGN KEY (currency_id) REFERENCES public.currency(id);


--
-- Name: transaction_entry fk_transaction_entry_transaction; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.transaction_entry
    ADD CONSTRAINT fk_transaction_entry_transaction FOREIGN KEY (transaction_id) REFERENCES public.transaction(id) ON DELETE CASCADE;


--
-- Name: transaction_entry fk_transaction_entry_transaction_currency; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.transaction_entry
    ADD CONSTRAINT fk_transaction_entry_transaction_currency FOREIGN KEY (transaction_id, currency_id) REFERENCES public.transaction(id, currency_id);


--
-- Name: transaction_fee fk_transaction_fee_currency; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.transaction_fee
    ADD CONSTRAINT fk_transaction_fee_currency FOREIGN KEY (currency_id) REFERENCES public.currency(id);


--
-- Name: transaction_fee fk_transaction_fee_ledger_account; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.transaction_fee
    ADD CONSTRAINT fk_transaction_fee_ledger_account FOREIGN KEY (ledger_account_id) REFERENCES public.ledger_account(id);


--
-- Name: transaction_fee fk_transaction_fee_ledger_currency; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.transaction_fee
    ADD CONSTRAINT fk_transaction_fee_ledger_currency FOREIGN KEY (ledger_account_id, currency_id) REFERENCES public.ledger_account(id, currency_id);


--
-- Name: transaction_fee fk_transaction_fee_transaction; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.transaction_fee
    ADD CONSTRAINT fk_transaction_fee_transaction FOREIGN KEY (transaction_id) REFERENCES public.transaction(id) ON DELETE CASCADE;


--
-- Name: transaction_fee fk_transaction_fee_transaction_currency; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.transaction_fee
    ADD CONSTRAINT fk_transaction_fee_transaction_currency FOREIGN KEY (transaction_id, currency_id) REFERENCES public.transaction(id, currency_id);


--
-- Name: transaction fk_transaction_reverses; Type: FK CONSTRAINT; Schema: public; Owner: -
--

ALTER TABLE ONLY public.transaction
    ADD CONSTRAINT fk_transaction_reverses FOREIGN KEY (reverses_transaction_id) REFERENCES public.transaction(id);


--
-- PostgreSQL database dump complete
--

\unrestrict x5YsEwZWnj5XJNLeMd6dwUcdyKN5uPe8fHXcNub1HNKET9TFSvCzbkVQvs9uVhj

