#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "bench.h"

// life_sim_bench [--sizes 1000,4000,16000,64000,128000] [--warmup 60] [--ticks 300] [--seed 42]
//                [--commit <sha>] [--out results.json]
// Build in Release — Debug timings are meaningless (and slow).
int main(int argc, char** argv) {
    std::vector<int> sizes = {1000, 4000, 16000, 64000, 128000};
    int warmup = 60;
    int ticks = 300;
    uint32_t seed = 42;
    std::string commit = "local";
    std::string out_path;

    for (int a = 1; a + 1 < argc; a += 2) {
        const std::string flag = argv[a];
        const std::string value = argv[a + 1];
        if (flag == "--sizes") {
            sizes.clear();
            std::stringstream ss(value);
            std::string item;
            while (std::getline(ss, item, ',')) sizes.push_back(std::atoi(item.c_str()));
        }
        else if (flag == "--warmup") warmup = std::atoi(value.c_str());
        else if (flag == "--ticks")  ticks = std::atoi(value.c_str());
        else if (flag == "--seed")   seed = static_cast<uint32_t>(std::atoi(value.c_str()));
        else if (flag == "--commit") commit = value;
        else if (flag == "--out")    out_path = value;
        else {
            std::cerr << "unknown flag " << flag << "\n";
            return 1;
        }
    }

    const BenchResult result = run_bench(sizes, warmup, ticks, seed);
    const std::string json = to_json(result, commit);

    if (out_path.empty()) {
        std::cout << json;
    } else {
        std::ofstream(out_path) << json;
        std::cerr << "wrote " << out_path << "\n";
    }
    return 0;
}
