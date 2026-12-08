#include "modbus_rtu.h"
#include "modbus_crc.h"
#include "app_config.h"

extern UART_HandleTypeDef MB_UART;

#define MB_MAX_REGS     16U
#define MB_FUNC_READ_HR 0x03U

/* Throw away anything left in the receiver (portable across STM32 families). */
static void mb_flush_rx(void)
{
    uint8_t dummy;
    for (int i = 0; i < 32; i++) {
        if (HAL_UART_Receive(&MB_UART, &dummy, 1, 0) != HAL_OK) {
            break;
        }
    }
}

static void mb_set_tx(int enable)
{
    HAL_GPIO_WritePin(MB_DE_RE_PORT, MB_DE_RE_PIN,
                      enable ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

MB_Status_t Modbus_ReadHoldingRegisters(uint8_t slave, uint16_t start,
                                        uint16_t count, uint16_t *out,
                                        uint8_t *exception_code)
{
    uint8_t req[8];
    uint8_t rsp[5 + 2 * MB_MAX_REGS];

    if (out == NULL || count == 0U || count > MB_MAX_REGS) {
        return MB_ERR_PARAM;
    }

    /* ---- build request: addr, func, start(hi,lo), count(hi,lo), crc(lo,hi) ---- */
    req[0] = slave;
    req[1] = MB_FUNC_READ_HR;
    req[2] = (uint8_t)(start >> 8);
    req[3] = (uint8_t)(start & 0xFF);
    req[4] = (uint8_t)(count >> 8);
    req[5] = (uint8_t)(count & 0xFF);
    uint16_t crc = Modbus_CRC16(req, 6);
    req[6] = (uint8_t)(crc & 0xFF);          /* CRC low byte first */
    req[7] = (uint8_t)(crc >> 8);

    HAL_Delay(MB_INTERFRAME_MS);             /* silent interval between frames */
    mb_flush_rx();

    /* ---- transmit (DE/RE high while sending) ---- */
    mb_set_tx(1);
    HAL_StatusTypeDef tx = HAL_UART_Transmit(&MB_UART, req, sizeof req, 100);
    mb_set_tx(0);                            /* back to receive immediately */
    if (tx != HAL_OK) {
        return MB_ERR_TIMEOUT;
    }

    /* ---- receive: first 3 bytes = addr, func, bytecount (or exception code) ---- */
    if (HAL_UART_Receive(&MB_UART, rsp, 3, MB_TIMEOUT_MS) != HAL_OK) {
        return MB_ERR_TIMEOUT;
    }
    if (rsp[0] != slave) {
        return MB_ERR_FRAME;
    }

    if (rsp[1] == (MB_FUNC_READ_HR | 0x80U)) {           /* exception response */
        if (HAL_UART_Receive(&MB_UART, &rsp[3], 2, MB_TIMEOUT_MS) != HAL_OK) {
            return MB_ERR_TIMEOUT;
        }
        if (Modbus_CRC16(rsp, 5) != 0) {
            return MB_ERR_CRC;
        }
        if (exception_code != NULL) {
            *exception_code = rsp[2];
        }
        return MB_ERR_EXCEPTION;
    }

    if (rsp[1] != MB_FUNC_READ_HR || rsp[2] != (uint8_t)(2U * count)) {
        return MB_ERR_FRAME;
    }

    uint16_t remaining = (uint16_t)(rsp[2] + 2U);        /* data bytes + CRC */
    if (HAL_UART_Receive(&MB_UART, &rsp[3], remaining, MB_TIMEOUT_MS) != HAL_OK) {
        return MB_ERR_TIMEOUT;
    }
    if (Modbus_CRC16(rsp, (size_t)(3U + remaining)) != 0) {
        return MB_ERR_CRC;
    }

    for (uint16_t i = 0; i < count; i++) {
        out[i] = (uint16_t)((rsp[3 + 2 * i] << 8) | rsp[4 + 2 * i]);
    }
    return MB_OK;
}
