#!/usr/bin/env python3
"""
Simulates the ESP32 gateway + STM32 so you can test Node-RED WITHOUT hardware.

It publishes the same JSON as the real gateway to  water/ws01/telemetry, answers
commands on water/ws01/cmd with an ack, and runs a simplified tank model:
  pump ON  -> level rises and flow ~ 12 L/min
  pump OFF -> level slowly falls (consumption)
It also reproduces a dry-run fault (use --dry-run) so you can see alerts.

Usage:
    pip install paho-mqtt
    python tools/simulate_water.py --host localhost
    python tools/simulate_water.py --host localhost --dry-run
"""
import argparse, json, time
import paho.mqtt.client as mqtt

p = argparse.ArgumentParser()
p.add_argument("--host", default="localhost")
p.add_argument("--port", type=int, default=1883)
p.add_argument("--device", default="ws01")
p.add_argument("--interval", type=float, default=2.0)
p.add_argument("--speed", type=float, default=1.0, help="time acceleration of the tank model")
p.add_argument("--dry-run", action="store_true", help="pump runs but flow stays 0 -> DRY_RUN fault")
p.add_argument("--start-level", type=float, default=40.0)
a = p.parse_args()

T = f"water/{a.device}"
state = dict(level=a.start_level, total=1000.0, mode="AUTO", pump=False, fault="NONE", pump_since=None)

def on_message(c, _u, msg):
    cmd = msg.payload.decode().strip().upper()
    ok = cmd in ("PUMP:AUTO", "PUMP:ON", "PUMP:OFF", "RESET")
    if cmd.startswith("PUMP:") and ok:
        state["mode"] = cmd.split(":")[1]
    if cmd == "RESET":
        state["fault"] = "NONE"
    c.publish(f"{T}/ack", json.dumps({"type": "ack", "cmd": cmd if ok else "UNKNOWN", "ok": int(ok)}))
    print("command:", cmd, "->", "ok" if ok else "rejected")

c = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2) if hasattr(mqtt, "CallbackAPIVersion") else mqtt.Client()
c.will_set(f"{T}/status", "offline", qos=1, retain=True)
c.on_message = on_message
c.connect(a.host, a.port, 60)
c.subscribe(f"{T}/cmd", 1)
c.publish(f"{T}/status", "online", qos=1, retain=True)
c.loop_start()

try:
    while True:
        dt = a.interval * a.speed
        # --- pump decision (same rules as the STM32 firmware) ---
        if state["fault"] == "NONE":
            if state["mode"] == "ON": state["pump"] = True
            elif state["mode"] == "OFF": state["pump"] = False
            else:
                if not state["pump"] and state["level"] <= 20: state["pump"] = True
                if state["pump"] and state["level"] >= 90: state["pump"] = False
        else:
            state["pump"] = False
        if state["pump"] and state["pump_since"] is None: state["pump_since"] = time.time()
        if not state["pump"]: state["pump_since"] = None

        flow = 0.0 if (a.dry_run and state["pump"]) else (12.3 if state["pump"] else 0.0)
        # --- tank model ---
        state["level"] += (0.9 if state["pump"] and flow > 0 else -0.25) * dt
        state["level"] = max(0.0, min(100.0, state["level"]))
        state["total"] += flow / 60.0 * dt
        # --- faults ---
        if state["pump"] and state["pump_since"] and time.time() - state["pump_since"] > 10 and flow < 1.0:
            state["fault"] = "DRY_RUN"; state["pump"] = False
        if state["level"] >= 98: state["fault"] = "OVERFLOW"; state["pump"] = False

        tele = {"type": "telemetry", "level_mm": int(state["level"] * 10), "level_pct": int(state["level"]),
                "flow_lpm": f"{flow:.1f}", "total_l": int(state["total"]), "pump": int(state["pump"]),
                "mode": state["mode"], "fault": state["fault"], "leak": 0, "sensors_ok": 1}
        # flow_lpm is sent as a bare number by the firmware (e.g. 12.3), so emit it unquoted
        payload = json.dumps(tele).replace(f'"{flow:.1f}"', f"{flow:.1f}")
        c.publish(f"{T}/telemetry", payload)
        print(payload)
        time.sleep(a.interval)
except KeyboardInterrupt:
    c.publish(f"{T}/status", "offline", qos=1, retain=True)
    c.loop_stop(); c.disconnect()
