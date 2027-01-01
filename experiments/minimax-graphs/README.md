# MiniMax · one computation graph per verification width

**[Home](../../README.md) · [Experiments](../../LAB.md) · [Archive](../../ARCHIVE.md) · [Models](../../MODELS.md)**

**Archived configuration.** See the [earlier measurements and limits](../../ARCHIVE.md).

[MiniMax card](../../models/minimax-m31-flash/) · [Engine patch](graphs.patch) · [Measurements](runs.json) · [Report](../../native/src/graphs.cpp)

![Verification steps and graph rebuilds per prompt](../../assets/minimax-graphs.svg)

The confidence head can stop a four-token proposal early. That gives the target model a changing sequence of batch sizes. On this backend a change can trigger a graph rebuild, scheduling work and buffer allocation on both machines. The [patch](graphs.patch#L88) keeps the original scheduler for prompts and single-token checks. It lazily allocates distinct schedulers for widths 2–5. Each holds its own graph inputs and paired metadata buffers. A switch synchronizes the previous and next schedulers before changing the active bank.

## One forward pass through the ten speed prompts

| Run | Proposals | Confidence cutoff | Median tok/s | Pooled tok/s | Accepted | Rebuilds |
|:---|---:|---:|---:|---:|---:|---:|
| Previous build | 4 | 0.45 | 11.47 | 12.46 | 1,431 / 2,010 | — |
| One shared scheduler | 4 | 0.45 | 11.29 | 12.34 | 1,431 / 2,010 | 1,153 / 1,759 |
| Scheduler per width | 4 | 0.45 | 14.61 | 15.19 | 1,431 / 2,010 | 114 / 1,759 |
| Standard DSpark | 2 | Off | 16.69 | 17.29 | 1,546 / 3,273 | — |

Keeping a scheduler for each width raised pooled throughput **23.16%** relative to the instrumented shared scheduler and won **10/10** comparisons. All ten verification paths and visible answer digests matched. For regular use the standard two-proposal preset still wins this comparison at **17.29 tok/s**.

Both instrumented runs use the same test binary, the same drafter and the same weights. The original run uses the previous binary without timing markers. The standard line uses only the forward half of the 20-request [target comparison](../../models/minimax-m31-flash/#does-drafting-actually-help). All four runs used a 1,000,000-token configured window, tile size 64, microbatch 128, Q4_0 K/V and zero reasoning budget.

A higher acceptance percentage can hide fewer usable tokens. Cutting the proposal at 0.45 left **1,431** accepted tokens out of 2,010. The simpler two-token policy yielded **1,546** out of 3,273. It saved the target model 115 verification steps, and the drafter had a smaller block to process.

## Read the trace

Each `widths` character is the target verification batch size, including the anchor. A `1` at the corresponding index of `rebuilds` means the target graph was rebuilt. A `0` means reuse. Only target steps between the first and last streamed tokens count, excluding prompt processing, draft graphs and hidden-state injection. With 320 tokens per answer, the number of steps plus the accepted tokens must equal 319.

The [report](../../native/src/graphs.cpp) checks those identities and compares the verification paths, proposal counts and elapsed time. The `same` flags compare answer digests with the original four-token run. The two-token runs took a different path and returned different output. These fixed-length streams measure speed. They do not establish equal quality between those two policies.

## Reproduce

Use the [Vulkan prerequisites](../../docs/BUILD.md) and [MiniMax weights](../../models/minimax-m31-flash/). On A, build the HTTP coordinator in a separate directory. Keep both RPC workers at the normal MiniMax revision.

~~~bash
native/build/prepare --out work/mx-graphs llama-minimax
git -C work/mx-graphs/llama-minimax apply --check "$PWD/experiments/minimax-graphs/graphs.patch"
git -C work/mx-graphs/llama-minimax apply "$PWD/experiments/minimax-graphs/graphs.patch"
SRC_DIR="$PWD/work/mx-graphs" BUILD_DIR="$PWD/build/mx-graphs" bash tools/build.sh llama-minimax
~~~

Follow the [RPC setup](../../docs/RUN.md) and set `MODEL=minimax-m31-flash`. Supply the same local `pair` arguments. Run each mode in a fresh process. To reproduce the comparison, start with `per-width`, then use `shared`. Both commands enable timing instrumentation. Keep the server logs private.

~~~bash
native/build/launch "$MODEL" http "${pair[@]}" --build "$PWD/build/mx-graphs" \
    --minimax-graphs per-width --run
~~~

Use the first ten measurements after warm-up from the normal speed suite. Run the analysis command from the repository root to reproduce the published statistics.

~~~bash
native/build/bench --model "$MODEL" --family minimax --suite speed --budget 0 \
    --out "$ROOT/mx-per-width.jsonl"
native/build/report minimax-graphs
~~~

The launcher sets `--spec-draft-n-max 4 --spec-draft-p-min 0.45`. Both modes set `GGML_MS_TIME118=1`. Only the per-width mode sets `GGML_MS_BANK126=1` and `GGML_MS_WIDTH167=1`. To return to the standard two-proposal preset, omit the alternate build and the graph flag. For a separate fixed-width sweep use `--minimax-dspark-width N` on the normal HTTP coordinator.

This experiment assumes a single active request and this specific model. Additional scheduler state uses extra memory. Do not mix the patched and stock coordinator libraries in one process.
