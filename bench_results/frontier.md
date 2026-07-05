# latencytail: what does each concurrent request cost a local inference server?

Closed-loop: concurrency C means exactly C requests in flight. Metrics pool non-warmup requests across repeats.

## qwen05b

  C   n_gaps  gap_p50  gap_p99  gap_p999  jitter(p99/p50)  ttft_p50  ttft_p99  e2e_p50
  --  ------  -------  -------  --------  ---------------  --------  --------  -------
  1    12288     3.74     4.97      5.41             1.33     12.65     14.24   250.64
  2    12288     8.57    13.14     17.51             1.53     23.39     37.15   573.60
  3    12288     8.74    11.39     27.75             1.30     32.22     43.28   587.19
  4    12288     6.69    17.84     30.58             2.67     30.86     54.25   470.99
  6    12288     7.06     8.93     23.79             1.27    253.50    548.71   710.90
  8    12288     6.75     8.04      8.96             1.19    489.19    526.05   919.18
  12   12288     6.75     8.16      9.07             1.21    948.51    993.20  1375.05

- REGIME 1 (below saturation): a batching tax - median inter-token latency grows 3.7ms (C=1) -> 6.7ms (C=4), then saturates.
- REGIME 2 (at saturation): a jitter spike - inter-token p99/p50 peaks at 2.67 at C=4 (the slot count), versus 1.33 at C=1 and 1.21 at C=12. This is the one concurrency where decode is not smooth: the batch is full but not yet queueing, so its composition churns.
- REGIME 3 (past saturation): a queueing cliff - median TTFT jumps 12.6ms (C=1) -> 253.5ms (C=6) -> 948.5ms (C=12), while per-token latency and jitter have both flattened.

## qwen15b

  C   n_gaps  gap_p50  gap_p99  gap_p999  jitter(p99/p50)  ttft_p50  ttft_p99  e2e_p50
  --  ------  -------  -------  --------  ---------------  --------  --------  -------
  1    12288     6.15     7.55      8.29             1.23     27.24     30.24   417.94
  2    12288     9.47    11.56     37.68             1.22     38.11     68.06   656.35
  3    12288    16.29    20.66     56.89             1.27     65.23    105.22  1113.38
  4    12288    18.35    41.06     67.47             2.24     60.90    105.89  1252.73
  6    12288    19.14    27.75     57.69             1.45    698.51   1471.27  2008.81
  8    12288    18.38    20.73     21.71             1.13   1304.17   1368.92  2474.02
  12   12288    18.34    21.11     24.76             1.15   2529.05   2646.01  3698.90

- REGIME 1 (below saturation): a batching tax - median inter-token latency grows 6.2ms (C=1) -> 18.4ms (C=4), then saturates.
- REGIME 2 (at saturation): a jitter spike - inter-token p99/p50 peaks at 2.24 at C=4 (the slot count), versus 1.23 at C=1 and 1.15 at C=12. This is the one concurrency where decode is not smooth: the batch is full but not yet queueing, so its composition churns.
- REGIME 3 (past saturation): a queueing cliff - median TTFT jumps 27.2ms (C=1) -> 698.5ms (C=6) -> 2529.1ms (C=12), while per-token latency and jitter have both flattened.

