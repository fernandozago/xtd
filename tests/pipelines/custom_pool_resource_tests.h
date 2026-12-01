#ifndef XTD_TESTS_CUSTOM_POOL_RESOURCE_TESTS_H
#define XTD_TESTS_CUSTOM_POOL_RESOURCE_TESTS_H

#include <limits>
#include "../third_party/catch2/catch_amalgamated.hpp"

#include <xtd/pipelines.h>

namespace xtd_custom_pool_resource_tests
{

    struct CustomPoolResourceTests
    {
    };

    TEST_CASE_METHOD(CustomPoolResourceTests, "custom pool starts empty with full writable capacity", "[pipeline][custom-pool]")
    {
        xtd::data_segment_storage pool(8, 1);
        xtd::data_segment segment(pool);

        CHECK(segment.capacity() == 8);
        CHECK(segment.readable_size() == 0);
        CHECK(segment.writable_size() == 8);
        CHECK(segment.readable_bytes().empty());
        CHECK(segment.writable_bytes().size() == 8);
        CHECK_FALSE(segment.full());
    }

    TEST_CASE_METHOD(CustomPoolResourceTests, "custom pool copy_from appends readable bytes until capacity", "[pipeline][custom-pool]")
    {
        xtd::data_segment_storage pool(5, 1);
        xtd::data_segment segment(pool);
        const std::array<std::byte, 7> source = {
            std::byte{ 'A' },
            std::byte{ 'B' },
            std::byte{ 'C' },
            std::byte{ 'D' },
            std::byte{ 'E' },
            std::byte{ 'F' },
            std::byte{ 'G' },
        };
        CHECK(segment.copy_from(source.data(), 3) == 3);
        CHECK(segment.readable_size() == 3);
        CHECK(segment.writable_size() == 2);
        const std::span<const std::byte> first_readable = segment.readable_bytes();
        REQUIRE(first_readable.size() == 3);
        CHECK(first_readable[0] == std::byte{ 'A' });
        CHECK(first_readable[1] == std::byte{ 'B' });
        CHECK(first_readable[2] == std::byte{ 'C' });
        CHECK(segment.copy_from(source.data() + 3, 4) == 2);
        CHECK(segment.readable_size() == 5);
        CHECK(segment.writable_size() == 0);
        CHECK(segment.full());
        const std::span<const std::byte> readable = segment.readable_bytes();
        REQUIRE(readable.size() == 5);
        CHECK(readable[0] == std::byte{ 'A' });
        CHECK(readable[1] == std::byte{ 'B' });
        CHECK(readable[2] == std::byte{ 'C' });
        CHECK(readable[3] == std::byte{ 'D' });
        CHECK(readable[4] == std::byte{ 'E' });
    }
    TEST_CASE_METHOD(CustomPoolResourceTests, "custom pool advance consumes readable bytes and rejects over-consume", "[pipeline][custom-pool]")
    {
        xtd::data_segment_storage pool(6, 1);
        xtd::data_segment segment(pool);
        const std::array<std::byte, 4> source = {
            std::byte{ 'x' },
            std::byte{ 'y' },
            std::byte{ 'z' },
            std::byte{ '!' },
        };
        REQUIRE(segment.copy_from(source.data(), source.size()) == source.size());
        REQUIRE(segment.readable_size() == 4);
        segment.advance_read(2);
        CHECK(segment.readable_size() == 2);
        const std::span<const std::byte> readable = segment.readable_bytes();
        REQUIRE(readable.size() == 2);
        CHECK(readable[0] == std::byte{ 'z' });
        CHECK(readable[1] == std::byte{ '!' });
        CHECK_THROWS_AS(segment.advance_read(3), std::out_of_range);
        segment.advance_read(2);
        CHECK(segment.readable_bytes().empty());
    }
    TEST_CASE_METHOD(CustomPoolResourceTests, "read_result skips empty data segments when building readable view", "[pipeline][custom-pool]")
    {
        xtd::data_segment_storage pool(8, 3);
        std::deque<xtd::data_segment> segments;
        segments.emplace_back(pool); // remains empty
        segments.emplace_back(pool); // receives payload
        segments.emplace_back(pool); // remains empty
        const std::array<std::byte, 4> payload = {
            std::byte{ 't' },
            std::byte{ 'e' },
            std::byte{ 's' },
            std::byte{ 't' },
        };
        REQUIRE(segments[1].copy_from(payload.data(), payload.size()) == payload.size());
        REQUIRE(segments[0].readable_size() == 0);
        REQUIRE(segments[2].readable_size() == 0);
        std::size_t pending_read_size = 0;
        const xtd::read_result result(segments, false, pending_read_size);
        const xtd::segmented_byte_view buffer = result.buffer();
        CHECK_FALSE(result.completed());
        CHECK(buffer.size() == payload.size());
        CHECK(buffer.to_string() == "test");
        CHECK(buffer.segment_count() == 1);
        CHECK(pending_read_size == payload.size());
        while (!segments.empty()) segments.pop_front();
    }

    TEST_CASE_METHOD(CustomPoolResourceTests, "arena pool reuses buffers after wraparound", "[pipeline][custom-pool]")
    {
        xtd::data_segment_storage pool(8, 3);

        auto first = pool.acquire();
        auto second = pool.acquire();
        auto third = pool.acquire();
        CHECK(first.data() != second.data());
        CHECK(second.data() != third.data());
        CHECK(third.data() != first.data());
        CHECK(second.data() == first.data() + 8);
        CHECK(third.data() == second.data() + 8);

        pool.release(first);
        pool.release(second);
        auto reused_first = pool.acquire();
        auto reused_second = pool.acquire();
        CHECK(reused_first.data() == first.data());
        CHECK(reused_second.data() == second.data());

        pool.release(third);
        pool.release(reused_first);
        pool.release(reused_second);
    }

    TEST_CASE_METHOD(CustomPoolResourceTests, "arena pool follows FIFO allocation order", "[pipeline][custom-pool]")
    {
        xtd::data_segment_storage pool(8, 2);

        auto first = pool.acquire();
        auto second = pool.acquire();
        std::array<std::byte, 8> foreign{};
        CHECK_THROWS_AS(pool.release(second), std::invalid_argument);
        CHECK_THROWS_AS(pool.release(first.first(4)), std::invalid_argument);
        CHECK_THROWS_AS(pool.release(foreign), std::invalid_argument);
        CHECK_THROWS_AS(pool.acquire(), std::bad_alloc);
        pool.release(first);

        auto third = pool.acquire();
        CHECK(third.data() == first.data());

        pool.release(second);
        pool.release(third);
        CHECK_THROWS_AS(pool.release(third), std::invalid_argument);
    }

    TEST_CASE_METHOD(CustomPoolResourceTests, "arena pool repeatedly wraps without overlapping live slots", "[pipeline][custom-pool]")
    {
        xtd::data_segment_storage pool(3, 3);
        for (std::size_t iteration = 0; iteration < 20; ++iteration)
        {
            auto first = pool.acquire();
            auto second = pool.acquire();
            first[0] = std::byte{ 1 };
            second[0] = std::byte{ 2 };
            pool.release(first);
            auto third = pool.acquire();
            CHECK(third.data() != second.data());
            third[0] = std::byte{ 3 };
            CHECK(second[0] == std::byte{ 2 });
            pool.release(second);
            pool.release(third);
        }
    }

    TEST_CASE_METHOD(CustomPoolResourceTests, "arena pool rejects invalid dimensions", "[pipeline][custom-pool]")
    {
        CHECK_THROWS_AS(xtd::data_segment_storage(0, 1), std::invalid_argument);
        CHECK_THROWS_AS(xtd::data_segment_storage(1, 0), std::invalid_argument);
    }

    TEST_CASE_METHOD(CustomPoolResourceTests, "arena pool rejects capacity overflow", "[pipeline][custom-pool]")
    {
        const std::size_t largest_size = std::numeric_limits<std::size_t>::max();
        CHECK_THROWS_AS(xtd::data_segment_storage(largest_size, 2), std::length_error);
    }

    TEST_CASE_METHOD(CustomPoolResourceTests, "arena pool rejects exhausted allocations", "[pipeline][custom-pool]")
    {
        xtd::data_segment_storage pool(8, 1);
        auto buffer = pool.acquire();
        CHECK(buffer.size() == 8);
        CHECK_THROWS_AS(pool.acquire(), std::bad_alloc);
        pool.release(buffer);
        auto reused = pool.acquire();
        CHECK(reused.data() == buffer.data());
        pool.release(reused);
    }
} // namespace xtd_custom_pool_resource_tests

#endif
