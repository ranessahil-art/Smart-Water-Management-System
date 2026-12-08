/* Host-side simulation of the STM32 firmware logic (no hardware needed).
 *
 *   gcc -Wall -Wextra -I tests/mock_hal -I Core/Inc tests/test_water_logic.c \
 *       Core/Src/modbus_crc.c Core/Src/modbus_rtu.c Core/Src/water_ctrl.c \
 *       Core/Src/gateway_link.c -o test_logic && ./test_logic
 *
 * A fake Modbus slave answers on the "RS-485 bus", the HAL is mocked, and
 * the real control / fault / gateway code runs unchanged.
 */
#include <stdio.h>
#include <string.h>
#include "main.h"
#include "modbus_crc.h"
#include "water_ctrl.h"
#include "gateway_link.h"

/* ---------------- mock HAL ---------------- */
GPIO_TypeDef mockA = {1}, mockB = {2};
UART_HandleTypeDef huart1 = {1}, huart2 = {2};
static uint32_t tick;
static int      pump_pin;
static uint8_t  fifo[64]; static int fifo_len, fifo_pos;
static char     gw_tx[65536];
static uint8_t *it_buf;

void HAL_GPIO_WritePin(GPIO_TypeDef *p, uint16_t pin, GPIO_PinState s)
{ if (p == GPIOB && pin == GPIO_PIN_0) pump_pin = (s == GPIO_PIN_SET); }
uint32_t HAL_GetTick(void) { return tick; }
void HAL_Delay(uint32_t ms) { tick += ms; }
HAL_StatusTypeDef HAL_UART_Receive_IT(UART_HandleTypeDef *h, uint8_t *d, uint16_t n)
{ (void)h; (void)n; it_buf = d; return HAL_OK; }

/* simulated field devices */
static int level_mm = 500, flow_deci = 0; static uint32_t total_l = 0;
static int level_alive = 1, flow_alive = 1, corrupt_crc = 0;

HAL_StatusTypeDef HAL_UART_Transmit(UART_HandleTypeDef *h, uint8_t *d, uint16_t n, uint32_t t)
{
    (void)t;
    if (h->Instance == 1) {                       /* gateway UART */
        if (strlen(gw_tx) + n + 1 < sizeof gw_tx) strncat(gw_tx, (char *)d, n);
        return HAL_OK;
    }
    /* RS-485: act as the slave */
    fifo_len = fifo_pos = 0;
    uint8_t id = d[0], cnt = d[5];
    uint16_t regs[3]; int nregs = 0, alive = 0;
    if (id == 1) { alive = level_alive; regs[0] = (uint16_t)level_mm; nregs = 1; }
    if (id == 2) { alive = flow_alive;  regs[0] = (uint16_t)flow_deci;
                   regs[1] = (uint16_t)(total_l >> 16); regs[2] = (uint16_t)total_l; nregs = 3; }
    if (!alive || nregs != cnt) return HAL_OK;    /* silence -> master times out */
    uint8_t *r = fifo;
    *r++ = id; *r++ = 0x03; *r++ = (uint8_t)(2 * cnt);
    for (int i = 0; i < cnt; i++) { *r++ = (uint8_t)(regs[i] >> 8); *r++ = (uint8_t)regs[i]; }
    uint16_t crc = Modbus_CRC16(fifo, (size_t)(r - fifo));
    *r++ = (uint8_t)crc; *r++ = (uint8_t)(crc >> 8);
    if (corrupt_crc) r[-1] ^= 0xFF;
    fifo_len = (int)(r - fifo);
    return HAL_OK;
}
HAL_StatusTypeDef HAL_UART_Receive(UART_HandleTypeDef *h, uint8_t *d, uint16_t n, uint32_t t)
{
    (void)h; (void)t;
    if (fifo_len - fifo_pos < n) { fifo_pos = fifo_len; return HAL_TIMEOUT; }
    memcpy(d, fifo + fifo_pos, n); fifo_pos += n; return HAL_OK;
}

/* ---------------- test helpers ---------------- */
static int failures;
#define CHECK(cond, msg) do { int ok_ = (cond); printf("  [%s] %s\n", ok_ ? "PASS" : "FAIL", msg); if (!ok_) failures++; } while (0)

static void run_seconds(int s)
{
    for (int i = 0; i < s; i++) { tick += 1000; Water_Task(); Gateway_Task(); }
}
static void send_cmd(const char *c)
{
    for (const char *p = c; *p; p++) { *it_buf = (uint8_t)*p; HAL_UART_RxCpltCallback(&huart1); }
    *it_buf = '\n'; HAL_UART_RxCpltCallback(&huart1);
    Gateway_Task();
}
static void reset_world(void)
{
    level_mm = 500; flow_deci = 0; total_l = 0; level_alive = flow_alive = 1; corrupt_crc = 0;
    gw_tx[0] = 0; Water_ResetFault(); Water_SetMode(PUMP_MODE_AUTO);
}

int main(void)
{
    Water_Init(); Gateway_Init();
    const WaterStatus_t *s = Water_GetStatus();

    printf("1. Modbus read + level percentage\n");
    level_mm = 500; run_seconds(2);
    CHECK(s->sensors_ok && s->level_mm == 500 && s->level_pct == 50, "level 500 mm -> 50 %");

    printf("2. AUTO: low level starts pump, high level stops it (hysteresis)\n");
    flow_deci = 80; level_mm = 150; run_seconds(2);
    CHECK(s->pump_on && pump_pin, "level 15 % -> pump ON (GPIO set)");
    level_mm = 500; run_seconds(2);
    CHECK(s->pump_on, "level 50 % -> pump stays ON (inside hysteresis band)");
    level_mm = 920; run_seconds(2);
    CHECK(!s->pump_on && !pump_pin, "level 92 % -> pump OFF");

    printf("3. Dry-run: pump ON but no flow\n");
    reset_world(); level_mm = 100; flow_deci = 0; run_seconds(8);
    CHECK(s->pump_on && s->fault == FAULT_NONE, "pump ON, fault not yet raised (<10 s)");
    run_seconds(6);
    CHECK(s->fault == FAULT_DRY_RUN && !s->pump_on && !pump_pin, "no flow >10 s -> DRY_RUN fault, pump OFF");
    run_seconds(3);
    CHECK(!s->pump_on, "fault is latched: pump stays OFF");
    send_cmd("CMD:RESET"); flow_deci = 80; run_seconds(2);
    CHECK(s->fault == FAULT_NONE && s->pump_on, "RESET command clears fault, pump restarts");

    printf("4. Communication failure\n");
    reset_world(); level_mm = 500; run_seconds(2); level_alive = 0;
    run_seconds(2);
    CHECK(s->fault == FAULT_NONE && !s->sensors_ok, "2 failed polls: sensors_ok=0, no fault yet");
    run_seconds(1);
    CHECK(s->fault == FAULT_COMM, "3rd failed poll -> COMM fault");

    printf("5. Corrupted CRC is rejected\n");
    reset_world(); level_mm = 500; corrupt_crc = 1; run_seconds(3);
    CHECK(s->fault == FAULT_COMM, "bad CRC treated as failed poll -> COMM fault");

    printf("6. Overflow interlock\n");
    reset_world(); flow_deci = 80; level_mm = 995; run_seconds(2);
    CHECK(s->fault == FAULT_OVERFLOW && !s->pump_on, "level 99 % -> OVERFLOW fault, pump OFF");

    printf("7. Manual modes via commands\n");
    reset_world(); level_mm = 500; flow_deci = 80; send_cmd("CMD:PUMP:ON"); run_seconds(2);
    CHECK(s->mode == PUMP_MODE_ON && s->pump_on, "CMD:PUMP:ON forces pump ON");
    send_cmd("CMD:PUMP:OFF"); run_seconds(2);
    CHECK(s->mode == PUMP_MODE_OFF && !s->pump_on, "CMD:PUMP:OFF forces pump OFF");
    send_cmd("CMD:PUMP:AUTO");
    CHECK(s->mode == PUMP_MODE_AUTO && strstr(gw_tx, "\"cmd\":\"PUMP:AUTO\",\"ok\":1"), "CMD:PUMP:AUTO accepted and acknowledged");
    gw_tx[0] = 0; send_cmd("CMD:HACK");
    CHECK(strstr(gw_tx, "\"ok\":0") != NULL, "unknown command rejected");

    printf("8. Leak warning (flow while pump OFF)\n");
    reset_world(); level_mm = 600; flow_deci = 20; send_cmd("CMD:PUMP:OFF"); run_seconds(10);
    CHECK(!s->leak_warning, "no warning before 30 s");
    run_seconds(30);
    CHECK(s->leak_warning && !s->pump_on, "flow with pump OFF for >30 s -> leak warning");

    printf("9. Telemetry line\n");
    reset_world(); level_mm = 500; flow_deci = 123; total_l = 70000; gw_tx[0] = 0; run_seconds(2);
    printf("     %s", strrchr(gw_tx, '{') ? strrchr(gw_tx, '{') : "(none)\n");
    CHECK(strstr(gw_tx, "\"flow_lpm\":12.3") && strstr(gw_tx, "\"total_l\":70000")
          && strstr(gw_tx, "\"type\":\"telemetry\""), "JSON contains flow 12.3 L/min and total 70000 L");

    printf(failures ? "\n%d check(s) FAILED\n" : "\nAll checks passed\n", failures);
    return failures ? 1 : 0;
}
