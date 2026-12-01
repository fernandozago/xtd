#include "third_party/nanobench.h"

#include <cassert>
#include <chrono>
#include <cstddef>
#include <deque>
#include <span>
#include <string>

#include <xtd/pipelines.h>
#include "utils/utils.h"

using namespace std::chrono_literals;

namespace
{

constexpr std::size_t segment_size = 4096;
constexpr std::size_t total_capacity_bytes = 131072;
constexpr std::size_t pool_capacity = total_capacity_bytes / segment_size;
constexpr std::size_t bytes_per_kb = 1024;
constexpr std::size_t bytes_per_mb = 1024 * bytes_per_kb;
constexpr std::size_t bytes_per_gb = 1024 * bytes_per_mb;

static_assert(total_capacity_bytes % segment_size == 0, "total capacity must be a multiple of segment size");
static_assert(pool_capacity == 32, "expected 32 pooled segments");

double bytes_to_gb(const std::size_t bytes)
{
    return static_cast<double>(bytes) / static_cast<double>(bytes_per_gb);
}

void run_roundtrip_benchmark(ankerl::nanobench::Bench& bench, const std::string& allocator_name, xtd::data_segment_storage&& resource)
{
    const std::string case_name = allocator_name + " / allocate+deallocate(1)";

    bench
        .batch(bytes_to_gb(segment_size))
        .run(case_name,
            [&resource]
            {
                const auto slot = resource.acquire();
                ankerl::nanobench::doNotOptimizeAway(slot.data());
                resource.release(slot);
            });
}

void run_deque_fifo_burst_benchmark(ankerl::nanobench::Bench& bench, const std::string& allocator_name, xtd::data_segment_storage&& resource)
{
    const std::string case_name = allocator_name + " / deque-fifo-burst(" + std::to_string(pool_capacity) + ")";

    std::deque<std::span<std::byte>> segments;
    bench
        .batch(bytes_to_gb(segment_size * pool_capacity))
        .run(case_name,
            [&resource, &segments]
            {

                for (std::size_t i = 0; i < pool_capacity; ++i) {
                    const auto slot = resource.acquire();
                    segments.push_back(slot);
                    ankerl::nanobench::doNotOptimizeAway(slot.data());
                }

                while (!segments.empty()) {
                    const auto slot = segments.front();
                    segments.pop_front();
                    resource.release(slot);
                }
            });
}

void run_allocator_suite(ankerl::nanobench::Bench& bench)
{
    run_roundtrip_benchmark(bench, "data_segment_storage", 
        xtd::data_segment_storage(segment_size, pool_capacity));

    run_deque_fifo_burst_benchmark(bench, "data_segment_storage", 
        xtd::data_segment_storage(segment_size, pool_capacity));
}

} // namespace

int run_memory_pools_benchmark()
{
    print_machine_spec();

    ankerl::nanobench::Bench bench;

    bench
        .title("xtd custom allocator throughput")
        .unit("GB")
        .timeUnit(1ms, "ms")
        .epochs(30)
        .warmup(10)
        .minEpochTime(300ms)
        .maxEpochTime(2s)
        .performanceCounters(true);

    run_allocator_suite(bench);

    return 0;
}
