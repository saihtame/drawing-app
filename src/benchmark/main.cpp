#include "benchmark/benchmark_runner.hpp"
#include "infrastructure/canvas/gpu_canvas_factory.hpp"
#include "infrastructure/io/document_file_serializer.hpp"
#include "infrastructure/rendering/material.hpp"

#include <SDL3/SDL.h>
#include <glad/gl.h>

#include <exception>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

void print_usage(const char* executable) {
    std::cout
        << "Usage: " << executable << " [options]\n\n"
        << "Options:\n"
        << "  --frames N       Measured frames per test (default 300)\n"
        << "  --warmup N       Warm-up frames per test (default 10)\n"
        << "  --export-frames N Measured exports for readback + PNG (default 30)\n"
        << "  --output PATH    CSV output path (default benchmark_results.csv)\n"
        << "  --skip-brush     Skip the brush compute-dispatch test\n"
        << "  --skip-composite Skip the layer-compositing tests\n"
        << "  --skip-export    Skip the readback + PNG export test\n"
        << "  --skip-frame     Skip the full canvas-frame test\n"
        << "  --help            Show this message\n";
}

int parse_int(const std::string& value, const char* option) {
    try {
        return std::stoi(value);
    } catch (const std::exception&) {
        throw std::invalid_argument(std::string("Invalid value for ") + option + ": " + value);
    }
}

}

int main(int argc, char** argv) {
    Benchmark::BenchmarkConfig config;

    try {
        for (int i = 1; i < argc; ++i) {
            const std::string argument = argv[i];
            const auto next_value = [&]() -> std::string {
                if (i + 1 >= argc)
                    throw std::invalid_argument("Missing value for " + argument);
                return argv[++i];
            };

            if (argument == "--help" || argument == "-h") {
                print_usage(argv[0]);
                return 0;
            } else if (argument == "--frames") {
                config.measured_frames = parse_int(next_value(), "--frames");
            } else if (argument == "--warmup") {
                config.warmup_frames = parse_int(next_value(), "--warmup");
            } else if (argument == "--export-frames") {
                config.export_frames = parse_int(next_value(), "--export-frames");
            } else if (argument == "--output") {
                config.output_path = next_value();
            } else if (argument == "--skip-brush") {
                config.run_brush = false;
            } else if (argument == "--skip-composite") {
                config.run_composite = false;
            } else if (argument == "--skip-export") {
                config.run_export = false;
            } else if (argument == "--skip-frame") {
                config.run_frame = false;
            } else {
                std::cerr << "Unknown option: " << argument << "\n";
                print_usage(argv[0]);
                return 2;
            }
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << "\n";
        return 2;
    }

    if (config.measured_frames <= 0 || config.warmup_frames < 0
        || config.export_frames <= 0) {
        std::cerr << "Frames must be positive and warm-up must be non-negative\n";
        return 2;
    }

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::cerr << "SDL_Init failed: " << SDL_GetError() << "\n";
        return 1;
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 6);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);

    SDL_Window* window = SDL_CreateWindow(
        "Drawing app benchmark",
        1920, 1080,
        SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);

    if (window == nullptr) {
        std::cerr << "SDL_CreateWindow failed: " << SDL_GetError() << "\n";
        SDL_Quit();
        return 1;
    }

    SDL_GLContext context = SDL_GL_CreateContext(window);
    if (context == nullptr) {
        std::cerr << "SDL_GL_CreateContext failed: " << SDL_GetError() << "\n";
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    if (!gladLoadGL(reinterpret_cast<GLADloadfunc>(SDL_GL_GetProcAddress))) {
        std::cerr << "Failed to initialize GLAD\n";
        SDL_GL_DestroyContext(context);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    // The full-frame test includes the swap, so it must not be throttled by vsync.
    SDL_GL_SetSwapInterval(0);

    Infrastructure::Canvas::GpuCanvasFactory canvas_factory;
    Infrastructure::IO::DocumentFileSerializer serializer(canvas_factory);
    Benchmark::BenchmarkRunner runner(canvas_factory, serializer, config);

    const int result = runner.run(window);

    Infrastructure::Rendering::Material::shutdown();
    SDL_GL_DestroyContext(context);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return result;
}
