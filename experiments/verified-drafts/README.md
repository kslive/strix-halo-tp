# Verified drafts for tool calls

[Русский](README.ru.md) · [Overview](../../README.md) · [Muse build](../../models/muse-glimmer-15-30b/)

<!-- draft-summary -->
**Muse Glimmer** completed 10 successful tool requests in **27.38 s** instead of 137.12 s (5.01×). Over the entire suite, the time for 56 responses fell by **42.7%**. Every output matched the original, including 8 failed checks.
<!-- /draft-summary -->

<picture>
    <source media="(max-width: 600px)" srcset="../../assets/draft-time-small-v24055e887e8a.svg">
    <img alt="Muse tool call time and mean elapsed time per passing request, before and after the C++ patch." src="../../assets/draft-time-v482b39585a98.svg">
  </picture>

## What changed

Muse previously generated one token at a time whenever a grammar constrained the answer. In [this C++ patch](muse.patch), the two ranks can run their existing speculative decoder when both have the same grammar. The main model still verifies each proposed token. The change applies to one active sequence with greedy decoding. Sampling, log probabilities, penalties, explicit reasoning budgets and constraints unavailable on the peer keep the original path.

For ordinary prose and code without a tool schema, this change leaves generation alone. The gains depend on how much of a request uses the constrained path.

## Results

<!-- draft-table -->
### Muse Glimmer 1.5 30B

Paired responses **56/56**  ·  Passed in both builds **48/56**  ·  [Measurements](results/muse.json)

| Requests | Pass | Total seconds | Time saved | Decode tok/s | First event, ms | Faster |
| :-- | --: | --: | --: | --: | --: | --: |
| All responses | 48/56 | 359.17 → 205.74 | 42.7% | 43.1 → 89.2 | 593 → 592 | 38/56 |
| Original first | 24/28 | 179.56 → 102.74 | 42.8% | 43.1 → 89.4 | 598 → 589 | 18/28 |
| Patch first | 24/28 | 179.61 → 103.00 | 42.7% | 43.1 → 89.1 | 588 → 592 | 20/28 |
| Passed only | 48/48 | 304.46 → 194.88 | 36.0% | 47.7 → 85.8 | 613 → 616 | 33/48 |
| Tools, passed | 10/10 | 137.12 → 27.38 | 80.0% | 20.6 → 169.9 | 1522 → 1415 | 10/10 |
| Data and edits, passed | 18/18 | 56.55 → 56.65 | -0.2% | 210.3 → 209.9 | 791 → 798 | 10/18 |
| Open generation, nonempty | 16/16 | 108.88 → 108.94 | -0.1% | 49.9 → 49.9 | 396 → 401 | 10/16 |
| Short checks | 4/10 | 4.80 → 4.72 | 1.7% | 64.0 → 69.6 | 394 → 400 | 6/10 |

Same failures in both builds `calc` (2/2), `spot_04` (2/2), `spot_17` (2/2), `tools` (2/2).
<!-- /draft-table -->

Time includes the prompt, generation and loopback HTTP completion. Each row totals the same requests on both builds. A negative saving means a slowdown. The chart uses mean time per passing request. The table shows both orders including failures and breaks out requests passing in both builds. The first event is the median wait for the first streamed delta. A tool call can arrive as one buffered event.

Decode speed is total server-generated tokens divided by total server decode seconds. The API medians in the [main comparison](../../RESULTS.md) use different prompts and compare one host with two.

## Checks and limits

- Each order uses a fresh process on both hosts for each build. Both start with one excluded warmup. We ran [28 tasks](study.txt) with the original first, then [the reverse order](mirror.txt) with a different data seed and the patch first. The fixed prose and code prompts repeat. Neither build reported a prompt cache hit.
- [The C++ client](../../native/cli/draft-probe.cpp) uses the [same test definitions](requests.hpp) for both builds. It verifies tool names, argument values and order. The suite also covers structured output, edits, retrieval, ordinary code and prose, and short graded questions. Open generation checks for a nonempty answer without tool calls. The comparison also verifies exact equality to the original. It does not evaluate the correctness of free-form code.
- [The verifier](../../native/src/drafts.cpp) rebuilds the request hash from the data seed and service alias. It requires identical text and tool digests, reasoning digests and lengths, finish reasons, token counts, call counts and grades. Two matching failures still count as failures. Results include all timeouts at the token limit. Two runs per task cannot establish a universal speed or quality guarantee.
- The [published data](results/) contains timing and equality evidence for synthetic requests. The local service name is part of the request hash. A different alias produces a different input hash.

## Reproduce the test

Build the [native tools](../../docs/BUILD.md) and follow [the Muse profile](../../models/muse-glimmer-15-30b/#matched-engine-tests) for the control. Use distinct working directories. For the trial apply the patch after preparing the same sources. Set the transport, weights, `ROLE` (`rank0` or `rank1`), `ROOT` and `RAIL` following [the launch guide](../../docs/RUN.md). Start both ranks in the documented order.

~~~bash
# From the repository root, on each host
export SRC_DIR="$PWD/work/verified-muse"
export BUILD_DIR="$PWD/build/verified-muse"
native/build/prepare --out "$SRC_DIR" gufo-rx4 muse
bash experiments/read-ahead/apply.sh "$SRC_DIR/gufo-rx4" gufo
patch="$PWD/experiments/verified-drafts/muse.patch"
git -C "$SRC_DIR/muse" apply --check "$patch"
git -C "$SRC_DIR/muse" apply "$patch"
c++ -std=c++20 -Wall -Wextra -Werror -I"$SRC_DIR/muse" \
    experiments/verified-drafts/check_muse.cpp -o "$SRC_DIR/check_muse"
"$SRC_DIR/check_muse"
bash tools/build.sh gufo-rx4
native/build/launch muse-glimmer-15-30b "$ROLE" --root "$ROOT" --rail "$RAIL" \
    --build "$BUILD_DIR" --read-ahead stride-draft --run
~~~

Run the loopback client on the coordinator once per fresh launch. Save each run in a separate directory. Change the model alias and port to the values served there.

~~~bash
suite=experiments/verified-drafts
native/build/draft-probe 8080 muse-glimmer-15-30b muse 743 $(cat "$suite/study.txt") > forward.jsonl
# Use a fresh process for the other build and each order
native/build/draft-probe 8080 muse-glimmer-15-30b muse 915 $(cat "$suite/mirror.txt") > reverse.jsonl
~~~

For an offline check, run `ctest --test-dir native/build --output-on-failure`, then `native/build/pages --check`. The latter regenerates the comparisons and SVG charts in memory and rejects a stale number or image.
