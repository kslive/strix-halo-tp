# Live token streams · where the time goes

[Python](worker.py) · [C++](worker.cpp) · [Rust](worker.rs) · [Live client](live.py) · [Replays](driver.py) · [Raw timings](results.json)

**The C++ scanner saved 0.626–0.662 ms per 320-token answer compared with Python.** This is a small fraction of a response that takes several seconds to generate. The fastest live client varied by model. We kept the existing API.

![Time spent scanning response chunks](../../assets/stream-languages.svg)

## Same data, same chunk boundaries

We replayed the body segments of four real model responses per model. The scanners detect the end marker, track whether a keepalive can be inserted safely between events and count event boundaries modulo 64. The benchmark retains 64 bytes across HTTP reads, like the service used here. It measures this specific marker convention. It does not validate JSON, implement the full SSE standard, tokenize, or run the model.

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
- These measurements use the standard paired Qwen presets and the new [GLM Q6 mode 1](../glm-q6/). The 35B [work-distribution experiment](../gufo-cover/) uses another executable. The API and model services did not load new language runtimes for this test.

## Reproduce

From the repository root on x86-64 Linux, use a C++17 compiler, Rust with edition 2021 support, and Python 3.10 or later. We used GCC 15.2 and Rust 1.99 nightly from 2026-08-15 on the stations.

```bash
cd experiments/stream-languages
g++ -std=c++17 -march=native -O3 -Wall -Wextra -Werror worker.cpp -o scan-cpp
rustc --edition=2021 -C opt-level=3 -C target-cpu=native -D warnings worker.rs -o scan-rust
python3 -B driver.py
python3 -B report.py
```

The first command after compiling compares all three workers on 92 test streams split into 888 pieces, then times a synthetic fixture. The second checks the saved measurements and recomputes both tables. Our test input included partial terminal markers, CRLF boundaries and UTF-8 bytes split across reads.

With a pair already running using the [launch guide](../../docs/RUN.md), generate a fresh four-path block. Substitute the alias, family and loopback port of the local test server. The optional service-specific API column above was recorded with the same `measure` function against a separate frontend.

```bash
python3 -B live.py --port 8080 --family qwen --model qwen4-35b-a3b --out fresh.json
```

The live test uses one warm-up followed by 16 timed requests. Model-generated text, hashes and HTTP bytes live in memory only. Output files include timings, counts and match indicators. Keep the loopback server and the local pipe workers on the same host.
