#!/usr/bin/env python3
"""ZG-205Z radar UART logger with a click-to-label web page.

Reads one UART line of the radar module (115200 8N1) through the CH340 RX pin,
splits `59 30 LEN ... SUM16` frames, and logs every frame, every raw chunk and
every label click with timestamps, so behaviour can be correlated with bytes.

  uv run --with pyserial python -u radar_logger.py [--port P] [--http 8765]

Output: captures/<YYYYmmdd-HHMMSS>/{frames,raw,labels}.jsonl
"""
import argparse, json, re, signal, struct, sys, threading, time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

import serial

HERE = Path(__file__).resolve().parent
LABELS = ["sitting still", "moving / waving", "walking toward", "walking away",
          "out of view / covered", "room empty"]
EVENTS = ["HA setting changed", "device rebooted", "wire moved"]

lock = threading.Lock()
frames, cmds, unparsed, labels = [], [], [], []
HDR = re.compile(rb"[\x58\x59]")
POLL = bytes.fromhex("5830008800")
st = {"label": "unlabelled", "since": time.time(), "bytes": 0, "bad": 0, "polls": 0}


def decode(f):
    d = {"cmd": f[1], "len": f[2]}
    if f[0] == 0x59 and f[1] == 0x30 and len(f) == 25:
        d.update(state=f[4], dist=struct.unpack_from("<H", f, 5)[0],
                 counter=struct.unpack_from("<I", f, 19)[0])
    return d


def reader(port, out, stop):
    ser = serial.Serial(port, 115200, timeout=0.05)
    fr, ff = open(out / "raw.jsonl", "a"), open(out / "frames.jsonl", "a")
    buf = bytearray()

    def skip(t, n):
        if n:
            with lock:
                unparsed.append({"t": t, "hex": buf[:n].hex(" "), "label": st["label"]})
            del buf[:n]

    while not stop.is_set():
        chunk = ser.read(4096)
        if not chunk:
            continue
        t = time.time()
        fr.write(json.dumps({"t": t, "hex": chunk.hex()}) + "\n"); fr.flush()
        with lock:
            st["bytes"] += len(chunk)
        buf += chunk
        while buf:
            m = HDR.search(buf)
            if not m:
                skip(t, len(buf))
                break
            skip(t, m.start())
            if len(buf) < 3 or len(buf) < buf[2] + 5:
                break
            n = buf[2] + 5
            f = bytes(buf[:n])
            if buf[2] > 64 or sum(f[:-2]) & 0xFFFF != struct.unpack_from("<H", f, n - 2)[0]:
                with lock:
                    st["bad"] += 1
                skip(t, 1)
                continue
            del buf[:n]
            with lock:
                rec = {"i": len(frames), "t": t, "hex": f.hex(" "), "label": st["label"],
                       "dir": "radar>host" if f[0] == 0x59 else "host>radar", **decode(f)}
                if f[0] == 0x59 and f[1] == 0x30:
                    frames.append(rec)
                elif f == POLL:
                    st["polls"] += 1
                else:
                    cmds.append(rec)
                    print(f"{time.strftime('%H:%M:%S')} {rec['dir']}: {rec['hex']}", flush=True)
            ff.write(json.dumps(rec) + "\n"); ff.flush()


def make_handler(out):
    page = (HERE / "radar_logger.html").read_text()

    class H(BaseHTTPRequestHandler):
        def log_message(self, *a):
            pass

        def send(self, body, ctype="application/json"):
            b = body.encode()
            self.send_response(200)
            self.send_header("Content-Type", ctype)
            self.send_header("Content-Length", str(len(b)))
            self.end_headers()
            self.wfile.write(b)

        def do_GET(self):
            if self.path == "/":
                return self.send(page, "text/html; charset=utf-8")
            assert self.path.startswith("/api/state"), self.path
            since = int(self.path.partition("since=")[2] or -1)
            with lock:
                body = json.dumps({
                    "label": st["label"], "since": st["since"], "bytes": st["bytes"],
                    "bad": st["bad"], "nframes": len(frames), "out": str(out),
                    "frames": [f for f in frames[max(since + 1, len(frames) - 400):]],
                    "unparsed": unparsed[-40:], "cmds": cmds[-60:], "polls": st["polls"], "labels": labels[-200:],
                    "presets": LABELS, "events": EVENTS, "now": time.time()})
            self.send(body)

        def do_POST(self):
            req = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
            t = time.time()
            rec = {"t": t, "kind": req["kind"], "text": req["text"]}
            with lock:
                if req["kind"] == "label":
                    st["label"], st["since"] = req["text"], t
                labels.append(rec)
            with open(out / "labels.jsonl", "a") as fh:
                fh.write(json.dumps(rec) + "\n")
            print(f"{time.strftime('%H:%M:%S')} {req['kind']}: {req['text']}", flush=True)
            self.send("{}")

    return H


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", default="/dev/cu.usbserial-120")
    ap.add_argument("--http", type=int, default=8765)
    a = ap.parse_args()
    out = HERE / "captures" / time.strftime("%Y%m%d-%H%M%S")
    out.mkdir(parents=True)
    print(f"radar logger: {a.port} @115200 -> {out}; UI http://localhost:{a.http}", flush=True)

    stop = threading.Event()
    rt = threading.Thread(target=reader, args=(a.port, out, stop), daemon=True)
    rt.start()
    srv = ThreadingHTTPServer(("127.0.0.1", a.http), make_handler(out))
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    signal.signal(signal.SIGTERM, lambda *_: sys.exit(0))
    t0 = time.time()
    try:
        while rt.is_alive():
            time.sleep(10)
            with lock:
                last = frames[-1] if frames else {}
                print(f"progress: {time.time() - t0:.0f}s frames={len(frames)} bad={st['bad']} "
                      f"polls={st['polls']} cmds={len(cmds)} unparsed_chunks={len(unparsed)} bytes={st['bytes']} label='{st['label']}' "
                      f"last state={last.get('state')} dist={last.get('dist')}", flush=True)
        rt.join()  # reader died: re-raise its exception context via the thread's traceback
    finally:
        stop.set()
        print(f"done: {len(frames)} frames, {st['bad']} bad checksums, {len(labels)} label clicks "
              f"in {time.time() - t0:.0f}s -> {out}", flush=True)


if __name__ == "__main__":
    main()
