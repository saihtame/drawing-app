#pragma once
#include <cstddef>
#include <limits>
#include <vector>

namespace Benchmark {

/**
 * @brief Asynchronous GPU timestamp timer with a small query pool.
 *
 * Two GL_TIMESTAMP counters are inserted around the measured work. Using
 * timestamps instead of GL_TIME_ELAPSED avoids driver-specific behaviour where
 * elapsed queries only account for graphics work and under-report compute
 * dispatches. Results are returned in milliseconds.
 */
class GpuTimer {
public:
    explicit GpuTimer(std::size_t pool_size = 16);
    ~GpuTimer();

    GpuTimer(const GpuTimer&) = delete;
    GpuTimer& operator=(const GpuTimer&) = delete;

public:
    void begin();
    void end();
    /** Ends an open query and returns all samples in milliseconds. */
    std::vector<double> finish();

private:
    struct Query {
        unsigned int begin_id = 0;
        unsigned int end_id = 0;
        bool pending = false;
    };

    static constexpr std::size_t NO_ACTIVE = std::numeric_limits<std::size_t>::max();

private:
    void collect_available(bool wait_for_one);

private:
    std::vector<Query> queries;
    std::vector<double> samples;
    std::size_t next = 0;
    std::size_t active = NO_ACTIVE;
};

}
