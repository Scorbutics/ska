#!/usr/bin/env python3
"""ska_relay : serves a web build of a ska game and relays its development console to a terminal.

  ska_relay.py <folder> [--port 8000] [--bind 0.0.0.0]

The pages opened with ?SKA_RELAY (cmake/ska_console.js) join it : a device with no console of its own (a phone) is driven from
a terminal, tools/ska-console --device <name> <command> (--relay http://<host>:<port>, else $SKA_RELAY, else
http://localhost:8000), and the lines the page prints are kept here (tools/ska-console --device <name> logs).

Plain HTTP, the page's own server (no mixed content, no other port) :
  GET  /relay/next?device=D&agent=A    the page waits (25 s at most) for a request : {"id", "command", "args"} (204 : none)
  POST /relay/answer?device=D&id=N     the page's answer (the JSON of the console)
  POST /relay/log?device=D             lines the page printed
  POST /relay/send?device=D            a terminal : {"command", "args", "timeout"} -> the answer (504 : none in time)
  GET  /relay/devices                  the devices seen : their name, agent, seconds since last seen
  GET  /relay/log?device=D&since=N     the lines kept (the last 5000) from line N : {"lines", "next"}
Another server of the pages (the game's live.py) reuses it : RelayHandler, handled by relay_get / relay_post.
"""
import argparse
import http.server
import json
import threading
import time
import urllib.parse

KEPT_LINES = 5000


class Device:
    def __init__(self, name):
        self.name = name
        self.agent = ""
        self.seen = 0.0
        self.orders = []
        self.answers = {}
        self.abandoned = set()
        self.lines = []
        self.dropped = 0


class Relay:
    def __init__(self):
        self.lock = threading.Condition()
        self.devices = {}
        self.next_id = 1

    def device(self, name):
        if name not in self.devices:
            self.devices[name] = Device(name)
        return self.devices[name]

    def next_order(self, name, agent, wait=25.0):
        with self.lock:
            device = self.device(name)
            device.agent = agent or device.agent
            device.seen = time.time()
            end = time.time() + wait
            while not device.orders and time.time() < end:
                self.lock.wait(end - time.time())
            device.seen = time.time()
            return device.orders.pop(0) if device.orders else None

    def send(self, name, command, args, timeout):
        with self.lock:
            device = self.device(name)
            order = {"id": self.next_id, "command": command, "args": args}
            self.next_id += 1
            device.orders.append(order)
            self.lock.notify_all()
            end = time.time() + timeout
            while order["id"] not in device.answers and time.time() < end:
                self.lock.wait(end - time.time())
            if order["id"] in device.answers:
                return device.answers.pop(order["id"])
            if order in device.orders:
                device.orders.remove(order)
            # (Its answer, when it comes, is dropped)
            device.abandoned.add(order["id"])
            return None

    def answer(self, name, order_id, reply):
        with self.lock:
            device = self.device(name)
            if order_id in device.abandoned:
                device.abandoned.discard(order_id)
                return
            device.answers[order_id] = reply
            self.lock.notify_all()

    def log(self, name, text):
        with self.lock:
            device = self.device(name)
            device.lines.extend(text.split("\n"))
            if len(device.lines) > KEPT_LINES:
                cut = len(device.lines) - KEPT_LINES
                device.lines = device.lines[cut:]
                device.dropped += cut

    def read_log(self, name, since):
        with self.lock:
            device = self.device(name)
            start = max(0, since - device.dropped)
            return {"lines": device.lines[start:], "next": device.dropped + len(device.lines)}

    def list(self):
        with self.lock:
            now = time.time()
            return [{"device": d.name, "agent": d.agent, "seen": round(now - d.seen, 1) if d.seen else None}
                    for d in self.devices.values()]


class RelayHandler(http.server.SimpleHTTPRequestHandler):
    """The files of a folder, and the relay under /relay/. "relay" : the Relay shared by the requests (set on the class)."""
    relay = None

    def relay_get(self):
        url = urllib.parse.urlparse(self.path)
        if not url.path.startswith("/relay/"):
            return False
        query = dict(urllib.parse.parse_qsl(url.query))
        name = query.get("device", "")
        if url.path == "/relay/next":
            order = self.relay.next_order(name, query.get("agent", ""))
            if order is None:
                self.send_json(None, 204)
            else:
                self.send_json(order)
        elif url.path == "/relay/devices":
            self.send_json(self.relay.list())
        elif url.path == "/relay/log":
            self.send_json(self.relay.read_log(name, int(query.get("since", "0"))))
        else:
            self.send_json({"error": "unknown"}, 404)
        return True

    def relay_post(self):
        url = urllib.parse.urlparse(self.path)
        if not url.path.startswith("/relay/"):
            return False
        query = dict(urllib.parse.parse_qsl(url.query))
        name = query.get("device", "")
        body = self.rfile.read(int(self.headers.get("Content-Length") or 0)).decode("utf-8", "replace")
        if url.path == "/relay/answer":
            self.relay.answer(name, int(query.get("id", "0")), json.loads(body))
            self.send_json({"ok": True})
        elif url.path == "/relay/log":
            self.relay.log(name, body)
            self.send_json({"ok": True})
        elif url.path == "/relay/send":
            order = json.loads(body)
            reply = self.relay.send(name, order["command"], order.get("args", []), float(order.get("timeout", 120)))
            if reply is None:
                self.send_json({"ok": False, "error": f"no answer from {name} within {order.get('timeout', 120)} s (its page open with ?SKA_RELAY ? a script still running ?)"}, 504)
            else:
                self.send_json(reply)
        else:
            self.send_json({"error": "unknown"}, 404)
        return True

    def send_json(self, value, status=200):
        body = b"" if value is None else json.dumps(value).encode()
        self.send_response(status)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        # (A page served by another server of this machine : sad-web, a dev server)
        self.send_header("Access-Control-Allow-Origin", "*")
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        if not self.relay_get():
            super().do_GET()

    def do_POST(self):
        if not self.relay_post():
            self.send_json({"error": "unknown"}, 404)

    def log_message(self, *args):
        pass


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("folder")
    parser.add_argument("--port", type=int, default=8000)
    parser.add_argument("--bind", default="0.0.0.0")
    args = parser.parse_args()
    folder = args.folder

    class Handler(RelayHandler):
        relay = Relay()

        def __init__(self, *a, **k):
            super().__init__(*a, directory=folder, **k)

    http.server.ThreadingHTTPServer.daemon_threads = True
    http.server.ThreadingHTTPServer((args.bind, args.port), Handler).serve_forever()


if __name__ == "__main__":
    main()
