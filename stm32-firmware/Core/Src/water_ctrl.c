#include "water_ctrl.h"
#include "modbus_rtu.h"
#include "app_config.h"

static WaterStatus_t st;
static uint32_t last_poll_ms;
static uint32_t pump_on_since_ms;
static uint32_t leak_since_ms;
static uint8_t  comm_fail_count;

static void pump_write(uint8_t on)
{
#if PUMP_ACTIVE_HIGH
    HAL_GPIO_WritePin(PUMP_PORT, PUMP_PIN, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
#else
    HAL_GPIO_WritePin(PUMP_PORT, PUMP_PIN, on ? GPIO_PIN_RESET : GPIO_PIN_SET);
#endif
}

static void pump_set(uint8_t on)
{
    if (on && !st.pump_on) {
        pump_on_since_ms = HAL_GetTick();
    }
    st.pump_on = on;
    pump_write(on);
}

static void raise_fault(Fault_t f)
{
    if (st.fault == FAULT_NONE) {
        st.fault = f;               /* keep the FIRST fault that happened */
    }
    pump_set(0);                    /* every latched fault stops the pump */
}

void Water_Init(void)
{
    st.mode = PUMP_MODE_AUTO;
    st.fault = FAULT_NONE;
    st.pump_on = 0;
    pump_write(0);
    last_poll_ms = HAL_GetTick() - POLL_PERIOD_MS;   /* poll right away */
}

void Water_SetMode(PumpMode_t m) { st.mode = m; }

void Water_ResetFault(void)
{
    st.fault = FAULT_NONE;
    comm_fail_count = 0;
    leak_since_ms = 0;
}

const WaterStatus_t *Water_GetStatus(void) { return &st; }

const char *Water_ModeName(PumpMode_t m)
{
    switch (m) {
    case PUMP_MODE_ON:  return "ON";
    case PUMP_MODE_OFF: return "OFF";
    default:            return "AUTO";
    }
}

const char *Water_FaultName(Fault_t f)
{
    switch (f) {
    case FAULT_COMM:     return "COMM";
    case FAULT_DRY_RUN:  return "DRY_RUN";
    case FAULT_OVERFLOW: return "OVERFLOW";
    default:             return "NONE";
    }
}

static void poll_sensors(void)
{
    uint16_t lvl[1];
    uint16_t flw[3];

    MB_Status_t s1 = Modbus_ReadHoldingRegisters(LEVEL_SLAVE_ID, LEVEL_REG_ADDR, 1, lvl, NULL);
    MB_Status_t s2 = Modbus_ReadHoldingRegisters(FLOW_SLAVE_ID,  FLOW_REG_ADDR,  3, flw, NULL);

    if (s1 == MB_OK && s2 == MB_OK) {
        comm_fail_count = 0;
        st.sensors_ok = 1;

        st.level_mm = lvl[0];
        uint32_t pct = ((uint32_t)st.level_mm * 100U) / TANK_HEIGHT_MM;
        st.level_pct = (uint8_t)(pct > 100U ? 100U : pct);

        st.flow_deci_lpm = flw[0];
        st.total_l = ((uint32_t)flw[1] << 16) | flw[2];
    } else {
        st.sensors_ok = 0;
        if (++comm_fail_count >= COMM_FAIL_LIMIT) {
            raise_fault(FAULT_COMM);
        }
    }
}

static void run_control(void)
{
    uint32_t now = HAL_GetTick();

    if (st.fault != FAULT_NONE) {          /* latched fault: pump stays OFF */
        pump_set(0);
        return;
    }
    if (!st.sensors_ok) {
        return;                            /* hold last state until fault limit */
    }

    /* 1) Overflow interlock (highest priority) */
    if (st.level_pct >= LEVEL_OVERFLOW_PCT) {
        raise_fault(FAULT_OVERFLOW);
        return;
    }

    /* 2) Pump decision with hysteresis */
    switch (st.mode) {
    case PUMP_MODE_ON:
        pump_set(1);
        break;
    case PUMP_MODE_OFF:
        pump_set(0);
        break;
    default: /* AUTO */
        if (!st.pump_on && st.level_pct <= LEVEL_LOW_PCT)  pump_set(1);
        if ( st.pump_on && st.level_pct >= LEVEL_HIGH_PCT) pump_set(0);
        break;
    }

    /* 3) Dry-run detection: pump ON for a while but no flow */
    if (st.pump_on && (now - pump_on_since_ms) > NOFLOW_TIMEOUT_MS &&
        st.flow_deci_lpm < FLOW_MIN_DECI_LPM) {
        raise_fault(FAULT_DRY_RUN);
        return;
    }

    /* 4) Leak warning: flow while pump is OFF */
    if (!st.pump_on && st.flow_deci_lpm >= LEAK_FLOW_DECI_LPM) {
        if (leak_since_ms == 0) leak_since_ms = now;
        st.leak_warning = ((now - leak_since_ms) > LEAK_TIMEOUT_MS) ? 1 : 0;
    } else {
        leak_since_ms = 0;
        st.leak_warning = 0;
    }
}

void Water_Task(void)
{
    uint32_t now = HAL_GetTick();
    if ((now - last_poll_ms) >= POLL_PERIOD_MS) {
        last_poll_ms = now;
        poll_sensors();
        run_control();
    }
}
