#include "gpu_timer.hpp"
#include "glad/gl.h"
#include <iostream>
#include <stdexcept>


namespace Benchmark {

GpuTimer::GpuTimer(std::size_t pool_size) : queries(pool_size) {
    if (queries.empty())
        throw std::invalid_argument("GpuTimer needs at least one query");

    GLint timestamp_bits = 0;
    glGetQueryiv(GL_TIMESTAMP, GL_QUERY_COUNTER_BITS, &timestamp_bits);
    if (timestamp_bits == 0)
        throw std::runtime_error("GPU timestamp queries are not supported by this driver");

    for (auto& query : queries) {
        glGenQueries(1, &query.begin_id);
        glGenQueries(1, &query.end_id);
    }
}

GpuTimer::~GpuTimer() {
    if (active != NO_ACTIVE)
        glQueryCounter(queries[active].end_id, GL_TIMESTAMP);

    for (const auto& query : queries) {
        if (query.pending) {
            GLuint64 ignored = 0;
            glGetQueryObjectui64v(query.begin_id, GL_QUERY_RESULT, &ignored);
            glGetQueryObjectui64v(query.end_id, GL_QUERY_RESULT, &ignored);
        }
        glDeleteQueries(1, &query.begin_id);
        glDeleteQueries(1, &query.end_id);
    }
}

void GpuTimer::begin() {
    if (active != NO_ACTIVE)
        throw std::logic_error("GpuTimer::begin called while a query is active");

    collect_available(false);

    Query* slot = nullptr;
    for (std::size_t i = 0; i < queries.size(); ++i) {
        const std::size_t index = (next + i) % queries.size();
        if (!queries[index].pending) {
            slot = &queries[index];
            next = (index + 1) % queries.size();
            break;
        }
    }

    if (slot == nullptr) {
        collect_available(true);
        for (std::size_t i = 0; i < queries.size(); ++i) {
            const std::size_t index = (next + i) % queries.size();
            if (!queries[index].pending) {
                slot = &queries[index];
                next = (index + 1) % queries.size();
                break;
            }
        }
    }

    if (slot == nullptr)
        throw std::runtime_error("GpuTimer could not acquire a query slot");

    active = static_cast<std::size_t>(slot - queries.data());
    glQueryCounter(slot->begin_id, GL_TIMESTAMP);
}

void GpuTimer::end() {
    if (active == NO_ACTIVE)
        return;

    glQueryCounter(queries[active].end_id, GL_TIMESTAMP);
    queries[active].pending = true;
    active = NO_ACTIVE;
}

std::vector<double> GpuTimer::finish() {
    if (active != NO_ACTIVE)
        end();

    // Drain every outstanding result. collect_available(true) blocks on one
    // pair per call, so loop until the pool is empty.
    while (true) {
        bool pending = false;
        for (const auto& query : queries)
            pending = pending || query.pending;
        if (!pending)
            break;
        collect_available(true);
    }
    return samples;
}

void GpuTimer::collect_available(bool wait_for_one) {
    bool waited = false;
    for (auto& query : queries) {
        if (!query.pending)
            continue;

        GLuint available = 0;
        glGetQueryObjectuiv(query.end_id, GL_QUERY_RESULT_AVAILABLE, &available);

        if (!available && wait_for_one && !waited) {
            // Block on one outstanding timestamp pair only. The remaining
            // queries stay asynchronous, so a full pool does not stall every
            // frame when several samples are in flight.
            available = 1;
            waited = true;
        }

        if (!available)
            continue;

        GLuint64 begin_ns = 0;
        GLuint64 end_ns = 0;
        glGetQueryObjectui64v(query.begin_id, GL_QUERY_RESULT, &begin_ns);
        glGetQueryObjectui64v(query.end_id, GL_QUERY_RESULT, &end_ns);

        if (end_ns < begin_ns) {
            std::cerr << "GPU timestamp went backwards; dropping sample\n";
        } else {
            samples.push_back(static_cast<double>(end_ns - begin_ns) / 1'000'000.0);
        }
        query.pending = false;
    }
}

}
