# Smart Water Management & Control

Water-level and flow monitoring with automatic pump control, built around an **STM32** controller,
**Modbus RTU over RS-485** field sensors, an **ESP32 MQTT gateway**, and a low-code **Node-RED** dashboard
with email alerts and PostgreSQL storage.

> Lab prototype. It demonstrates the full path from field sensor to dashboard. It is not a certified
> industrial controller.

## Architecture

```
 Level sensor (slave 1) ┐
                        ├─ RS-485 / Modbus RTU ─┐
 Flow sensor  (slave 2) ┘                       │
                                         ┌──────▼───────┐   UART (JSON lines)   ┌────────────┐
 Pump relay  <──────────────────────────  │    STM32     │ ───────────────────▶ │   ESP32    │
                                         │ (HAL, master)│ ◀─────────────────── │  gateway   │
                                         └──────────────┘   "CMD:PUMP:ON" ...  └─────┬──────┘
                                                                                     │ Wi-Fi / MQTT
                                                                              ┌──────▼──────┐
                                                                              │  Mosquitto  │
                                                                              └──────┬──────┘
                                                                              ┌──────▼──────┐     ┌────────────┐
                                                                              │  Node-RED   │────▶│ PostgreSQL │
                                                                              │ dashboard + │     └────────────┘
                                                                              │ email alerts│
                                                                              └─────────────┘
```

| Layer | Written in | Role |
|---|---|---|
| STM32 firmware | C (HAL) | Modbus master, pump control, fault detection, UART link |
| ESP32 gateway | Arduino C++ | forwards telemetry to MQTT, forwards commands to STM32 |
| Backend + dashboard | **Node-RED (low-code)** | MQTT in, PostgreSQL storage, gauges, charts, controls, alert rules, email |

## What it does

- **Modbus RTU master (STM32):** reads water level and flow/total litres from RS-485 slaves, with CRC-16 check,
  timeout handling and Modbus exception handling.
- **Automatic pump control:** pump ON at or below 20 % level, OFF at or above 90 % (hysteresis). Manual
  `ON` / `OFF` / `AUTO` modes from the dashboard.
- **Fault detection (latched, pump stops until reset):**
  - `COMM` - sensors not answering for 3 polls in a row (or bad CRC)
  - `DRY_RUN` - pump ON for 10 s with no flow
  - `OVERFLOW` - level at or above 98 %
  - Leak **warning** - flow detected for 30 s while the pump is OFF
- **Works without the network:** control and fault logic run on the STM32 only; Wi-Fi/MQTT is just reporting.
- **Dashboard (Node-RED):** tank level, flow, total litres, water used today, pump state, fault, trend charts,
  pump control buttons, command feedback.
- **Alerts:** email for low level, faults and leaks (10-minute cooldown per alert type) and a log in PostgreSQL.

## Repository layout

```
stm32-firmware/            C source for STM32 (HAL) + host-side tests
  Core/Inc, Core/Src       modbus_crc, modbus_rtu, water_ctrl, gateway_link, app_config
  tests/                   CRC test and full logic simulation (run on a PC)
  main_integration.md      how to add the files to a CubeIDE project
esp32-gateway/             Arduino sketch (MQTT gateway)
node-red/flows.json        importable dashboard, storage and alert flow
database/schema.sql        PostgreSQL tables
mosquitto/mosquitto.conf   development broker config
tools/simulate_water.py    hardware-free simulator (publishes fake telemetry)
docs/wiring.md             wiring and Modbus register map
```

## Quick start without hardware (about 10 minutes)

Prerequisites: Mosquitto, PostgreSQL, Node.js, Python 3.

```bash
# 1. Database
createdb iot            # or: psql -c "CREATE DATABASE iot;"
psql -d iot -f database/schema.sql

# 2. Broker
mosquitto -c mosquitto/mosquitto.conf

# 3. Node-RED + the nodes this flow uses
npm install -g node-red
cd ~/.node-red
npm install @flowfuse/node-red-dashboard node-red-contrib-postgresql node-red-node-email
export PG_USER=your_db_user PG_PASSWORD=your_db_password      # read by the PostgreSQL node
export ALERT_EMAIL_TO=you@example.com
node-red
```

4. Open `http://localhost:1880`, menu -> **Import** -> select `node-red/flows.json` -> **Deploy**.
5. Double-click the **e-mail** node and enter your SMTP login (for Gmail use an **app password**, never your real
   password). Credentials stay in Node-RED's own encrypted store and are not part of `flows.json`.
6. Start the simulator and open the dashboard at `http://localhost:1880/dashboard/water`:

```bash
pip install paho-mqtt
python tools/simulate_water.py --host localhost                 # normal operation
python tools/simulate_water.py --host localhost --dry-run       # triggers the DRY_RUN fault + alert
```

## Running on real hardware

1. **STM32:** create a CubeIDE project and follow `stm32-firmware/main_integration.md`. Edit
   `Core/Inc/app_config.h` (pins, slave IDs, register addresses, tank height, thresholds) to match your build.
2. **ESP32:** copy `config.example.h` to `config.h`, fill in Wi-Fi and broker details, install the
   *PubSubClient* library, and upload `esp32_water_gateway.ino`.
3. Wire everything as in `docs/wiring.md`, then use the dashboard buttons (`AUTO`, `Pump ON`, `Pump OFF`, `Reset fault`).

## MQTT topics (`DEVICE_ID = ws01`)

| Topic | Direction | Payload |
|---|---|---|
| `water/ws01/telemetry` | device -> broker | JSON: level, flow, total litres, pump, mode, fault, leak |
| `water/ws01/ack` | device -> broker | `{"type":"ack","cmd":"PUMP:ON","ok":1}` |
| `water/ws01/status` | device -> broker (retained, Last Will) | `online` / `offline` |
| `water/ws01/cmd` | broker -> device | `PUMP:AUTO`, `PUMP:ON`, `PUMP:OFF`, `RESET` |

## Tests

These run on a normal PC (no STM32 needed):

```bash
cd stm32-firmware
gcc tests/test_modbus_crc.c Core/Src/modbus_crc.c -I Core/Inc -o test_crc && ./test_crc

gcc -I tests/mock_hal -I Core/Inc tests/test_water_logic.c Core/Src/modbus_crc.c \
    Core/Src/modbus_rtu.c Core/Src/water_ctrl.c Core/Src/gateway_link.c -o test_logic && ./test_logic
```

The second test runs the real firmware code against a mocked HAL and a simulated Modbus slave and checks
control, hysteresis, all fault conditions, CRC rejection and command handling.

## Honest limitations

- The register map in `app_config.h` is an **example**. Real sensors have their own maps, so adjust it from the datasheet.
- The firmware was checked with the host simulation above; pins, baud rates and timing must be verified on your hardware.
- Development broker settings allow anonymous access. For anything beyond a lab, use authentication and TLS.
- Flow metering accuracy, leak detection and dry-run limits depend on the sensors used and need calibration.

## License

MIT - see `LICENSE`.
