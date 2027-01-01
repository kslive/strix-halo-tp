# Live token streams · where the time goes

**[Home](../../README.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md) · [C++ & HIP](../../PATCHES.md)**

[Router pair](#router-pair) · [DeepSeek full](#deepseek-full) · [Same data, same chunk boundaries](#same-data-same-chunk-boundaries) · [What reached the client](#what-reached-the-client) · [Check the data](#check-the-data) · [Run the C++ comparison](#run-the-c-comparison)

[C++ scanner](worker.cpp) · [Client](../../native/cli/streams.cpp) · [Checks](../../native/src/replay.cpp) · [Raw timings](results.json) · [Original experiment](https://github.com/kslive/strix-halo-tp/tree/584afea15dec56ac16a25a527279e187d4ee1fdf/experiments/stream-languages)

**The C++ scanner saved 0.626–0.662 ms per 320-token answer compared with Python.** This is a small fraction of a response that takes several seconds to generate. The fastest live client varied by model. The [router test](#router-pair) measures the server side separately.

![Time spent scanning response chunks](../../assets/stream-languages.svg)

## Router pair

**Switching the router alone gave no reliable speedup.** With one copy of DeepSeek V4.1 Flash loaded on the pair, C++ won 9 of 20 comparisons. All 20 visible answers matched. The model was already using the C++ Gufo engine and DSpark on both routes.

[C++ router](../../native/router/) · [Raw rows](router-pair.json) · [Capture](../../native/cli/routes.cpp) · [Analysis](../../native/src/routes.cpp) · [Checks](../../native/tests/check_routes.cpp)

| Router | All, median | All, pooled | Code, median | Prose, median | Median first token |
| :-- | --: | --: | --: | --: | --: |
| Previous Rust service | 39.55 | 42.55 | 59.81 | 37.70 | 247 ms |
| C++ service | 39.41 | 42.27 | 59.99 | 38.20 | 246 ms |

Rates are in tokens per second. The four code prompts and six prose prompts each ran twice. The median paired change was **−0.32%**. The pooled rate changed by **−0.66%**, with a 95% prompt bootstrap interval of **−3.16% to +1.28%**. The sample covers ten distinct prompts. A small effect in either direction remains plausible.

### How to check

Run these commands from the repository root after [building the tools](../../native/). They need no running model.

~~~sh
native/build/routes --published
native/build/routes --report experiments/stream-languages/router-pair.json
~~~

Both routers shared the same two running engine processes, model weights, 1M context setting and sampling parameters. The C++ client warmed each route once, then alternated which route saw each prompt first. The return pass reversed both prompt order and route order within each prompt. The client checked both routers for a busy queue or a changed model and compared completion timestamps before and after each request. Responses were captured with arrival times and parsed after the transfer. The client compared visible text digests in memory. The file retains timings, counts and match flags. Reply text and digests were discarded.

For each of the 40 responses, the rate is 319 divided by the time between the first and last token of a 320-token answer. Pooled throughput uses the sum of those times. The analysis resamples whole prompts with replacement 50,000 times, preserving both orders in each draw. A separate two-sided check swaps route labels within each prompt across all 1,024 assignments. It gives p = 0.8203 for the absolute difference in total decode time under exchangeable labels.

To compare your own two local endpoints, use [the paired client](../../native/#compare-two-routers). The measured C++ candidate preceded a shutdown fix in the deployed service. A joint run with a different engine or freshly loaded weights is a separate experiment.

## DeepSeek full

**The repeat reached 39.87 tok/s on the same ten prompts.** That is 1.52 tok/s above the [original 38.35 median](../../models/deepseek-v41-flash/speed-1m.json). The original trial and the local API repeat were separate runs. Both used the same 1M context setting and DSpark. The change between dates cannot be attributed to one component.

| 320 tokens per answer | Median | Pooled | Code¹ | Prose¹ | First token |
| :-- | --: | --: | --: | --: | --: |
| Original benchmark | 38.35 | 41.54 | 58.11 | 34.90 | 252 ms |
| API, direct reader | **39.87** | **42.39** | **58.64** | **35.78** | 249 ms |
| API, extra C++ scanner | 39.75 | 41.62 | 56.38 | 35.43 | 246 ms |

¹ All speeds are in tokens per second. Each reader saw eight code answers and twelve prose answers. Pooled, code and prose rates use the total decode time. The first-token column gives the median.

[All 40 measurements](deepseek-full.json) · [Verification](../../native/src/full.cpp) · [Model card](../../models/deepseek-v41-flash/)

The two API readers ran **in the same session** on one loaded model. Both used the C++ driver. For each task one reader captured the stream directly. The other waited for a separate C++ process to acknowledge each chunk. The order alternated by prompt and was reversed on the return pass.

All 20 pairs matched by visible text digest. Prompt token counts and answer character counts also matched the original sample. The original file has no text hashes for this cross-run comparison. The additional scanner won 9 of 20 pairs. Two slower first-pass responses, `en_shop` and `go_pool`, account for much of the pooled difference. Both stayed in the sample. This result gives no evidence that adding a scanner speeds up generation.

## DeepSeek · four-prompt diagnostic

[Raw samples](deepseek-cpp.json) · [Reader order and validation](../../native/src/replay_results.cpp) · [Full model benchmark](../../models/deepseek-v41-flash/)

Both readers used the same local API on the first system with two GPUs serving a single request. After a warm-up, we sent four prompts twice per block, reversing order for the second block. All 16 replies matched their direct control within the block. The C++ worker acknowledged each chunk before the client recorded its arrival.

| Reader | Replies | Median tok/s | Pooled tok/s | Block 1 pooled | Block 2 pooled |
| :-- | --: | --: | --: | --: | --: |
| Direct | 8 | 44.48 | 46.25 | 45.72 | 46.79 |
| C++ subprocess | 8 | 44.59 | 47.10 | 47.15 | 47.05 |

The median difference was **0.11 tok/s**. The first and second blocks disagree on the size of the gain. Replaying a complete response took **2.93 µs** on the CPU. These timings do not establish a model speedup. The [original 1M control](../../models/deepseek-v41-flash/speed-1m.json) reached 38.35 tok/s. The [main chart](../../README.md#models) uses the [later API run](../verified-drafts/api/deepseek-v41-flash.json).

## Same data, same chunk boundaries

We replayed the body segments of four real model responses per model. The scanners detect the end marker, track whether a keepalive can be inserted safely between events and count event boundaries modulo 64. The original benchmark retained 64 bytes across HTTP reads. The current scanner buffers at most one 65,536-byte line so padded or fragmented markers can be distinguished from text inside a larger line. It measures this specific marker convention. It does not validate JSON, implement the full SSE standard, tokenize, or run the model.

| Model | Python, µs | C++, µs | Rust, µs | Python minus C++ |
| :-- | --: | --: | --: | --: |
| [Qwen4 35B](../../models/qwen4-35b-a3b/) | 683.04 | 20.86 | 49.55 | 0.662 ms |
| [35B Uncensored](../../models/qwen4-35b-a3b-uncensored/) | 649.52 | 7.65 | 33.28 | 0.642 ms |
| [Qwen3.8 Fast](../../models/qwen38-flash-next-q2/) | 640.79 | 14.59 | 34.90 | 0.626 ms |
| [GLM-5.3 Flash](../../models/glm53-flash/) | 640.88 | 11.44 | 38.34 | 0.629 ms |

For each prompt, a warmed worker processed the captured stream 32 times per round. The driver shuffled language order over seven rounds, checked the checksum and divided the median elapsed time by 32. The table shows the median of those four prompt results. Dispatch and the final acknowledgement are amortized over a round. These are elapsed times on the first Linux system. CPU clock and scheduling can vary. C++ uses a string-view search for line breaks, Rust traverses bytes, and Python uses byte regexes. These results belong to the implementations above.

## What reached the client

**All 80 answers matched their corresponding direct reference by visible text.** Each cell is the pooled rate for four 320-token answers. Each model served one sequence at a time on two GPUs. We used the Python LRU, sky colour, TypeScript queue and Russian railway tasks from the [fixed suite](../../bench/prompts.json).

| Model | Direct | Python worker | C++ worker | Rust worker | Local API |
| :-- | --: | --: | --: | --: | --: |
| Qwen4 35B | 130.44 | 130.92 | 123.80 | 131.48 | 126.60 |
| 35B Uncensored | 126.57 | 130.92 | 138.09 | 132.00 | 130.45 |
| Qwen3.8 Fast | 96.13 | 97.79 | 97.44 | 95.44 | 97.13 |
| GLM-5.3 Flash | 37.63 | 37.51 | 37.25 | 37.77 | 37.88 |

- The direct and worker columns use the same local HTTP reader and the same C++/HIP model engine. A worker runs in its own persistent process. The reader sends one length-prefixed body segment, waits for a one-byte reply, then records arrival. The direct column skips that round trip. Model speed can vary between otherwise identical requests.
- Each prompt visits all four paths in a rotation. Pooled throughput divides 1,276 intervals by the sum of first-to-last arrival times. Token counts and matching text are checked after streaming. The timing resolution is a body segment, which can carry multiple tokens.
- The API column uses the regular frontend, with two requests before and two after the direct block. It provides context. Cache state differs between cold and repeated prompts, so we do not infer router latency from this ordering. The four-prompt suite is smaller than the main ranking and deliberately includes repeated prompts.
- These measurements use the standard paired Qwen presets and the new [GLM Q6 mode 1](../glm-q6/). The 35B [work-distribution experiment](../gufo-cover/) uses another executable. The API and model services kept their existing runtimes during the test.

## Check the data

Run the [C++20 build](../../docs/BUILD.md#build-the-local-tools) first. The current checkout runs a C++ worker. The historical table above comes from the [archived implementations](https://github.com/kslive/strix-halo-tp/tree/584afea15dec56ac16a25a527279e187d4ee1fdf/experiments/stream-languages). The verification program reads their saved results without installing or running those workers.

~~~bash
native/build/streams --history
native/build/streams --verify
native/build/streams
~~~

The first command checks the 40 full-suite responses, the 16 DeepSeek responses and eight replays, the earlier 80 responses and 16 grouped replays, and the synthetic archive. The second compares the C++ scanner with an independent byte-at-a-time reader on 96 streams split into 898 fragments. Cases include UTF-8, padded terminal events, oversize lines and a false marker at a read boundary. The last command also measures a synthetic response with 320 deltas and a terminal marker.

### Earlier CPU-only test

The [six recorded orders](synthetic-archive.json) used a 59,744-byte synthetic fixture, 15 rounds per order and 256 replays per round. Median times per complete stream were about **6.03 µs in C++**, **26.55 µs in Rust** and **24.19 µs in Rattle**. Each build passed the original 92 cases. These numbers measure event scanning on one CPU. They exclude model execution, GPU memory access and the connection between stations.

## Run the C++ comparison

Start a pair with the [launch guide](../../docs/RUN.md). Choose an idle local endpoint and use its own alias, family and port. The example uses DeepSeek. The command creates a new file and refuses to replace an existing report.

~~~bash
native/build/streams --model deepseek-v41-flash --family deepseek --port 19561 \
  --full --out full.json
native/build/streams --model deepseek-v41-flash --family deepseek --port 19561 \
  --blocks 2 --out fresh.json
~~~

One warm-up precedes each comparison. The `--full` option runs 20 prompt pairs in the same order used by the main speed suite, with no replay stage. In the shorter diagnostic, each block sends four tasks twice, rotating direct reads and reads through the C++ subprocess. The next block reverses task order and swaps the first reader. Arrival time includes the worker acknowledgement. Text and call data remain in memory. The output contains counters, elapsed times and flags for equal responses. A mismatch makes the command fail. Each direct stream is also replayed seven times in batches of 32. For a compatible frontend with an idle-state endpoint, add `--guard-router` to stop if another job intervenes.
