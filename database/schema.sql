-- Smart Water Management & Control : PostgreSQL schema
-- Run once:  psql -U <user> -d iot -f database/schema.sql

CREATE TABLE IF NOT EXISTS water_readings (
    id          BIGSERIAL PRIMARY KEY,
    device_id   TEXT        NOT NULL,
    ts          TIMESTAMPTZ NOT NULL DEFAULT now(),
    level_mm    INTEGER     NOT NULL,
    level_pct   SMALLINT    NOT NULL,
    flow_lpm    NUMERIC(6,1) NOT NULL,   -- litres per minute
    total_l     BIGINT      NOT NULL,    -- cumulative litres from the flow sensor
    pump        BOOLEAN     NOT NULL,
    mode        TEXT        NOT NULL,    -- AUTO / ON / OFF
    fault       TEXT        NOT NULL,    -- NONE / COMM / DRY_RUN / OVERFLOW
    leak        BOOLEAN     NOT NULL DEFAULT FALSE,
    sensors_ok  BOOLEAN     NOT NULL DEFAULT TRUE
);
CREATE INDEX IF NOT EXISTS idx_water_readings_dev_ts ON water_readings (device_id, ts DESC);

CREATE TABLE IF NOT EXISTS water_alerts (
    id          BIGSERIAL PRIMARY KEY,
    device_id   TEXT        NOT NULL,
    ts          TIMESTAMPTZ NOT NULL DEFAULT now(),
    alert_type  TEXT        NOT NULL,    -- LOW_LEVEL / FAULT_* / LEAK
    message     TEXT        NOT NULL
);
CREATE INDEX IF NOT EXISTS idx_water_alerts_dev_ts ON water_alerts (device_id, ts DESC);

-- Useful queries ------------------------------------------------------------
-- Water used today:
--   SELECT COALESCE(MAX(total_l) - MIN(total_l), 0) AS used_l
--   FROM water_readings WHERE device_id = 'ws01' AND ts >= date_trunc('day', now());
-- Last 20 alerts:
--   SELECT * FROM water_alerts ORDER BY ts DESC LIMIT 20;
