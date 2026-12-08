#ifndef APP_CONFIG_H
#define APP_CONFIG_H

/* ------------------------------------------------------------------
 * Edit this file to match YOUR CubeMX pin labels and sensor datasheets.
 * ------------------------------------------------------------------ */
#include "main.h"

/* ---- RS-485 (Modbus RTU master) ---- */
#define MB_UART                 huart2          /* USART used with the MAX485 module   */
#define MB_DE_RE_PORT           GPIOA           /* DE and RE pins of MAX485 tied together */
#define MB_DE_RE_PIN            GPIO_PIN_1
#define MB_TIMEOUT_MS           200U            /* max wait for a slave response       */
#define MB_INTERFRAME_MS        5U              /* >= 3.5 char times at 9600 baud      */

/* ---- Link to ESP32 gateway ---- */
#define GW_UART                 huart1          /* USART connected to ESP32 Serial2    */

/* ---- Pump relay ---- */
#define PUMP_PORT               GPIOB
#define PUMP_PIN                GPIO_PIN_0
#define PUMP_ACTIVE_HIGH        1               /* set 0 for active-low relay modules  */

/* ---- Modbus slave map (EXAMPLE: change to your sensors' registers) ---- */
#define LEVEL_SLAVE_ID          1U              /* water-level sensor                  */
#define LEVEL_REG_ADDR          0x0000U         /* 1 reg  : water height in mm         */
#define FLOW_SLAVE_ID           2U              /* flow sensor                         */
#define FLOW_REG_ADDR           0x0000U         /* 3 regs : [0] flow in 0.1 L/min,
                                                           [1..2] total litres (hi,lo) */

/* ---- Tank and control thresholds ---- */
#define TANK_HEIGHT_MM          1000U
#define LEVEL_LOW_PCT           20U             /* AUTO: pump ON  at or below this     */
#define LEVEL_HIGH_PCT          90U             /* AUTO: pump OFF at or above this     */
#define LEVEL_OVERFLOW_PCT      98U             /* latched fault, pump forced OFF      */

/* ---- Fault detection ---- */
#define POLL_PERIOD_MS          1000U           /* sensor polling period               */
#define REPORT_PERIOD_MS        2000U           /* telemetry period to the gateway     */
#define COMM_FAIL_LIMIT         3U              /* consecutive failed polls -> fault   */
#define FLOW_MIN_DECI_LPM       10U             /* 1.0 L/min: below this = no flow     */
#define NOFLOW_TIMEOUT_MS       10000U          /* pump ON this long with no flow -> dry-run fault */
#define LEAK_FLOW_DECI_LPM      5U              /* 0.5 L/min while pump is OFF         */
#define LEAK_TIMEOUT_MS         30000U          /* ... for this long -> leak warning   */

#endif /* APP_CONFIG_H */
