// SPDX-License-Identifier: MIT
// Build against the same ggml headers and shared libraries as the target.
#include "window-bench.hpp"
#include <iostream>
#include <string_view>

static ggml_backend_dev_t first_remote(const char * endpoint) {
    auto rpc = ggml_backend_reg_by_name("RPC");
    if (!rpc) return nullptr;
    using AddServer = ggml_backend_reg_t (*)(const char *);
    auto attach = reinterpret_cast<AddServer>(
        ggml_backend_reg_get_proc_address(rpc, "ggml_backend_rpc_add_server"));
    if (!attach) return nullptr;
    auto reg = attach(endpoint);
    if (!reg || !ggml_backend_reg_dev_count(reg)) return nullptr;
    ggml_backend_register(reg);
    return ggml_backend_reg_dev_get(reg, 0);
}

int main(int argc, char ** argv) {
    const std::string_view mode = argc > 1 ? argv[1] : "";
    const bool cpu = mode == "--cpu" && argc == 2;
    const bool remote = mode == "--rpc" && argc >= 3;
    if (!cpu && !remote && !(argc == 3 && mode == "--device")) {
        std::cerr << "usage: join-bench --cpu | --device DEVICE | --rpc HOST:PORT [HOST:PORT ...]\n";
        return 2;
    }
    ggml_backend_load_all();
    std::vector<ggml_backend_dev_t> devices;
    if (remote) {
        for (int i = 2; i < argc; ++i) devices.push_back(first_remote(argv[i]));
    } else {
        devices.push_back(cpu ? ggml_backend_dev_by_type(GGML_BACKEND_DEVICE_TYPE_CPU)
                              : ggml_backend_dev_by_name(argv[2]));
    }
    for (auto * dev : devices) {
        if (!dev) {
            std::cerr << "Requested backend or device unavailable.\n";
            return 1;
        }
    }
    for (auto * dev : devices) strix_window::bench::run(dev, cpu);
    return 0;
}
