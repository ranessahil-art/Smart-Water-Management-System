#ifndef GATEWAY_LINK_H
#define GATEWAY_LINK_H

/* Line-based UART link to the ESP32 gateway (115200 8N1).
 *   STM32 -> ESP32 : one JSON object per line (telemetry / ack)
 *   ESP32 -> STM32 : "CMD:PUMP:AUTO|ON|OFF" or "CMD:RESET"          */

void Gateway_Init(void);   /* start UART RX interrupt          */
void Gateway_Task(void);   /* call from main loop              */

#endif /* GATEWAY_LINK_H */
