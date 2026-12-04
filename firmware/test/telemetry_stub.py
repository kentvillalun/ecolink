"""Loopback-only Phase 4B API fixture. Uses a disposable key and no storage."""

import argparse
import json
import math
from datetime import datetime, timedelta, timezone
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer


TEST_KEY = "phase4b-local-test"
RANGES = {
    "soilRaw": (0, 4095),
    "soilMoisturePercent": (0, 100),
    "temperatureC": (-40, 80),
    "humidityPercent": (0, 100),
    "flowRateLpm": (0, math.inf),
}


def success_body():
    expires_at = datetime.now(timezone.utc) + timedelta(seconds=45)
    return json.dumps({
        "status": "success",
        "config": {
            "startThresholdPercent": 42,
            "stopThresholdPercent": 70,
            "runtimeLimitSeconds": 480,
            "cooldownSeconds": 1800,
            "pulsesPerLitre": None,
            "soilDryRaw": None,
            "soilWetRaw": None,
        },
        "command": {
            "id": "6f1c1c1e-0a0e-4c1b-9d1d-0f6f7a2b3c4d",
            "durationSeconds": 30,
            "expiresAt": expires_at.isoformat(timespec="milliseconds").replace("+00:00", "Z"),
        },
    }).encode("ascii")


def valid_readings(readings):
    if not isinstance(readings, dict) or set(readings) != set(RANGES) | {"pumpState", "pumpSource"}:
        return False
    if readings["pumpState"] != "IDLE" or readings["pumpSource"] is not None:
        return False
    raw = readings["soilRaw"]
    if raw is not None and type(raw) is not int:
        return False
    return all(
        readings[name] is None or (
            type(readings[name]) in (int, float) and
            low <= readings[name] <= high and math.isfinite(readings[name])
        )
        for name, (low, high) in RANGES.items()
    )


class Handler(BaseHTTPRequestHandler):
    def log_message(self, format_string, *args):
        pass

    def respond(self, status, body=b"{}", headers=()):
        self.send_response(status)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        for name, value in headers:
            self.send_header(name, value)
        self.end_headers()
        self.wfile.write(body)
        print(f"Stub response: HTTP {status}", flush=True)

    def do_POST(self):
        if self.path != "/device/readings":
            self.respond(404)
            return
        if self.headers.get("x-device-key") != TEST_KEY:
            self.respond(401)
            return
        try:
            length = int(self.headers.get("Content-Length", "0"))
            if not 0 < length <= 512 or self.headers.get_content_type() != "application/json":
                self.respond(400)
                return
            readings = json.loads(self.rfile.read(length))
        except (ValueError, OverflowError, RecursionError):
            self.respond(400)
            return
        try:
            valid = valid_readings(readings)
        except OverflowError:
            valid = False
        if not valid:
            self.respond(400)
            return

        scenario = self.server.scenario
        if scenario == "rate":
            self.respond(429, headers=(("Retry-After", "30"),))
        elif scenario == "server":
            self.respond(503)
        elif scenario == "malformed":
            self.respond(200, b'{"status":')
        elif scenario == "redirect":
            self.respond(302, headers=(("Location", "/unapproved"),))
        else:
            self.respond(200, success_body())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=8765)
    parser.add_argument("--scenario", choices=("success", "rate", "server", "malformed", "redirect"),
                        default="success")
    args = parser.parse_args()
    with ThreadingHTTPServer(("127.0.0.1", args.port), Handler) as server:
        server.scenario = args.scenario
        print(f"Loopback telemetry stub on port {args.port}.", flush=True)
        server.serve_forever()


if __name__ == "__main__":
    main()
