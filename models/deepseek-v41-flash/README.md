# DeepSeek V4.1 Flash 1214 · UD-Q2_K_XL

[All models](../../README.md) · [Weight manifest](weights.json) · [Gufo changes](../../engines/gufo/engine.patch)

**Preparation only.** No inference speed or single-system gain has been measured for this checkpoint yet. The Gufo build includes the DeepSeek extension. This does not establish that the full checkpoint fits.

The [manifest](weights.json) lists seven target shards, the DSpark draft and the optional vision projection. Model and draft have different upstream publishers. Keep their source revisions separate.

The first required checks are matching weights on both machines, a successful load with memory headroom, visible output and short exact-match checks. A row in the main chart also requires a complete fixed-length speed series.
