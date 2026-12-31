#!/usr/bin/env bash
# Build the already patched sources created by the native prepare command. Never installs a driver.
set -euo pipefail
umask 077
root=$(cd -- "$(dirname -- "$0")/.." && pwd -P)
src=${SRC_DIR:-"$root/work"}
W=${BUILD_DIR:-"$root/build"}
jobs=${JOBS:-4}
engine=${1:-help}
if [[ ! "$jobs" =~ ^[1-9][0-9]*$ ]]; then echo "Invalid JOBS" >&2; exit 2; fi
if [[ $engine == help || $engine == --help ]]; then
    echo "Usage: tools/build.sh {llama-qwen|llama-minimax|llama-glm|llama-glm-gpu|gufo|gufo-rx4|laguna} [extra CMake options]"
    exit 0
fi
shift
case "$engine" in
    llama-qwen|llama-minimax|llama-glm|llama-glm-gpu|gufo|gufo-rx4|laguna) ;;
    *) echo "Unknown engine" >&2; exit 2 ;;
esac
test -e "$src/$engine/CMakeLists.txt" || { echo "Run native/build/prepare first" >&2; exit 1; }
mkdir -p "$W"
W=$(cd "$W" && pwd -P)
src=$(cd "$src" && pwd -P)
if [[ $engine == llama-glm || $engine == llama-glm-gpu ]]; then
    # Keep the coordinator and GPU libraries in distinct build directories.
    # Only the dlopen modules cross the revision boundary.
    options=(-G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=ON -DGGML_NATIVE=OFF
        -DGGML_BACKEND_DL=ON -DLLAMA_BUILD_UI=OFF -DLLAMA_USE_PREBUILT_UI=OFF
        -DLLAMA_BUILD_APP=OFF -DLLAMA_BUILD_EXAMPLES=OFF -DLLAMA_BUILD_SERVER=ON
        -DLLAMA_BUILD_TOOLS=ON -DLLAMA_BUILD_COMMON=ON -DCMAKE_DISABLE_FIND_PACKAGE_CURL=ON
        -DFETCHCONTENT_FULLY_DISCONNECTED=ON -DGGML_OPENMP_FETCH=OFF)
    card="$W/llama-glm-gpu"
    host="$W/llama-glm"
    test -f "$src/llama-glm-gpu/CMakeLists.txt" || { echo "Prepare llama-glm-gpu first" >&2; exit 1; }
    cmake -S "$src/llama-glm-gpu" -B "$card" "${options[@]}" -DGGML_VULKAN=ON \
        -DGGML_RPC=ON -DGGML_RPC_RDMA=OFF -DLLAMA_OPENSSL=OFF -DLLAMA_BUILD_TESTS=OFF \
        -DLLAMA_BUILD_COMMIT=0c93da0d76cb -DLLAMA_BUILD_NUMBER=35700 "$@"
    cmake --build "$card" -j "$jobs" --target ggml-rpc-server ggml-vulkan ggml-cpu
    check_links(){
        local file report
        for file in "$@"; do
            test -s "$file"
            report=$(LD_LIBRARY_PATH="$(dirname "$file")" ldd -r "$file")
            if grep -Eq 'not found|undefined symbol' <<< "$report"; then
                printf '%s\n' "$report" >&2
                return 1
            fi
        done
    }
    check_links "$card/bin/ggml-rpc-server" "$card/bin/"libggml-{rpc,vulkan,cpu}.so
    if [[ $engine == llama-glm-gpu ]]; then exit 0; fi
    cmake -S "$src/llama-glm" -B "$host" "${options[@]}" -DGGML_VULKAN=OFF \
        -DGGML_RPC=OFF -DLLAMA_BUILD_TESTS=ON -DLLAMA_BUILD_COMMIT=29bf7a1b237 \
        -DLLAMA_BUILD_NUMBER=35707 "$@"
    cmake --build "$host" -j "$jobs" --target llama-server test-kv-cache
    for module in libggml-vulkan.so libggml-rpc.so; do
        install -m 755 "$card/bin/$module" "$host/bin/$module"
        cmp "$card/bin/$module" "$host/bin/$module"
    done
    check_links "$host/bin/llama-server" "$host/bin/"libggml-{rpc,vulkan,cpu}.so
    LD_LIBRARY_PATH="$host/bin" "$host/bin/test-kv-cache"
    exit 0
fi
if [[ $engine == llama-* ]]; then
    cmake -S "$src/$engine" -B "$W/$engine" \
      -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=ON -DGGML_NATIVE=OFF \
      -DGGML_VULKAN=ON -DGGML_RPC=ON -DGGML_RPC_RDMA=OFF -DGGML_BACKEND_DL=ON \
      -DLLAMA_OPENSSL=OFF -DLLAMA_BUILD_EXAMPLES=OFF -DLLAMA_BUILD_SERVER=ON \
      -DLLAMA_BUILD_TESTS=OFF -DLLAMA_BUILD_UI=OFF "$@"
    cmake --build "$W/$engine" -j "$jobs" --target ggml-rpc-server llama-server
    exit 0
fi
R=${ROCM_PATH:-/opt/rocm}
export ROCM_PATH="$R" HIP_PATH="${HIP_PATH:-$R}"
export PATH="$R/bin:$PATH"
common=(-G Ninja -DCMAKE_BUILD_TYPE=Release -DGUFO_ENABLE_WARNINGS=OFF
    -DCMAKE_PREFIX_PATH="$R" -DCMAKE_HIP_COMPILER="$R/llvm/bin/clang++"
    -DCMAKE_HIP_COMPILER_ROCM_ROOT="$R" -DCMAKE_HIP_FLAGS="--rocm-path=\"$R\" -isystem \"$R/include\""
    -DCMAKE_HIP_ARCHITECTURES=gfx1151 -DBUILD_TESTING=OFF -DGUFO_BUILD_TOOLS=OFF)
G="$src/gufo"
GB="$W/gufo"
if [[ $engine == gufo || $engine == gufo-rx4 ]]; then
    G="$src/$engine"
    GB="$W/$engine"
    test -e "$src/muse/extension.cmake" || { echo "Prepare both gufo and muse" >&2; exit 1; }
    cmake -S "$G" -B "$GB" "${common[@]}" \
      -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DGUFO_DEVICE_DEBUG_INFO=OFF \
      -DGUFO_RELEASE_VERSION=0.45.0-ms -DGUFO_REVISION=b69ed7e \
      '-DGUFO_EXTENSIONS=qwen;qwen4_35b_a3b;qwen38_flash_next;muse_glimmer;deepseek41flash' \
      -DGUFO_EXTENSIONS_FROM_LOCK=OFF -DGUFO_EXTENSION_DIRS="$src/muse" \
      -DGUFO_EXTENSION_DIR_REVISIONS=8c06dd01e9e1ddb32d46a93226816c7f84cbfc2d "$@"
    cmake --build "$GB" -j "$jobs" --target gufo gufo_distributed_hip gufo_distributed_host gufo_platform
else
    test -e "$GB/src/runtime/distributed/libgufo_distributed_hip.a" || { echo "Build gufo before laguna" >&2; exit 1; }
    TRANSPORT="$root/engines/laguna/transport"
    c++ -std=c++20 -O3 -fPIC -shared -pthread -Wl,-z,defs -Wl,-soname,libms_lag_rd.so \
      -D__HIP_PLATFORM_AMD__=1 -I"$G" -I"$R/include" "$TRANSPORT/ms_lag_link.cpp" \
      "$GB/src/runtime/distributed/libgufo_distributed_hip.a" \
      "$GB/src/runtime/distributed/libgufo_distributed_host.a" \
      "$GB/src/platform/os/libgufo_platform.a" \
      -L"$R/lib" -lamdhip64 -ldl -o "$W/libms_lag_rd.so"
    cmake -S "$src/laguna" -B "$W/laguna" "${common[@]}" -DGUFO_ENABLE_NPU=OFF \
      -DGUFO_RELEASE_VERSION=ms-lag -DGUFO_REVISION=442f251b3b \
      -DSTRIX_LAG_LINK="$W/libms_lag_rd.so" "$@"
    cmake --build "$W/laguna" -j "$jobs" --target gufo
fi
