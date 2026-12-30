"""Šum test_parovi programa u mirnom vazduhu: python sum.py [sekundi] [COM7]"""
import re, sys, time, statistics as st
import serial
sys.stdout.reconfigure(encoding="utf-8")

L, C = 0.174, 347.7
K = C * C / (2 * L) / 1e6          # m/s po µs razlike suprotnih smerova (~0,35)
LINE = re.compile(rb"S1=(-?\d+) S2=(-?\d+) S3=(-?\d+) S4=(-?\d+)")

def parse(raw):
    return [tuple(map(int, m.groups())) for m in LINE.finditer(raw)]

assert parse(b"S1=961 S2=951 S3=920 S4=979\n") == [(961, 951, 920, 979)]

secs = float(sys.argv[1]) if len(sys.argv) > 1 else 60
port = sys.argv[2] if len(sys.argv) > 2 else "COM7"
with serial.Serial(port, 115200, timeout=1, dsrdtr=False, rtscts=False) as s:
    s.dtr = s.rts = False
    time.sleep(1); s.reset_input_buffer()
    t0, raw = time.time(), b""
    while time.time() - t0 < secs:
        raw += s.read(4096)
rows = [r for r in parse(raw) if min(r) > 0]
rate = len(rows) / secs
print(f"{len(rows)} merenja za {secs:.0f} s = {rate:.1f} Hz, odbačeno (bez odjeka): {len(parse(raw)) - len(rows)}")

w = max(1, round(rate))            # prozor od ~1 s
for name, a, b in (("X (S2-S1)", 0, 1), ("Y (S4-S3)", 2, 3)):
    d = [r[b] - r[a] for r in rows]
    chunks = [d[i:i + w] for i in range(0, len(d) - w + 1, w)]
    sd_mean = st.pstdev([st.mean(c) for c in chunks]) if len(chunks) > 1 else float("nan")
    sd_med = st.pstdev([st.median(c) for c in chunks]) if len(chunks) > 1 else float("nan")
    meds = [st.median(c) * K for c in chunks]
    print(f"{name}: srednje {st.mean(d):+.1f} µs | 1 merenje ±{st.pstdev(d) * K:.2f} m/s"
          f" | prosek 1 s ±{sd_mean * K:.2f} m/s | medijana 1 s ±{sd_med * K:.2f} m/s"
          f" (raspon {max(meds) - min(meds):.2f} m/s)")
