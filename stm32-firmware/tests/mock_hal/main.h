/* Minimal fake of the STM32 HAL so the firmware logic can be tested on a PC. */
#ifndef MOCK_MAIN_H
#define MOCK_MAIN_H
#include <stdint.h>
#include <stddef.h>

typedef enum { HAL_OK = 0, HAL_ERROR, HAL_BUSY, HAL_TIMEOUT } HAL_StatusTypeDef;
typedef enum { GPIO_PIN_RESET = 0, GPIO_PIN_SET } GPIO_PinState;
typedef struct { int id; } GPIO_TypeDef;
typedef struct { int Instance; } UART_HandleTypeDef;

#define GPIO_PIN_0 0x0001U
#define GPIO_PIN_1 0x0002U
extern GPIO_TypeDef mockA, mockB;
#define GPIOA (&mockA)
#define GPIOB (&mockB)

void     HAL_GPIO_WritePin(GPIO_TypeDef *port, uint16_t pin, GPIO_PinState s);
uint32_t HAL_GetTick(void);
void     HAL_Delay(uint32_t ms);
HAL_StatusTypeDef HAL_UART_Transmit(UART_HandleTypeDef *h, uint8_t *d, uint16_t n, uint32_t t);
HAL_StatusTypeDef HAL_UART_Receive(UART_HandleTypeDef *h, uint8_t *d, uint16_t n, uint32_t t);
HAL_StatusTypeDef HAL_UART_Receive_IT(UART_HandleTypeDef *h, uint8_t *d, uint16_t n);
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart);
extern UART_HandleTypeDef huart1, huart2;
#endif
