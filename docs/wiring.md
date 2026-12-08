# Wiring

> Example wiring. Match it to your own board and the pin names in `stm32-firmware/Core/Inc/app_config.h`.
> Low-voltage DC only. Do **not** connect mains voltage for the demo.

## 1. STM32 <-> RS-485 bus (Modbus RTU)

| STM32 | MAX485 module | Note |
|---|---|---|
| USART2 TX | DI | data to bus |
| USART2 RX | RO | data from bus |
| GPIO `PA1` | DE **and** RE (tied together) | HIGH = transmit, LOW = receive |
| 3.3 V / 5 V | VCC | check your module's voltage |
| GND | GND | common ground with sensors |

MAX485 **A** and **B** go to the A/B terminals of every Modbus slave (level sensor, flow sensor).
Use twisted pair. Put a 120 ohm termination resistor across A-B at the two physical ends of the bus.

## 2. STM32 <-> ESP32 gateway (UART)

| STM32 | ESP32 |
|---|---|
| USART1 TX | GPIO16 (RX2) |
| USART1 RX | GPIO17 (TX2) |
| GND | GND |

Both are 3.3 V logic. 115200 baud, 8N1.

## 3. Pump relay

| STM32 | Relay module |
|---|---|
| GPIO `PB0` | IN |
| 5 V | VCC |
| GND | GND |

The relay contact switches the pump supply (use a small DC pump for the demo). Add a flyback
diode across a DC pump/motor.

## 4. Modbus slave register map used by the firmware (example)

| Slave | Address | Register(s) | Meaning |
|---|---|---|---|
| 1 (level sensor) | 0x0000 | 1 | water height in mm |
| 2 (flow sensor)  | 0x0000 | 3 | flow in 0.1 L/min, then total litres (high word, low word) |

Function used: `0x03` Read Holding Registers. Change `app_config.h` if your sensors differ.
