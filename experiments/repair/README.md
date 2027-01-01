# Which reasoning budget finishes the patch?

**[Home](../../README.md) · [Experiments](../../LAB.md) · [Results](../../RESULTS.md) · [C++ & HIP](../../PATCHES.md)**

[DeepSeek 1214](../../models/deepseek-v41-flash/) · [Cases and hidden checks](cases.json) · [Grader](grade.mjs) · [Results](results.json) · [Client](run.mjs)

Eight small JavaScript repairs on the two-system UD-Q2_K_XL build. Each prompt supplied a contract and one broken function. The model never saw the tests. The original functions passed 14 of 49 assertions. The reference replacements passed 49.

![Solved cases and output limits](../../assets/repair.svg)

| Setting | Output cap | Fully solved | Assertions | Cut short | Generated tokens | Total time |
| :-- | --: | --: | --: | --: | --: | --: |
| Off | 3,072 | **7/8** | **48/49** | 0 | 2,654 | **46.91 s** |
| Low | 3,072 | **7/8** | **48/49** | 0 | 12,806 | 311.83 s |
| Max | 3,072 | 3/8 | 16/49 | 5 | 20,025 | 518.64 s |
| Max | 8,192 | 5/8 | 30/49 | 3 | 37,328 | 943.34 s |

**Off was the quickest way to get a working patch on this set.** Low fixed the CSV edge case and missed an LRU replacement case. The same score hides a different failure. The three remaining Max tasks each consumed another 16,384 tokens without returning code, 49,152 tokens in total. This last round only retried unfinished tasks. A transport interruption during one retry is excluded from these numbers. The complete retry is included.

| Function | Off 3K | Low 3K | Max 3K | Max 8K |
| :-- | --: | --: | --: | --: |
| ranges | 5/5 | 5/5 | 5/5 | 5/5 |
| ttl | 5/5 | 4/5 | cap | cap |
| stream | 5/5 | 5/5 | cap | cap |
| versions | 5/5 | 5/5 | 5/5 | 5/5 |
| scheduler | 6/6 | 6/6 | cap | 6/6 |
| csv | 7/8 | 8/8 | cap | 8/8 |
| pointer | 9/9 | 9/9 | cap | cap |
| grid | 6/6 | 6/6 | 6/6 | 6/6 |

**Cap** means the server reported the token limit before returning a patch. Reasoning counts toward the limit. The totals cover one sequential pass of warm, non-streaming requests at temperature zero. This is a local repair test with no repository, search, tools or access to cloud models. It cannot rank hosted agents.

## Reproduce

Use Node.js 24 and the checked-in lockfile. The tests use QuickJS in WebAssembly. There is no host module loader, filesystem or network in the guest. The grader gives each assertion a fresh VM with a 12 MiB heap, a 256 KiB stack and a 120 ms interruption deadline. It compares both the result and the input after the call. A full function inside one Markdown fence is accepted.

```bash
cd experiments/repair
npm ci --ignore-scripts --no-audit --no-fund
npm test
node report.mjs
```

With the [two ranks running](../../models/deepseek-v41-flash/#run-it), run these one at a time.

```bash
node run.mjs off 3072
node run.mjs low 3072
node run.mjs max 3072
node run.mjs max 8192
for task in ttl stream pointer
do
  node run.mjs max 16384 19561 deepseek-v41-flash "$task"
done
```

The client only connects to loopback. Pass a local port and model ID after the cap to use a router. The recorded series used an OpenAI-compatible local router with the same model on both hosts. Replays print counts, durations and failed assertion indexes. Prompts are synthetic. Model answers and reasoning text are omitted. End-to-end times include the local HTTP client and router.
