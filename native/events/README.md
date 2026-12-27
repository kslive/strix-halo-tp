# What the live router checks on each token

[Language timings](../../experiments/stream-languages/) · [C++ scanner](src/sse.cpp) · [Rust observer](src/lib.rs)

The two source files above are the stream observer used by the Rust router. The CLI is a small, independent harness. It copies stdin to stdout and prints only flags and an optional server rate on stderr.

C++ looks for LF, carries partial lines across reads, accepts CRLF and recognizes the terminal marker. Rust detects the first nonempty text, reasoning or tool delta. After that it can skip parsing lines without timing fields. The observer never rebuilds chunks. It ignores lines longer than 65,536 bytes for metrics. Bytes still reach the output. This targets one JSON object per SSE data line, as emitted by the tested servers.

```bash
cd native/events
cargo test --locked
cargo build --release --locked
printf 'data: {"choices":[{"delta":{"content":"hi"}}]}\r\n\r\ndata: [DONE]\n\n' > sample.sse
target/release/strix-events < sample.sse > copy.sse
cmp sample.sse copy.sse
```

The tests split a frame at every byte boundary and include long lines, terminal text inside JSON and tool calls. The [four-model comparison](../../experiments/stream-languages/) measures independent implementations. It does not time the cost of the full HTTP server or claim a GPU speedup.
