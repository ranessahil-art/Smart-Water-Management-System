#ifndef MODBUS_RTU_H
#define MODBUS_RTU_H

#include <stdint.h>

typedef enum {
    MB_OK = 0,
    MB_ERR_PARAM,      /* bad arguments                                  */
    MB_ERR_TIMEOUT,    /* no / incomplete response                       */
    MB_ERR_FRAME,      /* wrong slave address, function or length        */
    MB_ERR_CRC,        /* CRC mismatch                                   */
    MB_ERR_EXCEPTION   /* slave answered with a Modbus exception         */
} MB_Status_t;

/* Function 0x03 - Read Holding Registers (STM32 is the MASTER).
 * out[] receives `count` registers (host byte order). On MB_ERR_EXCEPTION,
 * *exception_code (if not NULL) holds the Modbus exception code. */
MB_Status_t Modbus_ReadHoldingRegisters(uint8_t slave, uint16_t start,
                                        uint16_t count, uint16_t *out,
                                        uint8_t *exception_code);

#endif /* MODBUS_RTU_H */
