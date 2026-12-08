#ifndef MODBUS_CRC_H
#define MODBUS_CRC_H

#include <stdint.h>
#include <stddef.h>

/* CRC-16/MODBUS (reflected poly 0xA001, init 0xFFFF).
 * On the wire the LOW byte is sent first, then the HIGH byte. */
uint16_t Modbus_CRC16(const uint8_t *data, size_t len);

#endif /* MODBUS_CRC_H */
