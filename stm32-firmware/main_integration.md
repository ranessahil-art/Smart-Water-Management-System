# Integrating the files into a CubeIDE project

1. Create a project for your STM32 in STM32CubeIDE (HAL). Configure in CubeMX:

   | Peripheral | Setting |
   |---|---|
   | `USART2` | Asynchronous, 9600 8N1 (match your Modbus sensors) -> MAX485 RO/DI |
   | `GPIOA PA1` | Output, label `RS485_DE_RE` (DE and RE of MAX485 tied together) |
   | `USART1` | Asynchronous, 115200 8N1, **enable global interrupt** -> ESP32 |
   | `GPIOB PB0` | Output, label `PUMP_RELAY` |

   Pin names above are examples; edit `Core/Inc/app_config.h` to match yours.

2. Copy `Core/Inc/*.h` and `Core/Src/*.c` from this repo into your project's `Core/Inc` and `Core/Src`.
   (Do not copy over CubeMX's own `main.c`.)

3. Add these lines inside the `USER CODE` sections of `Core/Src/main.c`:

```c
/* USER CODE BEGIN Includes */
#include "water_ctrl.h"
#include "gateway_link.h"
/* USER CODE END Includes */

/* USER CODE BEGIN 2 */
Water_Init();
Gateway_Init();
/* USER CODE END 2 */

while (1)
{
    /* USER CODE BEGIN 3 */
    Water_Task();     /* poll Modbus sensors, run pump control and fault detection */
    Gateway_Task();   /* send telemetry, handle commands from the ESP32            */
    /* USER CODE END 3 */
}
```

4. If your project already defines `HAL_UART_RxCpltCallback()`, merge the body of the one in
   `gateway_link.c` into it (only one definition is allowed).

5. Build and flash. Wiring is in `docs/wiring.md`.
