#pragma once
#include <filesystem>

namespace Benchmark {

struct BenchmarkConfig {
    int warmup_frames = 10;
    int measured_frames = 300;
    int export_frames = 30;
    std::filesystem::path output_path = "benchmark_results.csv";

    bool run_brush = true;
    bool run_composite = true;
    bool run_export = true;
    bool run_frame = true;
};

}
