/* Host-side test (no STM32 needed).
 * Build & run from the stm32-firmware folder:
 *   gcc tests/test_modbus_crc.c Core/Src/modbus_crc.c -I Core/Inc -o test_crc && ./test_crc
 */
#include <stdio.h>
#include "modbus_crc.h"

static int check(const char *name, const uint8_t *frame, size_t len,
                 uint8_t crc_lo, uint8_t crc_hi)
{
    uint16_t crc = Modbus_CRC16(frame, len);
    uint8_t lo = (uint8_t)(crc & 0xFF);
    uint8_t hi = (uint8_t)(crc >> 8);
    int ok = (lo == crc_lo && hi == crc_hi);
    printf("%-34s CRC=%02X %02X  expected=%02X %02X  %s\n",
           name, lo, hi, crc_lo, crc_hi, ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}

int main(void)
{
    int failures = 0;

    /* Read 1 holding register @0x0000 from slave 1 -> 01 03 00 00 00 01 84 0A */
    const uint8_t req1[] = {0x01, 0x03, 0x00, 0x00, 0x00, 0x01};
    failures += check("Read 1 reg, slave 1", req1, sizeof req1, 0x84, 0x0A);

    /* Read 2 holding registers @0x0000 from slave 1 -> 01 03 00 00 00 02 C4 0B */
    const uint8_t req2[] = {0x01, 0x03, 0x00, 0x00, 0x00, 0x02};
    failures += check("Read 2 regs, slave 1", req2, sizeof req2, 0xC4, 0x0B);

    /* Read 1 holding register @0x0000 from slave 2 -> 02 03 00 00 00 01 84 39 */
    const uint8_t req3[] = {0x02, 0x03, 0x00, 0x00, 0x00, 0x01};
    failures += check("Read 1 reg, slave 2", req3, sizeof req3, 0x84, 0x39);

    /* A frame that already carries its own CRC must give CRC == 0 */
    const uint8_t full[] = {0x01, 0x03, 0x00, 0x00, 0x00, 0x01, 0x84, 0x0A};
    uint16_t zero = Modbus_CRC16(full, sizeof full);
    printf("%-34s CRC=%04X  expected=0000  %s\n", "Frame + CRC gives 0", zero, zero == 0 ? "PASS" : "FAIL");
    failures += (zero == 0) ? 0 : 1;

    printf(failures ? "\n%d test(s) FAILED\n" : "\nAll tests passed\n", failures);
    return failures ? 1 : 0;
}
