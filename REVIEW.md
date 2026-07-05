# Adversarial review: latencytail

A skeptic's pass over the claims, and why each survives.

## "The C=4 jitter spike is measurement noise."
It reproduces in BOTH model sizes at EXACTLY the slot count (C=4), across all three independent
repeats, over >=12000 pooled inter-token samples per cell, and it is the argmax of jitter over the
whole concurrency range in both cases. Noise does not land on the same integer in two models three
times. The mechanism (full-but-not-queueing batch composition churn) predicts the location a priori:
below C=4 the batch is underfull and regular; above C=4 the active batch is pinned at 4 and regular
again; only at C=4 is it full and churning. The spike sits exactly where the mechanism says.

## "Your client is the bottleneck - you're measuring the load generator."
The client uses one OS thread per in-flight request, each blocked on recv (I/O-bound, not CPU-hot),
so at C<=12 it barely uses cores the server needs. Two independent cross-checks: (a) solo
client-side inter-token latency (6.15 ms) matches the server's own reported per-token timing
(~6.3 ms); (b) if the client were the bottleneck, jitter would rise monotonically with C as client
threads contend - instead it is flat except at the saturation knee, which a client-contention story
cannot produce.

## "The queueing cliff is just because closed-loop keeps C requests always in flight."
Yes - that is the definition of the regime, and it is stated. Closed-loop with C > slots means
C - slots requests are always waiting for a slot, so TTFT must include that wait. The claim is not
that queueing is surprising; it is the quantified decomposition: past saturation, essentially ALL
added latency is queueing (TTFT up 75-93x) and NONE is per-token (jitter and gap_p50 flat). That
separation is the finding.

## "You pre-registered after a pilot, so it was not blind."
Correct and disclosed. PREREG.md says a pilot informed the predictions and was committed before the
authoritative run. The point of the higher-powered run was confirmation with CIs across models and
repeats - and it earned its keep by falsifying prediction 1 at the saturation point, which the
underpowered single-run pilot (Python client, GIL-serialized token handling) had masked as 1.1x.

## "Timer resolution or SSE buffering fakes the gaps."
CLOCK_MONOTONIC_RAW resolves well below the millisecond gaps measured (~6-18 ms). llama.cpp flushes
one SSE event per token; the write callback timestamps each complete data line on arrival. Any
coalescing of two tokens into one recv would UNDER-count jitter, biasing against the spike we
report, not toward it.

## "analyze.py and verify.py could share a bug."
They share nothing: verify.py re-reads the raw JSONL, has its own plain-Python type-7 quantile (no
numpy), its own pooling, and asserts the regimes independently. analyze.py could be deleted and the
headline would still be checked end to end.

## Pre-registration honesty
Prediction 1 was wrong and is reported wrong; the three-regime result is what the data showed, not
what was predicted. PREREG.md is committed upstream of the results and left unedited.
