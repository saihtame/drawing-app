#include "benchmark_runner.hpp"
#include "gpu_timer.hpp"
#include "domain/documents/canvas.hpp"
#include "domain/documents/canvas_layer.hpp"
#include "domain/documents/document.hpp"
#include "domain/tools/brush_settings.hpp"
#include "infrastructure/canvas/gpu_canvas.hpp"
#include "infrastructure/canvas/gpu_canvas_layer.hpp"
#include "infrastructure/compute/brush_painter.hpp"
#include "infrastructure/io/document_file_serializer.hpp"

#include <SDL3/SDL.h>
#include <glad/gl.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <numeric>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace Benchmark {

namespace {

using Clock = std::chrono::steady_clock;
using Domain::Documents::CanvasFactory;
using Domain::Documents::Document;
using Infrastructure::Canvas::GpuCanvas;
using Infrastructure::Canvas::GpuCanvasLayer;

struct Stats {
    std::size_t count = 0;
    double average = 0.0;
    double p50 = 0.0;
    double p95 = 0.0;
    double min = 0.0;
    double max = 0.0;
};

double to_ms(Clock::duration duration) {
    return std::chrono::duration<double, std::milli>(duration).count();
}

Stats calculate_stats(std::vector<double> values) {
    Stats stats;
    if (values.empty())
        return stats;

    std::sort(values.begin(), values.end());
    stats.count = values.size();
    stats.min = values.front();
    stats.max = values.back();
    stats.average = std::accumulate(values.begin(), values.end(), 0.0)
                    / static_cast<double>(values.size());

    const auto percentile = [&values](double p) {
        if (values.empty())
            return 0.0;
        const double raw = std::ceil(p * static_cast<double>(values.size())) - 1.0;
        const auto index = static_cast<std::size_t>(
            std::clamp(raw, 0.0, static_cast<double>(values.size() - 1)));
        return values[index];
    };

    stats.p50 = percentile(0.50);
    stats.p95 = percentile(0.95);
    return stats;
}

std::string csv_field(const std::string& value) {
    std::string escaped;
    escaped.reserve(value.size() + 2);
    escaped.push_back('"');
    for (const char c : value) {
        if (c == '"')
            escaped.push_back('"');
        escaped.push_back(c);
    }
    escaped.push_back('"');
    return escaped;
}

std::string number(double value, std::size_t count) {
    if (count == 0)
        return {};
    std::ostringstream stream;
    stream << std::fixed << std::setprecision(4) << value;
    return stream.str();
}

std::string timestamp() {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    std::ostringstream stream;
    stream << std::put_time(&local, "%Y-%m-%d %H:%M:%S");
    return stream.str();
}

std::string gl_string(GLenum name) {
    const auto* value = glGetString(name);
    return value == nullptr ? "unknown" : reinterpret_cast<const char*>(value);
}

void clear_gl_errors() {
    while (glGetError() != GL_NO_ERROR) {
    }
}

bool check_gl_errors(const std::string& test) {
    bool clean = true;
    GLenum error = GL_NO_ERROR;
    while ((error = glGetError()) != GL_NO_ERROR) {
        clean = false;
        std::cerr << "GL error in " << test << ": 0x"
                  << std::hex << error << std::dec << "\n";
    }
    return clean;
}

std::shared_ptr<Document> make_document(const CanvasFactory& factory,
                                        glm::uvec2 size, int layer_count) {
    auto document = std::make_shared<Document>(factory, size);
    auto& canvas = document->get_canvas();

    for (int i = 0; i < layer_count; ++i) {
        auto layer = canvas.add_layer("Benchmark layer " + std::to_string(i)).lock();
        if (layer == nullptr)
            throw std::runtime_error("Could not create benchmark layer");

        if (i == 0) {
            layer->fill({1.0f, 1.0f, 1.0f, 1.0f});
        } else {
            const float t = static_cast<float>(i) / static_cast<float>(layer_count);
            layer->fill({0.15f + 0.5f * t, 0.35f, 0.85f - 0.4f * t, 0.55f});
        }
    }

    return document;
}

class ScopedCoutSilencer {
public:
    ScopedCoutSilencer() : old(std::cout.rdbuf(sink.rdbuf())) {}
    ~ScopedCoutSilencer() { std::cout.rdbuf(old); }

    ScopedCoutSilencer(const ScopedCoutSilencer&) = delete;
    ScopedCoutSilencer& operator=(const ScopedCoutSilencer&) = delete;

private:
    std::ostringstream sink;
    std::streambuf* old;
};

struct Result {
    std::string test;
    int width = 0;
    int height = 0;
    int layers = 0;
    int frames = 0;
    Stats gpu;
    Stats cpu;
    std::string notes;
};

void write_result(std::ofstream& csv, const Result& result,
                  const std::string& renderer, const std::string& gl_version) {
    const std::string time = timestamp();

    if (csv.is_open()) {
        csv << csv_field(time) << ','
            << csv_field(result.test) << ','
            << result.width << ','
            << result.height << ','
            << result.layers << ','
            << result.frames << ','
            << number(result.gpu.average, result.gpu.count) << ','
            << number(result.gpu.p95, result.gpu.count) << ','
            << number(result.gpu.min, result.gpu.count) << ','
            << number(result.gpu.max, result.gpu.count) << ','
            << number(result.cpu.average, result.cpu.count) << ','
            << number(result.cpu.p95, result.cpu.count) << ','
            << number(result.cpu.min, result.cpu.count) << ','
            << number(result.cpu.max, result.cpu.count) << ','
            << csv_field(renderer) << ','
            << csv_field(gl_version) << ','
            << csv_field(result.notes) << '\n';
    }

    std::cout << std::left << std::setw(24) << result.test
              << std::right << std::setw(4) << result.width << 'x'
              << std::setw(4) << result.height
              << "  layers=" << std::setw(2) << result.layers
              << "  GPU avg=" << std::setw(9)
              << (result.gpu.count ? number(result.gpu.average, 1) : "-")
              << " ms  p95=" << std::setw(9)
              << (result.gpu.count ? number(result.gpu.p95, 1) : "-")
              << "  CPU avg=" << std::setw(9)
              << (result.cpu.count ? number(result.cpu.average, 1) : "-")
              << " ms  p95=" << std::setw(9)
              << (result.cpu.count ? number(result.cpu.p95, 1) : "-")
              << "  " << result.notes << '\n';
}

} // namespace

BenchmarkRunner::BenchmarkRunner(const CanvasFactory& canvas_factory,
                                 const Infrastructure::IO::DocumentFileSerializer& serializer,
                                 BenchmarkConfig config)
    : canvas_factory(canvas_factory), serializer(serializer), config(std::move(config)) {
}

int BenchmarkRunner::run(SDL_Window* window) {
    if (window == nullptr) {
        std::cerr << "Benchmark requires an SDL window with an OpenGL context\n";
        return 1;
    }

    const std::string renderer = gl_string(GL_RENDERER);
    const std::string gl_version = gl_string(GL_VERSION);

    std::cout << "Drawing app benchmark\n"
              << "  renderer : " << renderer << '\n'
              << "  OpenGL   : " << gl_version << '\n'
              << "  warm-up  : " << config.warmup_frames << " frames\n"
              << "  measured : " << config.measured_frames << " frames\n\n";

    std::ofstream csv(config.output_path);
    if (!csv.is_open()) {
        std::cerr << "Could not open " << config.output_path << " for writing\n";
    } else {
        csv << "timestamp,test,width,height,layers,frames,gpu_avg_ms,gpu_p95_ms,"
               "gpu_min_ms,gpu_max_ms,cpu_avg_ms,cpu_p95_ms,cpu_min_ms,cpu_max_ms,"
               "renderer,gl_version,notes\n";
    }

    const auto record = [&](const std::string& test, int width, int height, int layers,
                            const Stats& gpu, const Stats& cpu, const std::string& notes) {
        Result result;
        result.test = test;
        result.width = width;
        result.height = height;
        result.layers = layers;
        result.frames = static_cast<int>(std::max(gpu.count, cpu.count));
        result.gpu = gpu;
        result.cpu = cpu;
        result.notes = notes;
        write_result(csv, result, renderer, gl_version);
    };

    if (config.run_brush) {
        clear_gl_errors();
        constexpr int width = 1920;
        constexpr int height = 1080;
        try {
            auto document = make_document(canvas_factory, {width, height}, 1);
            if (!check_gl_errors("brush setup")) {
                std::cerr << "Skipping brush test\n";
            } else {
                auto& canvas = document->get_canvas();
                auto layer = std::dynamic_pointer_cast<GpuCanvasLayer>(
                    canvas.get_layer(0).lock());
                if (layer == nullptr) {
                    std::cerr << "Brush test could not access the GPU layer\n";
                } else {
                    Infrastructure::Compute::BrushPainter painter;
                    Domain::Tools::BrushSettings settings;
                    settings.size = 64.0f;
                    settings.hardness = 0.6f;
                    settings.opacity = 0.05f;
                    settings.color = {0.2f, 0.5f, 1.0f, 1.0f};

                    GpuTimer gpu_timer(16);
                    std::vector<double> cpu_samples;
                    cpu_samples.reserve(config.measured_frames);

                    for (int i = 0; i < config.warmup_frames + config.measured_frames; ++i) {
                        const float y = 80.0f + static_cast<float>((i * 37) % 900);
                        const glm::vec2 start{80.0f, y};
                        const glm::vec2 end{1840.0f, y + 40.0f};

                        if (i < config.warmup_frames) {
                            painter.paint(start, end, layer->get_read_texture(),
                                          layer->get_write_texture(), settings);
                            layer->switch_buffers();
                            continue;
                        }

                        const auto cpu_start = Clock::now();
                        gpu_timer.begin();
                        painter.paint(start, end, layer->get_read_texture(),
                                      layer->get_write_texture(), settings);
                        glFinish();
                        gpu_timer.end();
                        layer->switch_buffers();
                        cpu_samples.push_back(to_ms(Clock::now() - cpu_start));
                    }

                    record("Pensel-dispatch", width, height, 1,
                           calculate_stats(gpu_timer.finish()),
                           calculate_stats(cpu_samples),
                           "compute dispatch + barrier; GPU timestamp; CPU wall includes finish");
                }
            }
        } catch (const std::exception& error) {
            std::cerr << "Brush test failed: " << error.what() << '\n';
        }
    }

    if (config.run_composite) {
        const struct {
            int width;
            int height;
            int layers;
        } cases[] = {
            {1920, 1080, 1}, {1920, 1080, 5}, {1920, 1080, 10},
            {3840, 2160, 1}, {3840, 2160, 5}, {3840, 2160, 10},
        };

        for (const auto& test_case : cases) {
            clear_gl_errors();
            try {
                auto document = make_document(canvas_factory,
                                              {test_case.width, test_case.height},
                                              test_case.layers);
                if (!check_gl_errors("composite setup")) {
                    std::cerr << "Skipping composite test "
                              << test_case.width << "x" << test_case.height
                              << " / " << test_case.layers << " layers\n";
                    continue;
                }

                auto* canvas = dynamic_cast<GpuCanvas*>(&document->get_canvas());
                if (canvas == nullptr) {
                    std::cerr << "Composite test needs a GpuCanvas\n";
                    continue;
                }

                GpuTimer gpu_timer(16);
                std::vector<double> cpu_samples;
                cpu_samples.reserve(config.measured_frames);

                for (int i = 0; i < config.warmup_frames + config.measured_frames; ++i) {
                    if (i < config.warmup_frames) {
                        canvas->composite();
                        continue;
                    }

                    const auto cpu_start = Clock::now();
                    gpu_timer.begin();
                    canvas->composite();
                    glFinish();
                    gpu_timer.end();
                    cpu_samples.push_back(to_ms(Clock::now() - cpu_start));
                }

                record("Kompositering", test_case.width, test_case.height,
                       test_case.layers, calculate_stats(gpu_timer.finish()),
                       calculate_stats(cpu_samples),
                       "visible layers; GPU timestamp; CPU wall includes finish");
            } catch (const std::exception& error) {
                std::cerr << "Composite test failed (" << test_case.width << "x"
                          << test_case.height << ", " << test_case.layers
                          << " layers): " << error.what() << '\n';
            }
        }
    }

    if (config.run_export) {
        clear_gl_errors();
        constexpr int width = 1920;
        constexpr int height = 1080;
        try {
            auto document = make_document(canvas_factory, {width, height}, 1);
            if (!check_gl_errors("export setup")) {
                std::cerr << "Skipping export test\n";
            } else {
                const auto path = std::filesystem::temp_directory_path()
                                  / "drawing_app_benchmark_export.png";
                ScopedCoutSilencer silence;
                serializer.export_png(path, *document);

                std::vector<double> cpu_samples;
                cpu_samples.reserve(config.measured_frames);
                for (int i = 0; i < config.export_frames; ++i) {
                    const auto cpu_start = Clock::now();
                    serializer.export_png(path, *document);
                    cpu_samples.push_back(to_ms(Clock::now() - cpu_start));
                }

                std::error_code remove_error;
                std::filesystem::remove(path, remove_error);

                record("Readback + PNG", width, height, 1, {},
                       calculate_stats(cpu_samples),
                       "export_png: readback, unpremultiply, PNG encode");
            }
        } catch (const std::exception& error) {
            std::cerr << "Export test failed: " << error.what() << '\n';
        }
    }

    if (config.run_frame) {
        clear_gl_errors();
        constexpr int width = 1920;
        constexpr int height = 1080;
        try {
            auto document = make_document(canvas_factory, {width, height}, 5);
            if (!check_gl_errors("frame setup")) {
                std::cerr << "Skipping frame test\n";
            } else {
                auto* canvas = dynamic_cast<GpuCanvas*>(&document->get_canvas());
                if (canvas == nullptr) {
                    std::cerr << "Frame test needs a GpuCanvas\n";
                } else {
                    glViewport(0, 0, width, height);
                    canvas->fit_screen({width, height});

                    GpuTimer gpu_timer(16);
                    std::vector<double> cpu_samples;
                    cpu_samples.reserve(config.measured_frames);

                    for (int i = 0; i < config.warmup_frames + config.measured_frames; ++i) {
                        glClearColor(0.08f, 0.08f, 0.08f, 1.0f);
                        glClear(GL_COLOR_BUFFER_BIT);

                        if (i < config.warmup_frames) {
                            canvas->render({width / 2.0f, height / 2.0f});
                            SDL_GL_SwapWindow(window);
                            continue;
                        }

                        const auto cpu_start = Clock::now();
                        gpu_timer.begin();
                        canvas->render({width / 2.0f, height / 2.0f});
                        glFinish();
                        gpu_timer.end();
                        SDL_GL_SwapWindow(window);
                        cpu_samples.push_back(to_ms(Clock::now() - cpu_start));
                    }

                    record("Fuld frame", width, height, 5,
                           calculate_stats(gpu_timer.finish()),
                           calculate_stats(cpu_samples),
                           "canvas render + swap; vsync off; GPU timestamp; CPU wall includes finish");
                }
            }
        } catch (const std::exception& error) {
            std::cerr << "Frame test failed: " << error.what() << '\n';
        }
    }

    if (csv.is_open()) {
        csv.flush();
        std::cout << "\nResults written to "
                  << std::filesystem::absolute(config.output_path) << '\n';
    }

    return 0;
}

}
