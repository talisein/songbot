#!/usr/bin/env python3
"""Delay from fake_discord.py sending each FIXTURE_BURST frame to D++ parsing it.

  burst_delays.py OUT_DIR

Reads OUT_DIR/server.log (how many burst frames were sent, from the last
"last n=" mention) and OUT_DIR/client.log ("Unhandled event: FIXTURE_BURST"
lines, stamped HH:MM:SS.mmm local time by client.cpp). Prints the delay
distribution, the frames parsed late, and the frames never parsed.
"""

import datetime
import json
import re
import sys

out = sys.argv[1]
sent_total = 0
for line in open(f"{out}/server.log"):
    m = re.search(r"last n=(\d+)", line)
    if m:
        sent_total = int(m.group(1))

today = datetime.date.today()
delays = {}
for line in open(f"{out}/client.log"):
    if "Unhandled event: FIXTURE_BURST" not in line:
        continue
    stamp = line[:12]
    t = datetime.datetime.combine(today, datetime.time.fromisoformat(stamp)).timestamp()
    d = json.loads(line[line.index("{"):])["d"]
    delays[d["n"]] = t - d["sent"]

if not sent_total:
    print("no burst frames were sent: the instrument measured nothing")
    sys.exit(1)

parsed = sorted(delays)
missing = [n for n in range(1, sent_total + 1) if n not in delays]
vals = sorted(delays.values())
print(f"sent {sent_total}, parsed {len(parsed)}, never parsed {len(missing)}")
if vals:
    pct = lambda p: vals[min(len(vals) - 1, int(p * len(vals)))]
    print(f"delay s: min {vals[0]:.3f} median {pct(0.5):.3f} p99 {pct(0.99):.3f} max {vals[-1]:.3f}")
    late = [(n, delays[n]) for n in parsed if delays[n] > 0.25]
    print(f"parsed more than 0.25 s after sending: {len(late)}")
    for n, d in late[:20]:
        print(f"  n={n} delay={d:.3f}")
if missing:
    print(f"never parsed (first 20): {missing[:20]}")
