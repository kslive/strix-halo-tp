# Qwen4 35B · long answers on two GPUs

[Русский](README.ru.md) · [Short answers](../) · [HIP change](../cover.patch) · [Timings](runs.json) · [C++ report](../../../native/src/readers.cpp)

Cutting the number of GPU blocks that read ahead from **40 to 20** helped Uncensored in both passes. Pooled throughput rose **1.99%** against the same RX4 binary in mode 0. Most of the gain came from code. The regular A3B model gained **0.80%** overall and lost ground when we reversed the prompt order.

<!-- readers -->
| Model | Order | Stock | Mode 0 | Mode 4 | 4 vs 0 | Wins | Same |
| :-- | :-- | --: | --: | --: | --: | --: | --: |
| A3B | Forward | 143.18 | 143.52 | 147.03 | +2.44% | 8/10 | 10/10 |
| A3B | Reverse | 145.83 | 148.21 | 146.98 | -0.83% | 5/10 | 10/10 |
| A3B | Both | 144.49 | 145.83 | 147.00 | +0.80% | 13/20 | 20/20 |
| A3B | Code | 209.69 | 214.63 | 215.38 | +0.35% | 5/8 | 8/8 |
| A3B | Prose | 102.44 | 102.46 | 103.58 | +1.09% | 8/12 | 12/12 |
| Uncensored | Forward | 144.80 | 145.97 | 147.90 | +1.32% | 7/10 | 10/10 |
| Uncensored | Reverse | 147.36 | 146.56 | 150.46 | +2.66% | 9/10 | 10/10 |
| Uncensored | Both | 146.07 | 146.26 | 149.17 | +1.99% | 16/20 | 20/20 |
| Uncensored | Code | 208.43 | 203.25 | 211.59 | +4.10% | 7/8 | 8/8 |
| Uncensored | Prose | 104.15 | 106.20 | 106.78 | +0.55% | 9/12 | 12/12 |
<!-- /readers -->

**How to read this table.** All rates are tokens per second for one stream. Divide the total number of tokens after each first token by the sum of decode times. A 2,048-token limit lets prose stop naturally. Code reached the limit on all eight attempts per configuration. Each configuration produced 28,798 tokens on A3B and 28,568 on Uncensored. The main [model table](../../../README.md#models) uses medians at 320 tokens.

- Each pass starts fresh, checks a short known answer and warms up once. The ten [prompts](../../../bench/prompts.json) run forward in pass one and backward in pass two. Sampling uses temperature zero, reasoning off and a 1,048,576-token context window.
- A3B ran stock, 0, 4, then 4, 0, stock. Uncensored ran stock, 4, 0, then 0, 4, stock. Stock uses the published [A3B](../../../models/qwen4-35b-a3b/) or [Uncensored](../../../models/qwen4-35b-a3b-uncensored/) preset. Uncensored switches from Gufo to RX4 for both experimental modes. Only the comparison of 4 with 0 isolates the choice of reader blocks.
- Wins and matching outputs compare 4 with 0 on the same request in the same pass. All 40 stock outputs also matched mode 0. The comparison ran locally before stripping text and digests. Equality measures repeatability. This test does not grade accuracy.
- Leaving out one prompt and its reverse at a time gives +0.56% to +1.02% for A3B and +1.47% to +2.31% for Uncensored. The sample contains ten distinct prompts. A separate CPU build overlapped part of the run. Small differences warrant another pass.

## Reproduce one pass

Build [the reader experiment](../) on both hosts and follow [the private link setup](../../../docs/RUN.md). Choose the same model and mode on each host. For regular A3B use `qwen4-35b-a3b`. Start rank 0 on A and rank 1 on B from separate terminals.

~~~bash
MODEL=qwen4-35b-a3b-uncensored
MODE=4
args=(--root "$ROOT" --rail "$RAIL" --build "$PWD/build/gufo-cover" --experimental-cover "$MODE")
# A
native/build/launch "$MODEL" rank0 "${args[@]}" --run
# B
native/build/launch "$MODEL" rank1 "${args[@]}" --run
~~~

On A, use `long-reverse` for the other order after restarting both ranks. Omit `--build` and `--experimental-cover` for stock and use port 8080. The final command recalculates the published table from the included measurements.

~~~bash
OUT=$(mktemp -d "$ROOT/long.XXXXXXXX")
native/build/bench --model "$MODEL" --family qwen --suite long-forward \
    --port 19561 --out "$OUT/forward.jsonl"
native/build/readers
~~~
