# GLM · repeated output and tool calls

**[Русский](README.ru.md) · [Home](../../README.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md) · [C++ & HIP](../../PATCHES.md)**

[Observed behavior](#observed-behavior) · [What the checks mean](#what-the-checks-mean) · [Reproduce](#reproduce)

[C++](diagnostics.hpp) · [CLI](../../native/cli/loop-probe.cpp)

The client runs bounded exercises with verifiable answers. It can only read synthetic meter values held in memory. It stops after five responses at most. A correct answer must have the expected final text and exactly one valid call for each requested value.

<picture>
  <source media="(max-width: 600px)" srcset="../../assets/glm-outcomes-small-v7e1decad9d08.svg">
  <img alt="GLM outcomes per exercise. Correct responses, repetition, empty completions at the limit and invalid calls." src="../../assets/glm-outcomes-v6c19aefd31df.svg" width="100%">
</picture>

The chart follows the order of exercises in each suite. Repetition means at least one repeated tool call pattern, text span or reasoning span. The counts at right are per exercise. Grey marks the absence of that signal. [C++ chart](chart.hpp).

Dialogue uses the `loops` suite. History uses `loopcarry`. Short test uses `loopmini`. The chart selects available reference runs with seed 703. For GLM-5.4 these use Q8 KV, 32,768 tokens of context and no draft model. Compare only the same suite. Full tables follow.

Where the API settings were also tested, arrows compare the reference with that same configuration on the indicated checkpoint. Time sums client wall time over all exercises and tool turns, including failures. Loading and the warm-up are excluded. “Lost” counts previously correct exercises that failed in the second run. The two checkpoints share the same settings for these rows. The [measured configuration](../../models/glm54-pair/) identifies the checkpoint used for the API chart.

## Observed behavior

The counts below refer to exercises, including failures. A single exercise can trigger several columns. The initial warmup is excluded. Treat small differences as observations on these inputs. Sampling can change the next answer.

The Source code series (`loopcode`) checks a whole 78-line C++ header, a 32-function Python edit within 18 files, and a tool argument obtained from that bundle. The client compares text after trimming outer whitespace. It never runs generated code. Each response can use up to 3,072 tokens.

### GLM-5.4 · Compact IQ1M · loopcode · 703 · base · d0 · 32768

[Tasks](loopcode.txt) · [Measurements](results/compact-q8-32768-base-d0-b128-c0-loopcode-703.json) · KV q8 · 32768 · base · --glm54-tiles off · --glm54-exchange default · DFlash2 0 · ubatch 128 · RAM 0 MiB

| Mode | Passed | Responses | Tool repeated | Reasoning repeated | Text repeated | Empty at limit | Bad call |
| :-- | --: | --: | --: | --: | --: | --: | --: |
| G | 3/3 | 4 | 0 | 0 | 0 | 0 | 0 |
| S | 1/1 | 1 | 0 | 0 | 0 | 0 | 0 |
| O | 1/1 | 2 | 0 | 0 | 0 | 0 | 0 |
| L | 1/1 | 1 | 0 | 0 | 0 | 0 | 0 |

6/6 passed. 2 tool calls. The longest input contained 7793 tokens. A repetition signal occurred in 0 exercises.

### GLM-5.4 · Compact IQ1M · loopmini · 703 · base · d0 · 32768

[Tasks](loopmini.txt) · [Measurements](results/compact-q8-32768-base-d0-b128-c0-loopmini-703.json) · KV q8 · 32768 · base · --glm54-tiles off · --glm54-exchange default · DFlash2 0 · ubatch 128 · RAM 0 MiB

| Mode | Passed | Responses | Tool repeated | Reasoning repeated | Text repeated | Empty at limit | Bad call |
| :-- | --: | --: | --: | --: | --: | --: | --: |
| G | 2/3 | 5 | 0 | 0 | 0 | 0 | 0 |
| L | 1/1 | 2 | 0 | 0 | 0 | 0 | 0 |
| O | 1/1 | 2 | 0 | 0 | 0 | 0 | 0 |

### GLM-5.4 · Compact IQ1M · loopcode · 703 · duorange1frames · d3 · 32768

[Tasks](loopcode.txt) · [Measurements](results/compact-q8-32768-duorange1frames-d3-b2048-c0-loopcode-703.json) · KV q8 · 32768 · range · --glm54-upload paired · --glm54-tiles off · --glm54-exchange frames · DFlash2 3 · ubatch 2048 · RAM 0 MiB

| Mode | Passed | Responses | Tool repeated | Reasoning repeated | Text repeated | Empty at limit | Bad call |
| :-- | --: | --: | --: | --: | --: | --: | --: |
| G | 3/3 | 4 | 0 | 0 | 0 | 0 | 0 |
| S | 1/1 | 1 | 0 | 0 | 0 | 0 | 0 |
| O | 1/1 | 2 | 0 | 0 | 0 | 0 | 0 |
| L | 1/1 | 1 | 0 | 0 | 0 | 0 | 0 |

6/6 passed. 2 tool calls. The longest input contained 7781 tokens. A repetition signal occurred in 0 exercises.

### GLM-5.3 Flash · AJ-IQ2_XXS · loopcarry · 703

[Tasks](loopcarry.txt) · [Measurements](results/flash53-pair-loopcarry-703.json)

| Mode | Passed | Responses | Tool repeated | Reasoning repeated | Text repeated | Empty at limit | Bad call |
| :-- | --: | --: | --: | --: | --: | --: | --: |
| C | 6/6 | 9 | 0 | 0 | 0 | 0 | 0 |
| A | 3/3 | 6 | 0 | 0 | 0 | 0 | 0 |
| B | 3/3 | 3 | 0 | 0 | 0 | 0 | 0 |

Detailed outcome and number of output tokens across all turns.

| Effort and task | No notes | Normal notes | Repetitive notes |
| :-- | :-- | :-- | :-- |
| C · math | OK · 222 | OK · 194 | OK · 489 |
| C · pair | OK · 167 | OK · 95 | OK · 117 |
| A · pair | OK · 47 | OK · 109 | OK · 62 |
| B · math | OK · 167 | OK · 215 | OK · 327 |

### GLM-5.3 Flash · AJ-IQ2_XXS · loopcode · 703

[Tasks](loopcode.txt) · [Measurements](results/flash53-pair-loopcode-703.json)

| Mode | Passed | Responses | Tool repeated | Reasoning repeated | Text repeated | Empty at limit | Bad call |
| :-- | --: | --: | --: | --: | --: | --: | --: |
| G | 3/3 | 4 | 0 | 0 | 0 | 0 | 0 |
| S | 1/1 | 1 | 0 | 0 | 0 | 0 | 0 |
| O | 1/1 | 2 | 0 | 0 | 0 | 0 | 0 |
| L | 0/1 | 1 | 0 | 0 | 0 | 0 | 0 |

5/6 passed. 2 tool calls. The longest input contained 7798 tokens. A repetition signal occurred in 0 exercises. Failed cases include `L_segment`.

### GLM-5.3 Flash · AJ-IQ2_XXS · loops · 703

[Tasks](loops.txt) · [Measurements](results/flash53-pair-loops-703.json)

| Mode | Passed | Responses | Tool repeated | Reasoning repeated | Text repeated | Empty at limit | Bad call |
| :-- | --: | --: | --: | --: | --: | --: | --: |
| G | 4/5 | 8 | 0 | 0 | 0 | 0 | 0 |
| S | 2/3 | 5 | 0 | 0 | 0 | 0 | 0 |
| H | 1/2 | 3 | 0 | 0 | 0 | 0 | 0 |
| O | 3/4 | 7 | 0 | 0 | 0 | 0 | 0 |
| L | 2/3 | 5 | 0 | 0 | 0 | 0 | 0 |
| M | 1/2 | 3 | 0 | 0 | 0 | 0 | 0 |
| X | 2/2 | 4 | 0 | 0 | 0 | 0 | 0 |

15/21 passed. 19 tool calls. The longest input contained 9197 tokens. A repetition signal occurred in 0 exercises. Failed cases include `G_math`, `S_math`, `H_math`, `O_math`, `L_math`, `M_math`.

### GLM-5.4 · LoopAware IQ2 · loopcarry · 703 · base · d0 · 32768

[Tasks](loopcarry.txt) · [Measurements](results/loopiq2-q8-32768-base-d0-b128-c0-loopcarry-703.json) · KV q8 · 32768 · base · --glm54-tiles off · --glm54-exchange default · DFlash2 0 · ubatch 128 · RAM 0 MiB

| Mode | Passed | Responses | Tool repeated | Reasoning repeated | Text repeated | Empty at limit | Bad call |
| :-- | --: | --: | --: | --: | --: | --: | --: |
| C | 6/6 | 9 | 0 | 0 | 0 | 0 | 0 |
| A | 3/3 | 6 | 0 | 0 | 0 | 0 | 0 |
| B | 3/3 | 3 | 0 | 0 | 0 | 0 | 0 |

Detailed outcome and number of output tokens across all turns.

| Effort and task | No notes | Normal notes | Repetitive notes |
| :-- | :-- | :-- | :-- |
| C · math | OK · 210 | OK · 413 | OK · 289 |
| C · pair | OK · 67 | OK · 71 | OK · 113 |
| A · pair | OK · 33 | OK · 74 | OK · 80 |
| B · math | OK · 300 | OK · 145 | OK · 136 |

### GLM-5.4 · LoopAware IQ2 · loopcode · 703 · base · d0 · 32768

[Tasks](loopcode.txt) · [Measurements](results/loopiq2-q8-32768-base-d0-b128-c0-loopcode-703.json) · KV q8 · 32768 · base · --glm54-tiles off · --glm54-exchange default · DFlash2 0 · ubatch 128 · RAM 0 MiB

| Mode | Passed | Responses | Tool repeated | Reasoning repeated | Text repeated | Empty at limit | Bad call |
| :-- | --: | --: | --: | --: | --: | --: | --: |
| G | 3/3 | 4 | 0 | 0 | 0 | 0 | 0 |
| S | 1/1 | 1 | 0 | 0 | 0 | 0 | 0 |
| O | 1/1 | 2 | 0 | 0 | 0 | 0 | 0 |
| L | 1/1 | 1 | 0 | 0 | 0 | 0 | 0 |

6/6 passed. 2 tool calls. The longest input contained 7760 tokens. A repetition signal occurred in 0 exercises.

### GLM-5.4 · LoopAware IQ2 · loopmini · 703 · base · d0 · 32768

[Tasks](loopmini.txt) · [Measurements](results/loopiq2-q8-32768-base-d0-b128-c0-loopmini-703.json) · KV q8 · 32768 · base · --glm54-tiles off · --glm54-exchange default · DFlash2 0 · ubatch 128 · RAM 0 MiB

| Mode | Passed | Responses | Tool repeated | Reasoning repeated | Text repeated | Empty at limit | Bad call |
| :-- | --: | --: | --: | --: | --: | --: | --: |
| G | 2/3 | 5 | 0 | 0 | 0 | 0 | 0 |
| L | 1/1 | 2 | 0 | 0 | 0 | 0 | 0 |
| O | 1/1 | 2 | 0 | 0 | 0 | 0 | 0 |

### GLM-5.4 · LoopAware IQ2 · loops · 703 · base · d0 · 32768

[Tasks](loops.txt) · [Measurements](results/loopiq2-q8-32768-base-d0-b128-c0-loops-703.json) · KV q8 · 32768 · base · --glm54-tiles off · --glm54-exchange default · DFlash2 0 · ubatch 128 · RAM 0 MiB

| Mode | Passed | Responses | Tool repeated | Reasoning repeated | Text repeated | Empty at limit | Bad call |
| :-- | --: | --: | --: | --: | --: | --: | --: |
| G | 4/5 | 8 | 0 | 0 | 0 | 0 | 0 |
| S | 2/3 | 5 | 0 | 0 | 0 | 0 | 0 |
| H | 2/2 | 3 | 0 | 0 | 0 | 0 | 0 |
| O | 3/4 | 7 | 0 | 0 | 0 | 0 | 0 |
| L | 3/3 | 5 | 0 | 0 | 0 | 0 | 0 |
| M | 2/2 | 3 | 0 | 0 | 0 | 0 | 0 |
| X | 2/2 | 4 | 0 | 0 | 0 | 0 | 0 |

18/21 passed. 19 tool calls. The longest input contained 9179 tokens. A repetition signal occurred in 0 exercises. Failed cases include `G_math`, `S_math`, `O_math`.

### GLM-5.4 · LoopAware IQ2 · loopcode · 703 · duorange1frames · d3 · 32768

[Tasks](loopcode.txt) · [Measurements](results/loopiq2-q8-32768-duorange1frames-d3-b2048-c0-loopcode-703.json) · KV q8 · 32768 · range · --glm54-upload paired · --glm54-tiles off · --glm54-exchange frames · DFlash2 3 · ubatch 2048 · RAM 0 MiB

| Mode | Passed | Responses | Tool repeated | Reasoning repeated | Text repeated | Empty at limit | Bad call |
| :-- | --: | --: | --: | --: | --: | --: | --: |
| G | 3/3 | 4 | 0 | 0 | 0 | 0 | 0 |
| S | 1/1 | 1 | 0 | 0 | 0 | 0 | 0 |
| O | 1/1 | 2 | 0 | 0 | 0 | 0 | 0 |
| L | 1/1 | 1 | 0 | 0 | 0 | 0 | 0 |

6/6 passed. 2 tool calls. The longest input contained 7759 tokens. A repetition signal occurred in 0 exercises.

### GLM-5.4 · LoopAware IQ2 · loopcarry · 703 · duorange1framesedit · d3 · 32768

[Tasks](loopcarry.txt) · [Measurements](results/loopiq2-q8-32768-duorange1framesedit-d3-b2048-c0-loopcarry-703.json) · KV q8 · 32768 · range · --glm54-upload paired · --glm54-tiles off · --glm54-exchange frames · [--glm54-edit sampled](../verified-edits/) · DFlash2 3 · ubatch 2048 · RAM 0 MiB

| Mode | Passed | Responses | Tool repeated | Reasoning repeated | Text repeated | Empty at limit | Bad call |
| :-- | --: | --: | --: | --: | --: | --: | --: |
| C | 6/6 | 9 | 0 | 0 | 0 | 0 | 0 |
| A | 3/3 | 6 | 0 | 0 | 0 | 0 | 0 |
| B | 3/3 | 3 | 0 | 0 | 0 | 0 | 0 |

Detailed outcome and number of output tokens across all turns.

| Effort and task | No notes | Normal notes | Repetitive notes |
| :-- | :-- | :-- | :-- |
| C · math | OK · 264 | OK · 263 | OK · 235 |
| C · pair | OK · 67 | OK · 230 | OK · 97 |
| A · pair | OK · 33 | OK · 80 | OK · 42 |
| B · math | OK · 122 | OK · 149 | OK · 130 |

### GLM-5.4 · LoopAware IQ2 · loopcode · 703 · duorange1framesedit · d3 · 32768

[Tasks](loopcode.txt) · [Measurements](results/loopiq2-q8-32768-duorange1framesedit-d3-b2048-c0-loopcode-703.json) · KV q8 · 32768 · range · --glm54-upload paired · --glm54-tiles off · --glm54-exchange frames · [--glm54-edit sampled](../verified-edits/) · DFlash2 3 · ubatch 2048 · RAM 0 MiB

| Mode | Passed | Responses | Tool repeated | Reasoning repeated | Text repeated | Empty at limit | Bad call |
| :-- | --: | --: | --: | --: | --: | --: | --: |
| G | 3/3 | 4 | 0 | 0 | 0 | 0 | 0 |
| S | 1/1 | 1 | 0 | 0 | 0 | 0 | 0 |
| O | 1/1 | 2 | 0 | 0 | 0 | 0 | 0 |
| L | 1/1 | 1 | 0 | 0 | 0 | 0 | 0 |

6/6 passed. 2 tool calls. The longest input contained 7749 tokens. A repetition signal occurred in 0 exercises.

### GLM-5.4 · LoopAware IQ2 · loops · 703 · duorange1framesedit · d3 · 32768

[Tasks](loops.txt) · [Measurements](results/loopiq2-q8-32768-duorange1framesedit-d3-b2048-c0-loops-703.json) · KV q8 · 32768 · range · --glm54-upload paired · --glm54-tiles off · --glm54-exchange frames · [--glm54-edit sampled](../verified-edits/) · DFlash2 3 · ubatch 2048 · RAM 0 MiB

| Mode | Passed | Responses | Tool repeated | Reasoning repeated | Text repeated | Empty at limit | Bad call |
| :-- | --: | --: | --: | --: | --: | --: | --: |
| G | 4/5 | 8 | 0 | 0 | 0 | 0 | 0 |
| S | 2/3 | 5 | 0 | 0 | 0 | 0 | 0 |
| H | 1/2 | 3 | 0 | 0 | 0 | 0 | 0 |
| O | 4/4 | 7 | 0 | 0 | 0 | 0 | 0 |
| L | 3/3 | 5 | 0 | 0 | 0 | 0 | 0 |
| M | 2/2 | 3 | 0 | 0 | 0 | 0 | 0 |
| X | 2/2 | 4 | 0 | 0 | 0 | 0 | 0 |

18/21 passed. 19 tool calls. The longest input contained 9176 tokens. A repetition signal occurred in 0 exercises. Failed cases include `G_math`, `S_math`, `H_math`.

## What the checks mean

A repeated tool means three or more accepted requests for the **same meter** in one exercise. A second call already breaks the exact-once condition. A wrong tool or malformed arguments fail separately. A length stop without visible text or calls counts as empty at the limit.

For text and reasoning, the client collapses whitespace and scans for an adjacent repeating pattern of 1–512 UTF-8 bytes covering at least four copies and 192 bytes in one turn. This mechanical test can flag a valid repeated structure or miss a paraphrased loop. Only sizes, hashes, timing and verdicts are stored.

G uses temperature zero and a zero reasoning budget. S requests 0.8 with a fixed seed and the same budget. H requests high reasoning and 0.8. O sends the default thinking flag set to false. L, M and X send low, medium and high. O, L, M and X leave temperature and seed to the server. These are HTTP tests with their own limits and automatic tool selection. The server and chat template decide which flags take effect.

A, B and C request low, high and max reasoning with temperature 1, top-p 0.95, top-k 0 and min-p 0. For the history check, all eight earlier exchanges have the same visible text. Only the prior reasoning fields differ. The repetitive notes are a synthetic stress test.

## Reproduce

Build the [native tools](../../docs/BUILD.md) and start the corresponding local server. Run one suite per fresh start, substituting its name and seed from the table. The first request warms the server. Compare correctness and stop signals across independent trials.

~~~bash
PORT=8080
native/build/loop-probe --series "$PORT" glm-pair glm 703 loops > glm-new.json
native/build/loop-probe --report glm-new.json
native/build/loop-probe --compare experiments/decoding-loops/results/flash53-pair-loops-703.json glm-new.json
native/build/loop-probe --series "$PORT" glm-pair glm 703 loopcode > glm-code.json
native/build/loop-probe --compare experiments/decoding-loops/results/flash53-pair-loopcode-703.json glm-code.json
PORT=8080
native/build/loop-probe --series "$PORT" glm54-pair glm54 703 loops > glm54-new.json
native/build/loop-probe --report glm54-new.json
native/build/loop-probe --compare experiments/decoding-loops/results/loopiq2-q8-32768-base-d0-b128-c0-loops-703.json glm54-new.json
native/build/loop-probe --series "$PORT" glm54-pair glm54 703 loopcode > glm54-code.json
native/build/loop-probe --compare experiments/decoding-loops/results/compact-q8-32768-base-d0-b128-c0-loopcode-703.json glm54-code.json
~~~

The report recalculates the first request hash for each exercise, verifies turn counts, repetition spans and timing totals, then groups the recorded grades. It cannot independently regrade hidden content from a digest.

In `--compare`, A is the first file and B is the second. Both must have the same model alias, suite, seed, first request hash and initial prompt token count for each exercise. Check the weights and server settings separately. Later tool turns depend on previous responses. Each exercise counts once per signal. `any_repeat` combines tool, reasoning and text repeats. `only_a` and `only_b` list the exercises with the signal on one side. `resolved_to_pass` lists exercises where a repeat vanished and B passed. `resolved_to_failure` lists those that still failed. See `valid.only_a` for newly lost answers and `empty_limit.only_b` for new empty completions at the token limit.
