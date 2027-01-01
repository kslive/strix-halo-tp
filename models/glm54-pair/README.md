# GLM-5.4 · tensor parallel inference on two Radeon 8060S GPUs

**[Русский](README.ru.md) · [Home](../../README.md) · [Models](../../MODELS.md) · [Archive](../../ARCHIVE.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md)**

[API measurement on two GPUs](#api-measurement-on-two-gpus) · [Memory on each station](#memory-on-each-station) · [Build the pair](#build-the-pair) · [Target and optional draft on A](#target-and-optional-draft-on-a) · [Start one session](#start-one-session)

**Archived configuration.** See the [earlier measurements and limits](../../ARCHIVE.md).

[C++](../../engines/llama-glm/engine.patch) · [Vulkan + RPC](../../engines/llama-glm-gpu/engine.patch) · [SHA-256](../../engines/lock.json)

## API measurement on two GPUs

<!-- profile -->
**10.31 tok/s median** · 2758 ms to first token · 33.69 s to token 320

LoopAware IQ2 · 32K · [20 answers of 320 tokens](measurements.json), each timed separately.

Graded responses · 13/24 direct, 22/24 with reasoning requested, 4/4 smoke checks.

To repeat this measurement, use these options with the commands below.

Build the [sampled patch](../../experiments/verified-edits/) on A before starting the HTTP server.

```bash
SET=loop-iq2
DRAFT=3
# All roles
wire=(--glm54-wire default --glm54-tiles off --glm54-exchange frames)
# HTTP server only
serve=(--glm54-mode range --glm54-context 32768 --glm54-kv q8_0
       --glm54-ubatch 2048 --glm54-cache 0 --glm54-upload paired
       --glm54-edit sampled --build "$PWD/build-sampled")
```
<!-- /profile -->

**One set of files on host A.** The coordinator streams the target shards into two GPU allocations. B runs the second RPC process and needs no copy of either checkpoint. The two quantizations below are separate experiments. Choose one per launch.

| Target | Selector | Files | Disk size |
| :-- | :-- | --: | --: |
| [Compact IQ1M](weights.json) | `iq1-m` | 19 | 162.51 GiB |
| [LoopAware IQ2](loop-iq2.json) | `loop-iq2` | 19 | 199.87 GiB |

[Published checkpoints](https://huggingface.co/shardiolabs/GLM-5.4-GGUF) at revision `f454de29e89d`. LoopAware changes the precision used for some repeated layers. Its name alone says nothing about repetitions in the output. The disk sizes exclude the optional draft, GPU buffers, context and runtime allocations.

<!-- measurements54 -->

## Memory on each station

<!-- allocations -->
| Run | Model | Window | Files on A, GiB | GPU 0 / 1, GiB | Available A / B, GiB | Ready, s | Host swap out A / B, pages |
|:--|:--|--:|--:|--:|--:|--:|--:|
| loopmini | Compact IQ1M | 32768 | 162.51 | 83.69 / 83.69 | 36.63 / 36.71 | 175.6 | 0 / 0 |
| loopmini | LoopAware IQ2 | 32768 | 199.87 | 102.65 / 102.65 | 17.56 / 17.59 | 210.5 | 4 / 0 |
| API | LoopAware IQ2 | 32768 | 200.93 | 107.79 / 104.36 | 11.89 / 15.52 | 136.3 | 0 / 0 |
<!-- /allocations -->

[Parallel upload measurements and control build](../../experiments/paired-upload/)

Each row comes from a fresh server process. The initial `loopmini` probes use the baseline engine, a 32K window, Q8_0 KV, microbatch 128 and no draft. The API row uses the serving settings above. Readiness is a single startup observation sensitive to the file cache.

**GPU 0 / 1** shows the increase in Linux `mem_info_gtt_used` from before launch until the server was ready. Available memory is the lower of two `MemAvailable` samples, at readiness and after the requests. Both counters draw on the same physical RAM. Adding them would double count shared memory. File sizes include the optional draft only when enabled. One GiB equals 2³⁰ bytes.

The last column counts 4 KiB pages swapped out across each entire host during startup. When this includes activity outside the model, we check the peak swap usage of every model service cgroup after loading. We require zero bytes in those groups and no host swap-out while answering. Each of these startup observations is a single run.

[Per-rank counters in bytes](hardware.json) · [C++ validation](allocations.hpp)

## Build the pair

Run the [native build](../../docs/BUILD.md#build-the-local-tools) first on each Linux host. The server and Vulkan modules come from two pinned llama.cpp commits. The script copies only the RPC and Vulkan modules to the server directory, checks library dependencies and runs the KV tests. Keep each revision’s core libraries in its own directory.

~~~bash
# A
native/build/prepare llama-glm llama-glm-gpu
bash tools/build.sh llama-glm

# B
native/build/prepare llama-glm-gpu
bash tools/build.sh llama-glm-gpu
~~~

## Target and optional draft on A

Use a private data directory outside the checkout. The first command prints downloads pinned to exact commits. Review and run the printed commands, then run `verify` to read each file and check the SHA-256 digests. The same selection must be used for planning, verification and HTTP startup.

~~~bash
export ROOT="$HOME/strix-data"
umask 077
mkdir -p "$ROOT/conf" "$ROOT/derived"
choice=(--glm54-set "$SET" --glm54-draft "$DRAFT")
native/build/weights plan glm54-pair "$ROOT" "${choice[@]}"
# Run the listed downloads on A before continuing.
native/build/weights verify glm54-pair "$ROOT" "${choice[@]}"
if (( DRAFT > 0 )); then
  native/build/bind-draft "$ROOT/large/glm54-draft/GLM-5.4-DFlash2-Q4_K_M.gguf" \
    "$ROOT/derived/glm54-dflash2.gguf"
fi
~~~

`DRAFT=0` runs the target alone. Widths 1 to 7 add [DFlash2 Q4_K_M](dflash2.json). The [C++ conversion](../../native/cli/bind-draft.cpp) creates a separate copy of the exact 1,132,707,904-byte draft from [V3sr](https://huggingface.co/V3sr/GLM-5.4-DFlash2-chonk-GGUF). It shifts five metadata indices by one for the engine’s layer numbering, checks both digests and verifies that every other byte is unchanged.

## Start one session

Follow the [link and certificate instructions](../../docs/RUN.md#2c-qwen-397b-and-minimax) on both hosts. Reuse only the connection setup there. Define `ROOT`, `RAIL`, `NIC`, `LOCAL` and `PEER` in each terminal, reversing the IPv6 addresses on B. The launch command prints a preview until you add `--run`. Keep the first two processes running. Send requests to `http://127.0.0.1:8080/v1/chat/completions` on A with model `glm54-pair`.

~~~bash
# Both hosts, in each terminal
pair=(--root "$ROOT" --rail "$RAIL" --nic "$NIC" --local "$LOCAL" --peer "$PEER" "${wire[@]}")
# B
native/build/launch glm54-pair rpc1 "${pair[@]}" --run
# A, terminal 1
native/build/launch glm54-pair rpc0 "${pair[@]}" --run
# A, terminal 2 with the same choice array as above
native/build/launch glm54-pair http "${pair[@]}" "${choice[@]}" \
  "${serve[@]}" --run
~~~

For a smaller startup check set `--glm54-context 8192`. The launcher rejects settings outside a conservative memory estimate for this pair. Actual free UMA on both hosts matters. The [smaller network test](../../experiments/loop-history/) supports Q8_0 and F16 for these checks. Q4_0 exceeded its CPU comparison tolerance even in the control. Use a single wire setting across all three processes. `--glm54-wire f32` forces the diagnostic transport path.

Set `--glm54-tiles routed` in the shared array on both machines to enable the [Vulkan selector](../../experiments/expert-tiles/route_tiles.hpp) in the two RPC processes. It chooses a workgroup tile for eligible sparse expert multiplications during prompt ingestion. Use `--glm54-tiles wide` for a 64 × 16 workgroup. The original pipeline uses `--glm54-tiles off`, the default. The 1,024 and 2,048 token microbatches require tiles off, at most 32,768 context tokens, Q8_0 KV and a zero RAM prompt cache.

The shared `wire` array must match on both hosts. With the default BF16 link, `--glm54-exchange default` keeps the original ordering. The [transport experiment](../../experiments/expert-tiles/) compares `chunk` and `frames` on large contiguous reductions. The separate `verify` mode sends a second reference payload on the same connection. Restart all processes to change the exchange method.

Both upload modes read ahead into whole tensors. The HTTP process sends each GPU its own slice. Use `--glm54-upload serial` for consecutive uploads or `--glm54-upload paired` to submit eligible splits concurrently. Small or unsupported tensors stay on the original transfer path. Upload settings change startup time only.

After the server becomes ready, use a separate shell on A to run the same 72 requests. Use a fresh output file on each run.

~~~bash
native/build/bench --model glm54-pair --family glm --port 8080 --suite api --out glm54-api.jsonl
~~~

| HTTP option | Work done for each eligible layer |
| :-- | :-- |
| `--glm54-mode base` | Paired execution without the three graph optimizations |
| `--glm54-mode mask` | Reuse matching attention masks |
| `--glm54-mode join` | Also reuse the history buffer when adding the active window |
| `--glm54-mode range` | Also bypass the ranking when the mask already selects all rows |

[Verified code edits in C++](../../experiments/verified-edits/README.md)

[Generating structured records](../../experiments/record-drafts/README.md)

### Optional stability check on Radeon

[Masked KV patch and GLM-5.4 repeatability test](../../experiments/hidden-kv/)
