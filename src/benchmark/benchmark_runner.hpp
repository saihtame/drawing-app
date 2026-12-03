#pragma once
#include "benchmark_config.hpp"
#include <memory>

struct SDL_Window;

namespace Domain::Documents {
class CanvasFactory;
}

namespace Infrastructure::IO {
class DocumentFileSerializer;
}

namespace Benchmark {

/**
 * @brief Runs the repeatable performance suite and writes a CSV file.
 *
 * The caller must provide a current OpenGL context and an SDL window. The
 * runner never touches ImGui or the editor UI, so it can run in a hidden
 * window from the command line.
 */
class BenchmarkRunner {
public:
    BenchmarkRunner(const Domain::Documents::CanvasFactory& canvas_factory,
                    const Infrastructure::IO::DocumentFileSerializer& serializer,
                    BenchmarkConfig config);
    ~BenchmarkRunner() = default;

public:
    int run(SDL_Window* window);

private:
    const Domain::Documents::CanvasFactory& canvas_factory;
    const Infrastructure::IO::DocumentFileSerializer& serializer;
    BenchmarkConfig config;
};

}
