# Pre-registered predictions (committed before the authoritative sweep completed)

Study: the latency cost of concurrent requests to a local llama.cpp inference server, measured
closed-loop (concurrency C = exactly C requests in flight), across C in {1,2,3,4,6,8,12}, on two
model sizes (1.5B and 0.5B, Q4_K_M), 3 independent repeats per cell, warmup discarded. The server
is configured with 4 parallel slots.

A brief pilot probe (single run, Python client) informed these predictions; the authoritative run
raises the power (true-concurrency C++ client, 3 repeats, bootstrap CIs on quantiles, both models,
>=1000 inter-token samples per cell) and can still falsify them.

Predictions:

1. **Inter-token jitter stays flat and low.** The ratio p99/p50 of inter-token latency stays below
   1.5x at every concurrency level, for both models. Steady-state decode is deterministic even
   under load; concurrency does not add per-token jitter.

2. **Per-token latency grows with concurrency up to the slot count, then saturates (a batching
   tax).** Median inter-token latency rises monotonically from C=1 to C=4 (the slot count) by a
   clear margin (at least 1.3x), and does not keep rising materially from C=4 to C=12.

3. **End-to-end latency shows a queueing cliff past the slot count.** Median time-to-first-token
   at C=12 is at least 2x its C=1 value, because requests beyond the 4 slots wait for a slot to
   free, even though per-token latency (prediction 2) has already saturated.

Falsifiers:
- If p99/p50 inter-token jitter exceeds 1.5x at any concurrency for either model, prediction 1 is
  wrong.
- If median inter-token latency at C=4 is not clearly above C=1, prediction 2 is wrong.
- If median TTFT does not jump past the slot count, prediction 3 is wrong (the cost of excess
  concurrency would be elsewhere, not queueing).

If the data contradicts any prediction, the finding as measured is what ships; this file is not
edited after the results are in.
