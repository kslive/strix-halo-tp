# DeepSeek · choosing a kernel per layer

**[Русский](README.ru.md) · [Home](../../../../README.md) · [Experiments](../../../../LAB.md) · [Results](../../../../RESULTS.md) · [C++ & HIP](../../../../PATCHES.md)**

[Model timings](../../../deepseek-overlap/) · [Sign recovery](../) · [IQ3_XXS](../iq3/)

We checked all 120 expert projection tensors across the 40 layers of this DeepSeek V4.1 Flash checkpoint. The format depends on the operation.

| Format | Gate | Up | Down |
|:--|--:|--:|--:|
| IQ2_XXS | 13 | 13 | 3 |
| IQ2_XS | 2 | 2 | 0 |
| IQ2_S | 10 | 10 | 0 |
| IQ3_XXS | 15 | 15 | 20 |
| IQ3_S | 0 | 0 | 10 |
| MXFP4 | 0 | 0 | 7 |

Only three of the 29 IQ2_XXS projections use the down path where population count gave a consistent improvement. The [dispatcher](strix_books.hpp) checks the operation, shape, stride, plan pointer and weight layout. Other layouts keep the original kernel. The [GPU launch code](strix_books.hip.cpp) preserves accumulation order, stream and byte accounting. A failed launch is never submitted twice.

Two GPUs and two seeds produced 24,698,880 bitwise matches. A separate coverage build sent one batch size through each IQ3_XXS variant to exercise every path. Model measurements use the selection table.

## Reproduce

Start with the [build environment](../../../../docs/BUILD.md) and [model files](../../../../models/deepseek-v41-flash/). Set the rank, data root and rail on each machine as shown in the model guide. The GPU check compares each output word of the selected path with the original Gufo kernel. The install script applies the baseline fixes for read-ahead and first-token agreement. Apply it once to a clean checkout.

~~~bash
D=experiments/deepseek-projections/signs
native/build/prepare --out work/books gufo-rx4 muse
G=work/books/gufo-rx4
bash "$D/check.sh" --dispatch --sanitizers "$G" work/books-cpu
bash "$D/check.sh" --dispatch --hip "$G" work/books-gpu
bash "$D/dispatch/apply.sh" "$G"
SRC_DIR="$PWD/work/books" BUILD_DIR="$PWD/build/books" bash tools/build.sh gufo-rx4
native/build/pair deepseek-v41-flash "$RANK" --rail "$RAIL" --root "$ROOT" \
  --build "$PWD/build/books" --context 1048576 --read-slice 1 \
  --ds-width 2 --ds-ahead 4 --ds-books 1 --run
~~~

Use `--ds-books 0` for the original lookup path. Mode 1 enables IQ2_XXS down only. Mode 2 enables only the [selected IQ3_XXS variants](strix_choices.hpp). Mode 3 enables both.

Use identical settings on both ranks and start rank0 first. Run the [short benchmark](../../../deepseek-overlap/#reproduce) in both task orders. Change only `--ds-books` between launches.
