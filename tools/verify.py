#!/usr/bin/env python3
"""Independent verification of the latencytail headline, sharing NO code with analyze.py or the
C++ harness. Re-reads results/latbench.jsonl, re-pools inter-token gaps and TTFT per (model,
concurrency) with its own plain-Python quantile, and asserts the three-regime finding that the
authoritative run produced (and which falsified the naive pre-registered "jitter flat everywhere"):

(1) Away from saturation, decode is deterministic: inter-token jitter p99/p50 < 1.5 at both C=1
    and the top concurrency, for both models.
(2) A batching tax below saturation: median inter-token latency at C=SLOTS clearly exceeds C=1.
(3) A jitter SPIKE exactly at the slot-saturation point: jitter is maximal at C=SLOTS and exceeds
    1.8 there - the one concurrency where per-token latency is not smooth.
(4) A queueing cliff past saturation: median TTFT at the top concurrency is >=10x its C=1 value,
    while per-token latency has already saturated.
Exit non-zero on mismatch. Run in the gate.
"""
from __future__ import annotations

import sys

SLOTS = 4


def quantile(xs: list[float], q: float) -> float:
    s = sorted(xs)
    if not s:
        raise ValueError("empty")
    if len(s) == 1:
        return s[0]
    pos = q * (len(s) - 1)
    lo = int(pos)
    frac = pos - lo
    if lo + 1 >= len(s):
        return s[-1]
    return s[lo] + frac * (s[lo + 1] - s[lo])


def main() -> int:
    import json
    rows = [json.loads(x) for x in open("results/latbench.jsonl") if x.strip()]
    live = [r for r in rows if not r["warmup"] and r["ok"]]
    models = sorted({r["model"] for r in live})
    ok = True
    for m in models:
        cs = sorted({r["c"] for r in live if r["model"] == m})
        jit: dict[int, float] = {}
        gap50: dict[int, float] = {}
        ttft50: dict[int, float] = {}
        for c in cs:
            sub = [r for r in live if r["model"] == m and r["c"] == c]
            gaps = [g for r in sub for g in r["gaps_ms"]]
            gap50[c] = quantile(gaps, 0.5)
            jit[c] = quantile(gaps, 0.99) / gap50[c]
            ttft50[c] = quantile([r["ttft_ms"] for r in sub], 0.5)
        c1, cmax = cs[0], cs[-1]
        c_sat = min(cs, key=lambda x: abs(x - SLOTS))
        det_offpeak = jit[c1] < 1.5 and jit[cmax] < 1.5
        batching_tax = gap50[c_sat] > gap50[c1] * 1.3
        spike_at_sat = jit[c_sat] > 1.8 and c_sat == max(jit, key=lambda k: jit[k])
        queue_cliff = ttft50[cmax] > ttft50[c1] * 10.0
        print(f"  {m}: det_offpeak(jit C{c1}={jit[c1]:.2f},C{cmax}={jit[cmax]:.2f})={det_offpeak}"
              f" | tax(gap C{c1}={gap50[c1]:.1f}->C{c_sat}={gap50[c_sat]:.1f})={batching_tax}"
              f" | spike(jit C{c_sat}={jit[c_sat]:.2f} is max)={spike_at_sat}"
              f" | cliff(ttft C{c1}={ttft50[c1]:.0f}->C{cmax}={ttft50[cmax]:.0f})={queue_cliff}")
        ok = ok and det_offpeak and batching_tax and spike_at_sat and queue_cliff
    if ok:
        print("VERIFY OK: three regimes - batching tax below saturation, a jitter spike exactly "
              "at the slot count, a steep queueing cliff beyond it; decode smooth elsewhere")
        return 0
    print("VERIFY FAILED", file=sys.stderr)
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
