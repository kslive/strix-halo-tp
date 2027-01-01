# Measuring two systems during one response stream

**[Home](../README.md) · [Setup](../docs/README.md) · [Models](../MODELS.md) · [C++ & HIP](../PATCHES.md) · [Experiments](../LAB.md)**

[Benchmark client](../native/src/stream.cpp) · [Paired analysis](../native/src/paired.cpp) · [GLM example](../experiments/glm-q6/)

## What is in the readings?

Each `sensors` array contains two independent summaries in rank order, A and B. These are observations on a pair of 128 GB systems with synchronized clocks. These tests kept the existing firmware settings. The stations operated at different power levels. Use within-machine comparisons when estimating an effect.

- **Interval.** The 20 timed requests after warm-up yield 6,400 generated tokens. `seconds` includes the first-token wait for every request. It differs from the denominator for pooled decode, which measures 319 inter-token gaps per answer.
- **Power.** We sampled the AMD GPU driver’s hwmon `power1_average` in µW approximately four times per second per node. `mean_watts` is the sample mean on that node. The figures exclude any energy the sensor does not cover. Measuring total mains consumption would require an external power meter.
- **Thermals.** The graphics reading comes from `amdgpu`’s `gpu_metrics` on these machines. The CPU reading is the `k10temp` Tctl sensor. They have separate peaks. The GPU clock is the median across the interval. These are sampled values, with no inference about temperature limits or events between readings.
- **Memory.** `min_available_gib` uses the lowest sampled `MemAvailable` in the interval. The GPU shares memory with the CPU. The operating system's estimate includes reclaimable memory.
- **Wire.** We subtract the first RDMA hardware counters in the interval from the last. Each endpoint reports its own RX plus TX in GiB. Adding the two endpoints would count transfers twice. The small differences come from independently timed samples. `rx_lost_frames` is the increase in that counter across the monitored ports on that endpoint. Other network events are outside its scope.

## How to repeat the measurement

Keep both systems synchronized and record the time of each sample. Collect only counters on the devices carrying the run. On Linux, resolve those from the local RDMA and DRM device lists. The Ethernet control connection and the management interface are excluded from the RDMA byte count.

| Counter | Source on the test systems | Unit or conversion |
| :-- | :-- | :-- |
| Board power | GPU hwmon `power1_average` | µW ÷ 1,000,000 |
| Available memory | `/proc/meminfo`, `MemAvailable` | KiB ÷ 1,048,576 |
| Transferred bytes | RDMA port `hw_counters/rx_bytes` and `tx_bytes` | Δ bytes ÷ 2³⁰ |
| Lost frames | RDMA port `hw_counters/rx_lost_frames` | Δ frames |
| CPU Tctl | `k10temp` hwmon `temp1_input` | m°C ÷ 1,000 |
| GFX and GPU clock | `gpu_metrics` v3.0, 264 bytes | little-endian 16-bit fields at byte 4 (hundredths of a degree Celsius) and 174 (MHz) |

The two temperature readings and GPU clock were sampled at about 2 Hz. Check the metrics header before reading the binary fields. The offsets here apply to the observed 264-byte format version 3, content revision 0.

Our harness wrote one JSONL record immediately after each request. We used the final write time of the speed file as the end of the interval and subtracted the sum of the 20 measured durations. `unaccounted_s` is the residual when subtracting all 21 request durations, including warm-up, from the time between file creation and the final write. It includes client overhead and file timestamp precision. The reconstructed boundaries are approximate. Record request timestamps directly if using a buffered client.

## Calculations

For each rank, multiply mean watts by the measured interval in seconds and divide by 6,400 for joules per output token. Add the two ranks for the pair. Raw sensor values, sampling noise, the exact alignment of the intervals and other system load can all affect this estimate. Small differences deserve a repeat.

The report in each experiment validates timing, sample counts, gaps, energy arithmetic and agreement between endpoints with [the paired checker](../native/src/paired.cpp). We publish the numerical summaries without raw timestamps, process identifiers, device names, network addresses or prompt text from users.
