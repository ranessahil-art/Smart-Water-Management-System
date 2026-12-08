#include "gateway_link.h"
#include "water_ctrl.h"
#include "app_config.h"
#include <stdio.h>
#include <string.h>

extern UART_HandleTypeDef GW_UART;

#define RX_LINE_MAX 48U

static uint8_t           rx_byte;
static char              rx_line[RX_LINE_MAX];
static volatile uint8_t  rx_len;
static char              cmd_line[RX_LINE_MAX];
static volatile uint8_t  cmd_ready;
static uint32_t          last_report_ms;

/* ---------- UART RX interrupt: collect characters until '\n' ---------- */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == GW_UART.Instance) {
        if (rx_byte == '\n' || rx_byte == '\r') {
            if (rx_len > 0 && !cmd_ready) {
                rx_line[rx_len] = '\0';
                memcpy(cmd_line, rx_line, rx_len + 1U);
                cmd_ready = 1;
            }
            rx_len = 0;
        } else if (rx_len < (RX_LINE_MAX - 1U)) {
            rx_line[rx_len++] = (char)rx_byte;
        } else {
            rx_len = 0;                       /* line too long: drop it */
        }
        HAL_UART_Receive_IT(&GW_UART, &rx_byte, 1);
    }
}

void Gateway_Init(void)
{
    last_report_ms = HAL_GetTick();
    HAL_UART_Receive_IT(&GW_UART, &rx_byte, 1);
}

static void send_line(const char *s)
{
    HAL_UART_Transmit(&GW_UART, (uint8_t *)s, (uint16_t)strlen(s), 100);
}

static void send_ack(const char *cmd, int accepted)
{
    char buf[80];
    snprintf(buf, sizeof buf, "{\"type\":\"ack\",\"cmd\":\"%s\",\"ok\":%d}\n", cmd, accepted);
    send_line(buf);
}

static void send_telemetry(void)
{
    const WaterStatus_t *s = Water_GetStatus();
    char buf[240];
    /* integers only: avoids needing float printf support in newlib-nano */
    snprintf(buf, sizeof buf,
        "{\"type\":\"telemetry\",\"level_mm\":%u,\"level_pct\":%u,"
        "\"flow_lpm\":%u.%u,\"total_l\":%lu,\"pump\":%u,\"mode\":\"%s\","
        "\"fault\":\"%s\",\"leak\":%u,\"sensors_ok\":%u}\n",
        (unsigned)s->level_mm, (unsigned)s->level_pct,
        (unsigned)(s->flow_deci_lpm / 10U), (unsigned)(s->flow_deci_lpm % 10U),
        (unsigned long)s->total_l, (unsigned)s->pump_on,
        Water_ModeName(s->mode), Water_FaultName(s->fault),
        (unsigned)s->leak_warning, (unsigned)s->sensors_ok);
    send_line(buf);
}

static void handle_command(const char *line)
{
    if      (strcmp(line, "CMD:PUMP:AUTO") == 0) { Water_SetMode(PUMP_MODE_AUTO); send_ack("PUMP:AUTO", 1); }
    else if (strcmp(line, "CMD:PUMP:ON")   == 0) { Water_SetMode(PUMP_MODE_ON);   send_ack("PUMP:ON", 1); }
    else if (strcmp(line, "CMD:PUMP:OFF")  == 0) { Water_SetMode(PUMP_MODE_OFF);  send_ack("PUMP:OFF", 1); }
    else if (strcmp(line, "CMD:RESET")     == 0) { Water_ResetFault();            send_ack("RESET", 1); }
    else                                         { send_ack("UNKNOWN", 0); }
}

void Gateway_Task(void)
{
    if (cmd_ready) {
        handle_command(cmd_line);
        cmd_ready = 0;
    }

    uint32_t now = HAL_GetTick();
    if ((now - last_report_ms) >= REPORT_PERIOD_MS) {
        last_report_ms = now;
        send_telemetry();
    }
}
