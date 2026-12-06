#!/usr/bin/env python3
"""Preview server for web/victron-ui.js without hardware.

Serves the page the ESPHome web_server builds for js_include/css_include and
emulates its v3 backend: GET /events (SSE: ping, state, log) and
POST /<domain>/<name>/<action>. Values are simulated per device family.

    python3 web/preview/mock_server.py mppt --port 8080
"""

from __future__ import annotations

import argparse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import math
from pathlib import Path
import queue
import random
import threading
import time
from urllib.parse import parse_qs, unquote, urlparse

WEB = Path(__file__).resolve().parent.parent
# The page web_server builds for js_include/css_include, and for js_url/css_url (--url)
INDEX = (
    "<!DOCTYPE html><html><head><meta charset=UTF-8><link rel=icon href=data:>"
    "<link rel=stylesheet href=/0.css></head><body>"
    "<script type=module src=/0.js></script><esp-app></esp-app></body></html>"
)
INDEX_URL = (
    "<!DOCTYPE html><html><head><meta charset=UTF-8><link rel=icon href=data:>"
    '<link rel=stylesheet href="/0.css"></head><body>'
    '<esp-app></esp-app><script src="/0.js"></script></body></html>'
)

CONFIG, DIAG = 1, 2


def s(name, uom, base, amp=0.0, dec=2, cat=0):
    return {
        "domain": "sensor",
        "name": name,
        "uom": uom,
        "base": base,
        "amp": amp,
        "dec": dec,
        "cat": cat,
    }


def t(name, value, cat=0):
    return {"domain": "text_sensor", "name": name, "value": value, "cat": cat}


def b(name, value, cat=0):
    return {"domain": "binary_sensor", "name": name, "value": value, "cat": cat}


def n(name, uom, value, lo, hi, step, cat=CONFIG):
    return {
        "domain": "number",
        "name": name,
        "uom": uom,
        "value": value,
        "min": lo,
        "max": hi,
        "step": step,
        "cat": cat,
    }


def sel(name, options, value, cat=0):
    return {
        "domain": "select",
        "name": name,
        "options": options,
        "value": value,
        "cat": cat,
    }


def sw(name, value, cat=CONFIG):
    return {"domain": "switch", "name": name, "value": value, "cat": cat}


def btn(name, cat=0):
    return {"domain": "button", "name": name, "cat": cat}


COMMON_DIAG = [
    t("Firmware version", "1.64", DIAG),
    t("Serial number", "HQ2233XXXXX", DIAG),
]

DEVICES = {
    "mppt": (
        "Victron MPPT 100/30",
        [
            s("Panel power", "W", 312, 60, 0),
            s("Battery voltage", "V", 13.62, 0.08),
            s("Battery current", "A", 22.4, 4, 1),
            s("Yield today", "kWh", 1.84, 0.01, 2),
            s("Panel voltage", "V", 38.6, 1.5, 2),
            s("Charger temperature", "°C", 34.5, 0.6, 1),
            t("Device state", "Bulk"),
            b("No input power", False),
            n("Max charge current", "A", 30, 0, 30, 0.1),
            n("Absorption voltage", "V", 14.4, 10, 15, 0.01),
            n("Float voltage", "V", 13.8, 10, 15, 0.01),
            sel("Charger mode", ["On", "Off"], "On"),
            sel(
                "Load output mode",
                [
                    "Off",
                    "Auto (BatteryLife)",
                    "Alternative 1",
                    "Alternative 2",
                    "On",
                    "User defined 1",
                    "User defined 2",
                    "Automatic energy selector",
                ],
                "Auto (BatteryLife)",
                CONFIG,
            ),
            sw("Adaptive absorption", True),
            btn("Start equalisation"),
            btn("Stop equalisation"),
        ]
        + COMMON_DIAG,
    ),
    "bmv": (
        "SmartShunt 500A",
        [
            s("State of charge", "%", 82.4, 0.2, 1),
            s("Battery voltage", "V", 13.21, 0.05),
            s("Battery current", "A", -6.8, 2.5, 2),
            s("Power", "W", -90, 30, 0),
            s("Time to go", "min", 864, 20, 0),
            s("Consumed Ah", "Ah", -28.6, 0.2, 1),
            s("Battery current (high resolution)", "A", -6.812, 2.5, 3),
            n("Battery capacity", "Ah", 200, 1, 9999, 1),
            n("Charged voltage", "V", 13.2, 0, 95, 0.1),
            n("Tail current", "%", 4, 0.5, 10, 0.1),
            n("Discharge floor", "%", 50, 0, 99, 1),
            n("Alarm low SOC", "%", 20, 0, 99, 1),
            sel("Relay mode", ["Default", "Charge", "Remote"], "Remote", CONFIG),
            sw("Relay", False, 0),
            sw("Alarm buzzer", True),
        ]
        + COMMON_DIAG,
    ),
    "inverter": (
        "Phoenix Inverter 12/800",
        [
            s("AC out apparent power", "VA", 420, 80, 0),
            s("AC out voltage", "V", 230.1, 0.6, 1),
            s("AC out current", "A", 1.8, 0.35, 1),
            s("Battery voltage", "V", 12.84, 0.06),
            s("Lifetime energy", "kVAh", 418.3, 0.01, 1),
            t("Device state", "Inverting"),
            sel("Inverter mode", ["Inverter on", "Off", "Eco"], "Inverter on"),
            sel(
                "Relay mode",
                [
                    "Warnings and alarms",
                    "Remote",
                    "Disabled",
                    "Normal operation",
                    "Battery low",
                    "External fan",
                ],
                "Normal operation",
                CONFIG,
            ),
            sw("Relay", False, 0),
            n("Low battery shutdown", "V", 10.5, 9.3, 11.8, 0.01),
            btn("Save settings", CONFIG),
        ]
        + COMMON_DIAG,
    ),
    "orion": (
        "Orion XS 12/12-50A",
        [
            s("Input power", "W", 610, 40, 0),
            s("Input voltage", "V", 14.1, 0.1),
            s("Output voltage", "V", 13.92, 0.05),
            s("Output current", "A", 42.5, 3, 1),
            s("Charger temperature", "°C", 41.2, 0.5, 1),
            t("Device state", "Absorption"),
            sel("Charger mode", ["On", "Off"], "On"),
            sel("Device function", ["Charger", "PSU"], "Charger", CONFIG),
            n("Max charge current", "A", 50, 0, 50, 0.1),
            n("Start voltage", "V", 13.2, 8, 17, 0.01),
            n("Shutdown voltage", "V", 12.8, 8, 17, 0.01),
            sw("Adaptive absorption", True),
        ]
        + COMMON_DIAG,
    ),
    "charger": (
        "Blue Smart IP22 12/30",
        [
            s("Battery voltage", "V", 14.38, 0.04),
            s("Battery current", "A", 11.6, 1.2, 1),
            s("Charger maximum current", "A", 30, 0, 1),
            t("Device state", "Absorption"),
            n("Max charge current", "A", 30, 0, 30, 0.1),
        ]
        + COMMON_DIAG,
    ),
}

LOGS = [
    "[D][victron:377]: HEX get 0xEDF0 -> 300",
    "[D][sensor:104]: 'Battery voltage': Sending state 13.62 V",
    "[W][victron:488]: Write to register 0xEDF7 delayed: min_write_interval",
    "[D][victron:290]: Text block received, checksum OK",
]


class Device:
    def __init__(self, family: str):
        self.title, self.ents = DEVICES[family]
        self.family = family
        self.clients: list[queue.Queue] = []
        self.lock = threading.Lock()
        self.t0 = time.time()
        self.k = 0
        for e in self.ents:
            e["name_id"] = f"{e['domain']}/{e['name']}"
            if e["domain"] == "sensor":
                e["value"] = e["base"]

    def tick(self, k: float) -> None:
        for e in self.ents:
            if e["domain"] == "sensor" and e["amp"]:
                v = e["base"] + e["amp"] * (
                    0.85 * math.sin(k / 14 + len(e["name"]))
                    + 0.15 * random.uniform(-1, 1)
                )
                e["value"] = round(v, e["dec"])

    def state_json(self, e: dict, detail: bool) -> str:
        d = {
            "name_id": e["name_id"],
            "id": e["name_id"].replace("/", "-").replace(" ", "_").lower(),
        }
        dom = e["domain"]
        if detail:
            d.update(domain=dom, name=e["name"], entity_category=e["cat"], icon="")
        v = e.get("value")
        if dom == "sensor":
            d["value"] = v
            d["state"] = f"{v:.{e['dec']}f} {e['uom']}".strip()
            if detail:
                d["uom"] = e["uom"]
        elif dom == "number":
            d["value"] = f"{v}"
            d["state"] = f"{v} {e['uom']}".strip()
            if detail:
                d.update(
                    min_value=str(e["min"]),
                    max_value=str(e["max"]),
                    step=str(e["step"]),
                    mode=0,
                    uom=e["uom"],
                )
        elif dom in ("switch", "binary_sensor"):
            d["value"] = bool(v)
            d["state"] = "ON" if v else "OFF"
        elif dom in ("select", "text_sensor"):
            d["value"] = v
            d["state"] = v
            if dom == "select" and detail:
                d["option"] = e["options"]
        return json.dumps(d)

    def broadcast(self, event: str, data: str) -> None:
        with self.lock:
            for q in self.clients:
                q.put((event, data))

    def run(self) -> None:
        while True:
            time.sleep(1)
            self.k += 1
            k = self.k
            self.tick(k)
            for e in self.ents:
                if e["domain"] == "sensor":
                    self.broadcast("state", self.state_json(e, False))
            if k % 3 == 0:
                self.broadcast("log", f"\x1b[0;36m{random.choice(LOGS)}\x1b[0m")

    def command(self, path: str, query: dict) -> bool:
        parts = [unquote(p) for p in path.strip("/").split("/")]
        if len(parts) != 3:
            return False
        dom, name, action = parts
        for e in self.ents:
            if e["domain"] == dom and e["name"] == name:
                if action == "turn_on":
                    e["value"] = True
                elif action == "turn_off":
                    e["value"] = False
                elif action == "set" and "option" in query:
                    e["value"] = query["option"][0]
                elif action == "set" and "value" in query:
                    try:
                        value = float(query["value"][0])
                    except ValueError:
                        return False
                    if not math.isfinite(value):
                        return False
                    e["value"] = value
                elif action != "press":
                    return False
                self.broadcast("state", self.state_json(e, False))
                self.broadcast("log", f"[D][web_server]: {dom} '{name}' {action}")
                return True
        return False


def handler(dev: Device, index: str):
    class H(BaseHTTPRequestHandler):
        def log_message(self, *_):
            pass

        def send_body(self, code: int, ctype: str, body: bytes) -> None:
            self.send_response(code)
            self.send_header("Content-Type", ctype)
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)

        def do_GET(self):
            path = urlparse(self.path).path
            if path == "/":
                self.send_body(200, "text/html", index.encode())
            elif path == "/0.js":
                self.send_body(
                    200, "text/javascript", (WEB / "victron-ui.js").read_bytes()
                )
            elif path == "/0.css":
                self.send_body(200, "text/css", (WEB / "victron-ui.css").read_bytes())
            elif path == "/events":
                self.events()
            else:
                self.send_body(404, "text/plain", b"not found")

        def do_POST(self):
            u = urlparse(self.path)
            ok = dev.command(u.path, parse_qs(u.query))
            self.send_body(200 if ok else 404, "text/plain", b"")

        def events(self):
            self.send_response(200)
            self.send_header("Content-Type", "text/event-stream")
            self.send_header("Cache-Control", "no-cache")
            self.end_headers()
            q: queue.Queue = queue.Queue()

            def out(event: str, data: str) -> None:
                self.wfile.write(f"event: {event}\ndata: {data}\n\n".encode())

            cfg = {
                "title": dev.title,
                "comment": f"victron:{dev.family}",
                "ota": True,
                "log": True,
                "lang": "en",
                "uptime": int(time.time() - dev.t0),
            }
            out("ping", json.dumps(cfg))
            # History so the charts have data right away
            now = dev.k
            for k in range(now - 90, now):
                dev.tick(k)
                for e in dev.ents:
                    if e["domain"] == "sensor":
                        out("state", dev.state_json(e, k == now - 90))
            for e in dev.ents:
                out("state", dev.state_json(e, True))
            for line in LOGS:
                out("log", line)
            self.wfile.flush()
            with dev.lock:
                dev.clients.append(q)
            try:
                while True:
                    event, data = q.get()
                    out(event, data)
                    self.wfile.flush()
            except (BrokenPipeError, ConnectionResetError):
                pass
            finally:
                with dev.lock:
                    dev.clients.remove(q)

    return H


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("family", choices=sorted(DEVICES))
    ap.add_argument("--port", type=int, default=8080)
    ap.add_argument(
        "--url",
        action="store_true",
        help="serve the page of js_url/css_url instead of js_include",
    )
    args = ap.parse_args()
    dev = Device(args.family)
    threading.Thread(target=dev.run, daemon=True).start()
    print(f"http://localhost:{args.port}/ ({args.family})", flush=True)
    ThreadingHTTPServer(
        ("127.0.0.1", args.port), handler(dev, INDEX_URL if args.url else INDEX)
    ).serve_forever()


if __name__ == "__main__":
    main()
