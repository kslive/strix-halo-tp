# Strix Trellis · pinned tile override

**[Home](../../README.md) · [Setup](../../docs/README.md) · [Models](../../MODELS.md) · [C++ & HIP](../../PATCHES.md) · [Experiments](../../LAB.md)**

**Archived configuration.** See the [earlier measurements and limits](../../ARCHIVE.md).

[Build with the MiniMax HIP engine](../strix/) · [Exact changes](engine.patch) · [License and NOTICE](../../LICENSES/strix-trellis/)

The [engine revision](https://github.com/hyukudan/strix-halo-engine-lab/tree/aeed68ca18aa906cbaa38cdaaacd51b7ad4a4d90) supplies both the tile-selection header and the change to `wmma_tiled.hip`. The diff combines those files against [the pinned decoder revision](https://github.com/hyukudan/strix-trellis/tree/a34516bf91b9c66166bf6d3678d10fc68d6c122c). Credit for this override belongs to the upstream Strix project.

The [build script](../../tools/build-strix.sh) checks both files, builds the static library and then links it into the MiniMax targets. Use both patched source trees together.
