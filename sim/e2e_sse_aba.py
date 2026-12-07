#!/usr/bin/env python3
"""Runner SSE A-B-A con evento tardío. Sólo usa APIs de cp_master_host."""
import argparse
import json
import select
import socket
import subprocess
import sys
import tempfile
import threading
import time
import urllib.error
import urllib.request
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
WAIT = 12.0
DEVICE = "sse-aba"
ENTITY = "sensor/Temperatura clima_sht4x_44"
OLD_ENTITY = "sensor/Obsoleta"


def free_port():
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


def api(port, path, body=None, method=None):
    data = None if body is None else json.dumps(body).encode()
    req = urllib.request.Request(
        f"http://127.0.0.1:{port}{path}", data=data,
        headers={"Content-Type": "application/json"} if data is not None else {},
        method=method or ("POST" if data is not None else "GET"))
    try:
        with urllib.request.urlopen(req, timeout=2) as r:
            raw = r.read()
    except urllib.error.HTTPError as e:
        raise RuntimeError(f"{method or req.method} {path}: HTTP {e.code}: "
                           f"{e.read().decode(errors='replace')}") from e
    return json.loads(raw) if raw else {}


def device_rows(doc):
    return doc.get("devices", [])


def seen_for(port, device_id):
    for d in device_rows(api(port, "/cp/api/devices")):
        if d.get("id") == device_id:
            return d.get("seen", [])
    return None


def wait_api(port, predicate, timeout=WAIT):
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        try:
            doc = api(port, "/cp/api/devices")
            if predicate(doc):
                return True
        except Exception:
            pass
        threading.Event().wait(0.05)
    return False


def state_event(entity, value):
    data = json.dumps({"id": entity, "value": value, "state": str(value)},
                      separators=(",", ":"))
    return f"event: state\r\ndata: {data}\r\n\r\n".encode()


def send_chunk(handler, data):
    handler.wfile.write(f"{len(data):X}\r\n".encode() + data + b"\r\n")
    handler.wfile.flush()


def peer_closed(sock, timeout=0):
    try:
        ready, _, _ = select.select([sock], [], [], timeout)
        if not ready:
            return False
        return sock.recv(1) == b""
    except OSError:
        return True


class ControlledSSE:
    """503 gatea intentos transitorios; sólo cuenta streams SSE 200."""
    def __init__(self, name):
        self.name = name
        self.lock = threading.Lock()
        self.phase = None
        self.confirmed = False
        self.rejected = 0
        self.phase_successes = 0
        self.successes = {}
        self.phase_events = {}
        self.cleanup = threading.Event()
        self.old_release = threading.Event()
        self.old_ready = threading.Event()
        self.old_written = threading.Event()
        self.old_closed = threading.Event()
        self.old_closed_early = threading.Event()
        self.b_probe = threading.Event()
        self.b_closed = threading.Event()

        control = self

        class Handler(BaseHTTPRequestHandler):
            protocol_version = "HTTP/1.1"

            def do_GET(self):
                if self.path.split("?", 1)[0] == "/events":
                    control.handle_events(self)
                    return
                self.send_response(404)
                self.send_header("Content-Length", "0")
                self.end_headers()

            def log_message(self, *_):
                pass

        self.httpd = ThreadingHTTPServer(("127.0.0.1", 0), Handler)
        self.httpd.daemon_threads = True
        self.httpd.block_on_close = False
        self.httpd.control = self
        self.port = self.httpd.server_address[1]
        self.thread = threading.Thread(target=self.httpd.serve_forever, daemon=True)
        self.thread.start()

    def begin_phase(self, name):
        with self.lock:
            self.phase = name
            self.confirmed = False
            self.rejected = 0
            self.phase_successes = 0
            self.phase_events[name] = threading.Event()
            self.successes[name] = 0

    def confirm_phase(self):
        with self.lock:
            self.confirmed = True

    def phase_count(self, name):
        with self.lock:
            return self.successes.get(name, 0)

    def wait_phase(self, name, timeout=WAIT):
        return self.phase_events[name].wait(timeout)

    def handle_events(self, handler):
        with self.lock:
            phase = self.phase
            reject = phase is None or not self.confirmed
            if not reject and self.rejected < 2:
                self.rejected += 1
                reject = True
            if reject:
                index = 0
            else:
                self.phase_successes += 1
                index = self.phase_successes
                self.successes[phase] = index
                self.phase_events[phase].set()
        if reject:
            handler.send_response(503)
            handler.send_header("Content-Length", "0")
            handler.send_header("Connection", "close")
            handler.end_headers()
            handler.close_connection = True
            return

        handler.send_response(200)
        handler.send_header("Content-Type", "text/event-stream")
        handler.send_header("Cache-Control", "no-cache")
        handler.send_header("Transfer-Encoding", "chunked")
        handler.end_headers()
        self.serve_stream(handler, phase, index)

    def serve_stream(self, handler, phase, index):
        try:
            if phase == "A1" and index == 1:
                send_chunk(handler, state_event(ENTITY, 21))
                self.old_ready.set()
                self.hold_old(handler)
            elif phase == "B":
                send_chunk(handler, state_event(ENTITY, 22))
                while not self.b_probe.wait(0.05):
                    if self.cleanup.is_set():
                        return
                    if peer_closed(handler.connection):
                        self.b_closed.set()
                        return
                while not self.cleanup.is_set():
                    send_chunk(handler, b": cancel-probe\r\n\r\n")
                    if peer_closed(handler.connection, 0.1):
                        self.b_closed.set()
                        return
            else:
                send_chunk(handler, state_event(ENTITY, 23))
                while not self.cleanup.wait(0.05):
                    if peer_closed(handler.connection):
                        return
        except OSError:
            if phase == "A1":
                self.old_closed_early.set()
            if phase == "B":
                self.b_closed.set()

    def hold_old(self, handler):
        while not self.cleanup.is_set():
            if self.old_release.wait(0.05):
                try:
                    send_chunk(handler, state_event(OLD_ENTITY, 99))
                    self.old_written.set()
                except OSError:
                    self.old_closed_early.set()
                    return
                if peer_closed(handler.connection, 3):
                    self.old_closed.set()
                return
            if peer_closed(handler.connection):
                self.old_closed_early.set()
                return

    def close(self):
        self.cleanup.set()
        self.old_release.set()
        self.b_probe.set()
        self.httpd.shutdown()
        self.httpd.server_close()
        self.thread.join(timeout=1)


def add_confirm(port, server, phase):
    server.begin_phase(phase)
    api(port, "/cp/api/devices/add", {
        "driver": "esphome", "host": "127.0.0.1",
        "port": server.port, "id": DEVICE})
    api(port, "/cp/api/devices/confirm", {
        "id": DEVICE, "kind": "clima",
        "links": [{"entity": ENTITY, "key": f"{DEVICE}/temperatura"}]})
    if not wait_api(port, lambda d: any(
            x.get("id") == DEVICE and x.get("status") == "confirmed"
            for x in device_rows(d))):
        raise RuntimeError(f"{phase}: la API no confirmó el dispositivo")
    server.confirm_phase()


def remove_device(port):
    api(port, "/cp/api/devices/remove", {"id": DEVICE})
    if not wait_api(port, lambda d: all(
            x.get("id") != DEVICE for x in device_rows(d))):
        raise RuntimeError("la API no quitó el dispositivo")


def wait_master(proc, port):
    end = time.monotonic() + WAIT
    while time.monotonic() < end:
        if proc.poll() is not None:
            raise RuntimeError(f"cp_master_host terminó con rc={proc.returncode}")
        try:
            if api(port, "/cp/api/ping").get("ok") is True:
                return
        except Exception:
            pass
        threading.Event().wait(0.05)
    raise RuntimeError("timeout esperando /cp/api/ping")


def wait_old_outcome(server, timeout=4):
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        if server.old_closed.is_set() or server.old_closed_early.is_set():
            return True
        threading.Event().wait(0.05)
    return False


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--master", default=".build/sim/cp_master_host.exe",
                        help="ruta a cp_master_host (por omisión, el de bash sim/build.sh)")
    args = parser.parse_args()
    binary = Path(args.master)
    if not binary.is_absolute():
        binary = ROOT / binary
    if not binary.is_file():
        print(f"SETUP FAIL: no existe {binary}", file=sys.stderr)
        return 2

    a, b = ControlledSSE("A"), ControlledSSE("B")
    state = tempfile.TemporaryDirectory()
    proc = None
    try:
        Path(state.name, "settings.json").write_text("{}\n", encoding="utf-8")
        master_port = free_port()
        proc = subprocess.Popen(
            [str(binary), "--bind", "127.0.0.1", "--port", str(master_port),
             "--state", state.name, "--speed", "1", "--no-time", "1", "--mdns", "0", "--sntp", "0"],
            cwd=ROOT, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        wait_master(proc, master_port)

        add_confirm(master_port, a, "A1")
        if not a.wait_phase("A1") or not a.old_ready.wait(2):
            raise RuntimeError("A1 no abrió su stream SSE")
        if not wait_api(master_port, lambda d: ENTITY in (seen_for(master_port, DEVICE) or [])):
            raise RuntimeError("A1 no apareció en devices[].seen")

        remove_device(master_port)
        add_confirm(master_port, b, "B")
        if not b.wait_phase("B"):
            raise RuntimeError("B no abrió su stream SSE")
        if not wait_api(master_port, lambda d: ENTITY in (seen_for(master_port, DEVICE) or [])):
            raise RuntimeError("B no apareció en devices[].seen")

        remove_device(master_port)
        add_confirm(master_port, a, "A2")
        b.b_probe.set()
        b_cancelled = b.b_closed.wait(4)
        a2_open = a.wait_phase("A2", WAIT)
        if a2_open:
            wait_api(master_port, lambda d: ENTITY in (seen_for(master_port, DEVICE) or []))

        # La sonda B confirma que el host procesó la vuelta a A antes de liberar A1.
        a.old_release.set()
        old_outcome = wait_old_outcome(a)
        final_seen = seen_for(master_port, DEVICE) or []

        a1_count, b_count, a2_count = (
            a.phase_count("A1"), b.phase_count("B"), a.phase_count("A2"))
        total = a1_count + b_count + a2_count
        open3 = a1_count == 1 and b_count == 1 and a2_count == 1 and total == 3
        old_event_disposed = (
            old_outcome and OLD_ENTITY not in final_seen)
        print(f"ORACLE abrir3conexiones: {'PASS' if open3 else 'FAIL'} "
              f"A1={a1_count} B={b_count} A2={a2_count} total={total}")
        print(f"ORACLE no_aceptar_evento_viejo: "
              f"{'PASS' if old_event_disposed else 'FAIL'} "
              f"B_cancelado={b_cancelled} evento_viejo_enviado={a.old_written.is_set()} cerrado_antes={a.old_closed_early.is_set()} "
              f"seen={sorted(final_seen)}")
        return 0 if open3 and old_event_disposed else 1
    except Exception as e:
        print(f"SETUP FAIL: {e}", file=sys.stderr)
        return 2
    finally:
        a.close()
        b.close()
        if proc is not None and proc.poll() is None:
            proc.terminate()
            try:
                proc.wait(timeout=3)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait(timeout=3)
        state.cleanup()


if __name__ == "__main__":
    raise SystemExit(main())
