# What the live router checks on each token

**[Home](../../README.md) · [Native tools](../README.md) · [Setup](../../docs/README.md) · [Models](../../MODELS.md) · [C++ & HIP](../../PATCHES.md) · [Experiments](../../LAB.md)**

[Language timings](../../experiments/stream-languages/) · [C++ scanner](src/sse.cpp) · [Observer](../src/events.cpp) · [Test CLI](../cli/events.cpp)

The C++ observer tracks timing and output markers for a local router. The CLI is a small, independent harness. It copies stdin to stdout and prints only flags and an optional server rate on stderr.

C++ looks for LF, carries partial lines across reads, accepts CRLF and recognizes the terminal marker. The observer detects the first nonempty text, reasoning or tool delta. After that it can skip parsing lines without timing fields. The observer never rebuilds chunks. It ignores lines longer than 65,536 bytes for metrics. Bytes still reach the output. This targets one JSON object per SSE data line, as emitted by the tested servers.

```bash
cmake -S native -B native/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build native/build --parallel 4
ctest --test-dir native/build --output-on-failure
printf 'data: {"choices":[{"delta":{"content":"hi"}}]}\r\n\r\ndata: [DONE]\n\n' > sample.sse
native/build/events < sample.sse > copy.sse
cmp sample.sse copy.sse
```

The tests split a frame at every byte boundary and include long lines, terminal text inside JSON and tool calls. The [four-model comparison](../../experiments/stream-languages/) measures independent implementations. It does not time the cost of the full HTTP server or claim a GPU speedup.
