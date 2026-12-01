"""Re-parse a capture's raw.jsonl offline (both directions, any command byte) and interleave label events."""
import json, struct, sys, time
from pathlib import Path
d = Path(sys.argv[1])
raw = [json.loads(l) for l in open(d / "raw.jsonl")]
ev = [json.loads(l) for l in open(d / "labels.jsonl")] if (d / "labels.jsonl").exists() else []
out = []
buf, bt = bytearray(), 0
for r in raw:
    buf += bytes.fromhex(r["hex"]); bt = r["t"]
    while len(buf) >= 5:
        if buf[0] not in (0x58, 0x59):
            out.append((bt, "junk", buf[:1].hex())); del buf[:1]; continue
        n = buf[2] + 5
        if buf[2] > 64:
            out.append((bt, "junk", buf[:1].hex())); del buf[:1]; continue
        if len(buf) < n: break
        f = bytes(buf[:n])
        if sum(f[:-2]) & 0xFFFF != struct.unpack_from("<H", f, n - 2)[0]:
            out.append((bt, "junk", buf[:1].hex())); del buf[:1]; continue
        del buf[:n]
        out.append((bt, "frame", f.hex(" ")))
out += [(e["t"], e["kind"], e["text"]) for e in ev]
out.sort()
skip = {"58 30 00 88 00"}
for t, k, x in out:
    if k == "frame" and (x in skip or x.startswith("59 30 14")): continue
    print(time.strftime("%H:%M:%S", time.localtime(t)) + f".{int(t*10)%10}", k, x)
