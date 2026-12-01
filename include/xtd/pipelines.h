#ifndef XTD_PIPELINES_H
#define XTD_PIPELINES_H

// =============================================================================
// xtd/pipelines.h - byte-oriented streaming with backpressure
//
//   xtd::pipeline              shared segmented buffer (single writer / single reader)
//   xtd::pipe_writer           write / cancel / complete, with bounded backpressure
//   xtd::pipe_reader           read / try_read / advance / cancel / complete
//   xtd::read_result           read snapshot and completion/cancellation state
//   xtd::segmented_byte_view   non-owning view over the buffered segments
//   xtd::position, from_end    positions inside a segmented_byte_view
//   xtd::data_segment_storage  fixed-slot segment storage
//   xtd::pipe_utils            ingestion helpers: files and any byte_source
//                              (sockets via xtd::platform::socket_reader)
//
// Configuration macros:
//   PRINT_STATS             prints allocator statistics on destruction
//
// Dependencies: C++23 standard library only.
// Documentation: docs/pipelines.md
// =============================================================================

#include <algorithm>
#include <cassert>
#include <concepts>
#include <condition_variable>
#include <cstddef>
#include <cstring>
#include <deque>
#include <exception>
#include <fstream>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <mutex>
#include <new>
#include <optional>
#include <ranges>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <stop_token>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#ifdef PRINT_STATS
#include <print>
#endif

// =============================================================================
// position
// =============================================================================

namespace xtd
{
    struct position
    {
    public:

        explicit position(const std::size_t offset) noexcept
            : m_offset(offset)
            , found(true)
        {}

        explicit position()
            : m_offset(0)
            , found(false)
        {}

        position(const position&) noexcept = default;
        position& operator=(const position&) noexcept = default;

        [[nodiscard]]
        bool operator()() const noexcept
        {
            return found;
        }

        [[nodiscard]]
        explicit operator bool() const noexcept
        {
            return found;
        }

        [[nodiscard]]
        std::size_t sequence_offset() const noexcept
        {
            return m_offset;
        }

        [[nodiscard]]
        position operator+(const std::size_t offset) const noexcept
        {
            return position{ m_offset + offset };
        }

        [[nodiscard]]
        position operator-(const std::size_t offset) const noexcept
        {
            return position{ m_offset - offset };
        }

        // Advances this position by the given offset.
        position& operator+=(const std::size_t offset) noexcept
        {
            m_offset += offset;
            return *this;
        }

        position& operator-=(const std::size_t offset) noexcept
        {
            m_offset -= offset;
            return *this;
        }

        // Advances this position by one byte.
        position& operator++() noexcept
        {
            ++m_offset;
            return *this;
        }

        position& operator--() noexcept
        {
            --m_offset;
            return *this;
        }

        // Advances this position by one byte and returns the previous value.
        position operator++(int) noexcept
        {
            position previous = *this;
            ++(*this);
            return previous;
        }

        position operator--(int) noexcept
        {
            position previous = *this;
            --(*this);
            return previous;
        }

        [[nodiscard]]
        bool operator==(const position& rhs) const noexcept
        {
            return m_offset == rhs.m_offset;
        }

        [[nodiscard]]
        bool operator!=(const position& rhs) const noexcept
        {
            return !(*this == rhs);
        }

        [[nodiscard]]
        bool operator>(const position& rhs) const noexcept
        {
            return m_offset > rhs.m_offset;
        }

        [[nodiscard]]
        bool operator<(const position& rhs) const noexcept
        {
            return m_offset < rhs.m_offset;
        }

        [[nodiscard]]
        bool operator>=(const position& rhs) const noexcept
        {
            return m_offset >= rhs.m_offset;
        }

        [[nodiscard]]
        bool operator<=(const position& rhs) const noexcept
        {
            return m_offset <= rhs.m_offset;
        }

    private:
        std::size_t m_offset = 0;
        bool found;
    };

// =============================================================================
// segmented_byte_view
// =============================================================================

    struct read_result;
    class test_helper_segmented_byte_view;

    struct from_end {
        std::size_t m_offset;
        constexpr from_end(std::size_t offset)
            : m_offset(offset)
        {}
    };

    struct segmented_byte_view
    {
    private:
        friend struct read_result;
        friend class test_helper_segmented_byte_view;

        struct slice_range
        {
            std::size_t begin;
            std::size_t end;
        };

        using segment_span = std::span<const std::byte>;
        static constexpr std::size_t npos = std::numeric_limits<std::size_t>::max();
        struct node {
            segment_span bytes;
            std::size_t previous;
            std::size_t next;
        };

        std::shared_ptr<std::vector<node>> m_nodes;
        std::size_t m_first = npos;
        std::size_t m_last = npos;
        std::size_t m_first_offset = 0;
        std::size_t m_last_end = 0;
        std::size_t m_count = 0;
        std::size_t m_begin_offset = 0;
        std::size_t m_size = 0;

    public:
        class segment_range {
            friend struct segmented_byte_view;
            std::shared_ptr<std::vector<node>> m_nodes;
            std::size_t m_first;
            std::size_t m_last;
            std::size_t m_first_offset;
            std::size_t m_last_end;
            std::size_t m_count;

            explicit segment_range(const segmented_byte_view& view) noexcept
                : m_nodes(view.m_nodes), m_first(view.m_first), m_last(view.m_last)
                , m_first_offset(view.m_first_offset), m_last_end(view.m_last_end), m_count(view.m_count) {}
        public:
            class iterator {
                friend class segment_range;
                const segment_range* m_range = nullptr;
                std::size_t m_index = npos;
                iterator(const segment_range* range, std::size_t index) noexcept : m_range(range), m_index(index) {}
            public:
                using value_type = segment_span;
                using difference_type = std::ptrdiff_t;
                using iterator_category = std::bidirectional_iterator_tag;
                using iterator_concept = std::bidirectional_iterator_tag;
                iterator() = default;
                segment_span operator*() const noexcept {
                    const segment_span bytes = (*m_range->m_nodes)[m_index].bytes;
                    const std::size_t start = m_index == m_range->m_first ? m_range->m_first_offset : 0;
                    const std::size_t end = m_index == m_range->m_last ? m_range->m_last_end : bytes.size();
                    return bytes.subspan(start, end - start);
                }
                iterator& operator++() noexcept {
                    m_index = m_index == m_range->m_last ? npos : (*m_range->m_nodes)[m_index].next;
                    return *this;
                }
                iterator operator++(int) noexcept { auto copy = *this; ++*this; return copy; }
                iterator& operator--() noexcept {
                    m_index = m_index == npos ? m_range->m_last : (*m_range->m_nodes)[m_index].previous;
                    return *this;
                }
                iterator operator--(int) noexcept { auto copy = *this; --*this; return copy; }
                bool operator==(const iterator&) const noexcept = default;
            };
            [[nodiscard]] std::size_t size() const noexcept { return m_count; }
            [[nodiscard]] bool empty() const noexcept { return m_count == 0; }
            [[nodiscard]] iterator begin() const noexcept { return { this, m_first }; }
            [[nodiscard]] iterator end() const noexcept { return { this, npos }; }
            [[nodiscard]] auto rbegin() const noexcept { return std::make_reverse_iterator(end()); }
            [[nodiscard]] auto rend() const noexcept { return std::make_reverse_iterator(begin()); }
            [[nodiscard]] segment_span front() const noexcept { return *begin(); }
            [[nodiscard]] segment_span operator[](std::size_t index) const noexcept {
                auto it = begin();
                while (index-- != 0) ++it;
                return *it;
            }
        };

    private:
        void reserve_segments(std::size_t count) {
            if (count != 0) {
                m_nodes = std::make_shared<std::vector<node>>();
                m_nodes->reserve(count);
            }
        }

        void append_segment(segment_span item) {
            if (!m_nodes) m_nodes = std::make_shared<std::vector<node>>();
            const std::size_t index = m_nodes->size();
            m_nodes->push_back({ item, m_last, npos });
            if (m_last != npos) (*m_nodes)[m_last].next = index;
            else m_first = index;
            m_last = index;
            m_last_end = item.size();
            ++m_count;
            m_size += item.size();
        }

        [[nodiscard]]
        std::size_t end_offset() const noexcept
        {
            return m_begin_offset + m_size;
        }

        void validate_slice_range(const std::size_t slice_begin, const std::size_t slice_end) const
        {
            if (slice_begin > slice_end) {
                throw std::out_of_range("slice begin must be <= slice end");
            }

            if (!(slice_begin >= m_begin_offset && slice_begin <= end_offset())) {
                throw std::out_of_range("slice begin is out of range");
            }

            if (!(slice_end >= m_begin_offset && slice_end <= end_offset())) {
                throw std::out_of_range("slice end is out of range");
            }
        }

        void validate_relative_slice(const std::size_t begin_offset, const std::size_t size) const
        {
            if (begin_offset > m_size) {
                throw std::out_of_range("slice begin offset is out of range");
            }

            if (size > m_size - begin_offset) {
                throw std::out_of_range("slice size is out of range");
            }
        }

        [[nodiscard]]
        slice_range resolve_slice_range(const position& end) const
        {
            return {
                m_begin_offset,
                end.sequence_offset()
            };
        }

        [[nodiscard]]
        slice_range resolve_slice_range(const position& begin, const position& end) const
        {
            return {
                begin.sequence_offset(),
                end.sequence_offset()
            };
        }

        [[nodiscard]]
        slice_range resolve_slice_range(const std::size_t begin_offset, const position& end) const
        {
            if (begin_offset > m_size) {
                throw std::out_of_range("slice begin offset is out of range");
            }

            return {
                m_begin_offset + begin_offset,
                end.sequence_offset()
            };
        }

        [[nodiscard]]
        slice_range resolve_slice_range(const std::size_t begin_offset, const std::size_t size) const
        {
            validate_relative_slice(begin_offset, size);

            const std::size_t absolute_begin = m_begin_offset + begin_offset;
            return {
                absolute_begin,
                absolute_begin + size
            };
        }

        void slice_in_place_absolute(const slice_range& range)
        {
            validate_slice_range(range.begin, range.end);
            std::size_t skip = range.begin - m_begin_offset;
            std::size_t remaining = range.end - range.begin;
            const std::size_t slice_size = remaining;
            std::size_t first = npos;
            std::size_t last = npos;
            std::size_t first_offset = 0;
            std::size_t last_end = 0;
            std::size_t count = 0;
            for (std::size_t index = m_first; index != npos && remaining != 0; index = (*m_nodes)[index].next) {
                const auto bytes = (*m_nodes)[index].bytes;
                const std::size_t start = index == m_first ? m_first_offset : 0;
                const std::size_t end = index == m_last ? m_last_end : bytes.size();
                const std::size_t available = end - start;
                if (skip >= available) {
                    skip -= available;
                    continue;
                }
                const std::size_t offset = start + skip;
                const std::size_t taken = std::min(remaining, end - offset);
                if (count == 0) {
                    first = index;
                    first_offset = offset;
                }
                last = index;
                last_end = offset + taken;
                ++count;
                remaining -= taken;
                skip = 0;
            }
            if (slice_size == 0) m_nodes.reset();
            m_first = first;
            m_last = last;
            m_first_offset = first_offset;
            m_last_end = last_end;
            m_count = count;
            m_begin_offset = range.begin;
            m_size = slice_size;
        }

        explicit segmented_byte_view(const segmented_byte_view& source, const slice_range& range)
            : segmented_byte_view(source)
        {
            slice_in_place_absolute(range);
        }

        explicit segmented_byte_view(std::vector<std::span<const std::byte>>&& segments)
        {
            reserve_segments(segments.size());
            for (const auto item : segments) append_segment(item);
        }

        explicit segmented_byte_view() = default;

    public:
        [[nodiscard]]
        position begin() const noexcept
        {
            return position{ m_begin_offset };
        }

        [[nodiscard]]
        position end() const noexcept
        {
            return position{ end_offset() };
        }

        [[nodiscard]]
        bool is_single_segment() const noexcept
        {
            return m_count == 1;
        }

        [[nodiscard]]
        std::size_t size() const noexcept
        {
            return m_size;
        }

        [[nodiscard]]
        bool empty() const noexcept
        {
            return m_size == 0;
        }

        [[nodiscard]]
        std::size_t segment_count() const noexcept
        {
            return m_count;
        }

        [[nodiscard]]
        segment_range segments() const noexcept
        {
            return segment_range{ *this };
        }

        [[nodiscard]]
        segmented_byte_view slice(const position& end) const
        {
            return segmented_byte_view{ *this, resolve_slice_range(end) };
        }

        [[nodiscard]]
        segmented_byte_view slice(const position& begin, const position& end) const
        {
            return segmented_byte_view{ *this, resolve_slice_range(begin, end) };
        }

        [[nodiscard]]
        segmented_byte_view slice(const std::size_t begin_offset, const position& end) const
        {
            return segmented_byte_view{ *this, resolve_slice_range(begin_offset, end) };
        }

        [[nodiscard]]
        segmented_byte_view slice(const std::size_t begin_offset, const std::size_t size) const
        {
            return segmented_byte_view{ *this, resolve_slice_range(begin_offset, size) };
        }

        void slice_in_place(const position& end)
        {
            slice_in_place_absolute(resolve_slice_range(end));
        }

        void slice_in_place(const position& begin, const position& end)
        {
            slice_in_place_absolute(resolve_slice_range(begin, end));
        }

        void slice_in_place(const std::size_t begin_offset, const position& end)
        {
            slice_in_place_absolute(resolve_slice_range(begin_offset, end));
        }

        void slice_in_place(const std::size_t begin_offset, const std::size_t size)
        {
            slice_in_place_absolute(resolve_slice_range(begin_offset, size));
        }

        const std::byte& operator[](const xtd::from_end& from_end) const
        {
            if (!(from_end.m_offset > 0 && from_end.m_offset <= m_size)) {
                throw std::out_of_range("from_end offset is out of range");
            }

            std::size_t remaining = from_end.m_offset - 1;
            const auto range = segments();
            for (auto iterator = range.rbegin(); iterator != range.rend(); ++iterator) {
                const std::span<const std::byte>& segment = *iterator;

                if (remaining < segment.size()) {
                    return segment[segment.size() - 1 - remaining];
                }

                remaining -= segment.size();
            }

            std::unreachable();
        }

        const std::byte& operator[](const position& pos) const
        {
            const std::size_t absolute_offset = pos.sequence_offset();

            if (!(absolute_offset >= m_begin_offset && absolute_offset < end_offset())) {
                throw std::out_of_range("position is out of range");
            }

            return (*this)[absolute_offset - m_begin_offset];
        }

        const std::byte& operator[](const std::size_t index) const
        {
            if (index >= m_size) {
                throw std::out_of_range("index is out of range");
            }

            std::size_t segment_begin = 0;

            for (const std::span<const std::byte>& segment : segments()) {
                const std::size_t segment_end = segment_begin + segment.size();

                if (index < segment_end) {
                    return segment[index - segment_begin];
                }

                segment_begin = segment_end;
            }

            std::unreachable();
        }

        [[nodiscard]]
        position position_of(const std::byte value) const
        {
            if (m_size == 0) {
                return position{};
            }

            const unsigned char target = std::to_integer<unsigned char>(value);

            std::size_t offset = m_begin_offset;
            for (const std::span<const std::byte>& segment : segments()) {
                const void* found = std::memchr(segment.data(), target, segment.size());
                if (found != nullptr) {
                    return position{
                        offset + static_cast<std::size_t>(static_cast<const std::byte*>(found) - segment.data())
                    };
                }

                offset += segment.size();
            }

            return position{};
        }

        [[nodiscard]]
        position position_of(const char value) const
        {
            return position_of(static_cast<std::byte>(value));
        }

        [[nodiscard]]
        position position_of_any(const std::span<const std::byte> values) const
        {
            if (values.empty()) {
                return position{};
            }

            if (values.size() == 1) {
                return position_of(values[0]);
            }

            std::size_t segment_begin = m_begin_offset;
            for (const std::span<const std::byte>& segment : segments()) {
                const auto found = std::ranges::find_first_of(segment, values);

                if (found != segment.end()) {
                    const auto distance = static_cast<std::size_t>(
                        std::ranges::distance(segment.begin(), found));

                    return position{ segment_begin + distance };
                }

                segment_begin += segment.size();
            }

            return position{};
        }

        [[nodiscard]]
        position position_of_any(const std::string_view values) const
        {
            return position_of_any(std::span<const char>(values.data(), values.size()));
        }

        [[nodiscard]]
        position position_of_any(const std::span<const char> values) const
        {
            return position_of_any(std::span<const std::byte>(reinterpret_cast<const std::byte*>(values.data()), values.size()));
        }

        // Use with caution for large sequences or consider copying to a contiguous buffer first. (benchmark it)
        // This is ok when is_single_segment() is true, but for multiple segments, it will be slow.
        [[nodiscard]]
        position position_of_sequence(const std::span<const std::byte> sequence) const
        {
            if (sequence.empty() || sequence.size() > m_size) {
                return position{};
            }

            if (sequence.size() == 1) {
                return position_of(sequence.front());
            }

            std::size_t segment_offset = 0;
            const auto range = segments();
            for (auto current = range.begin(); current != range.end(); ++current) {
                const auto segment = *current;
                if (const auto found = std::ranges::search(segment, sequence); !found.empty()) {
                    return position{ m_begin_offset + segment_offset
                        + static_cast<std::size_t>(found.begin() - segment.begin()) };
                }

                const std::size_t tail_size = std::min(segment.size(), sequence.size() - 1);
                for (std::size_t start = segment.size() - tail_size; start < segment.size(); ++start) {
                    auto probe = current;
                    std::size_t probe_offset = start;
                    std::size_t matched = 0;
                    while (probe != range.end() && matched < sequence.size()) {
                        const auto bytes = (*probe).subspan(probe_offset);
                        const std::size_t count = std::min(bytes.size(), sequence.size() - matched);
                        if (!std::ranges::equal(bytes.first(count), sequence.subspan(matched, count))) break;
                        matched += count;
                        ++probe;
                        probe_offset = 0;
                    }
                    if (matched == sequence.size()) return position{ m_begin_offset + segment_offset + start };
                }
                segment_offset += segment.size();
            }

            return position{};
        }

        [[nodiscard]]
        position position_of_sequence(const std::string_view sequence) const {

            return position_of_sequence(std::span<const std::byte>(
                reinterpret_cast<const std::byte*>(sequence.data()),
                sequence.size()
            ));
        }

        [[nodiscard]]
        std::size_t copy_to(std::span<std::byte> destination) const noexcept
        {
            const std::size_t target_size = std::min(destination.size(), m_size);

            if (target_size == 0) {
                return 0;
            }

            if (is_single_segment()) {
                std::memmove(destination.data(), first_segment().data(), target_size);
                return target_size;
            }

            std::size_t copied = 0;
            for (const std::span<const std::byte>& segment : segments()) {
                if (copied == target_size) {
                    break;
                }

                const std::size_t chunk_size = std::min(segment.size(), target_size - copied);

                if (chunk_size != 0) {
                    std::memmove(destination.data() + copied, segment.data(), chunk_size);
                }

                copied += chunk_size;
            }

            return copied;
        }

        // Copies bytes into a pointer and size buffer.
        [[nodiscard]]
        std::size_t copy_to(std::byte* destination, const std::size_t destination_size) const
        {
            if (!(destination != nullptr || destination_size == 0)) {
                throw std::invalid_argument(
                    "destination must not be null when destination_size > 0");
            }

            return copy_to(std::span<std::byte>{ destination, destination_size});
        }

        // Copies bytes into an existing vector.
        [[nodiscard]]
        std::size_t copy_to(std::vector<std::byte>& destination) const noexcept
        {
            if (destination.empty()) return 0;
            return copy_to(std::span<std::byte>{destination});
        }

        // Copies the complete view into a trivially copyable value.
        template <typename T>
            requires (std::is_trivially_copyable_v<T> && !std::is_convertible_v<T, std::string_view>)
        [[nodiscard]]
        bool copy_to(T& destination) const
        {
            const std::size_t destination_size = sizeof(T);
            if (destination_size > m_size) {
                throw std::out_of_range(
                    "buffer size is smaller than the size of the destination type");
            }

            return copy_to(std::as_writable_bytes(std::span<T, 1>{&destination, 1})) == destination_size;
        }

        std::span<const std::byte> first_segment() const noexcept
        {
            if (empty()) return {};
            const auto bytes = (*m_nodes)[m_first].bytes;
            const std::size_t end = m_first == m_last ? m_last_end : bytes.size();
            return bytes.subspan(m_first_offset, end - m_first_offset);
        }

        [[nodiscard]]

        std::string_view as_string_view() const
        {
            if (!is_single_segment()) {
                throw std::logic_error(
                    "buffer must be a single segment to convert to string_view");
            }
            return std::string_view{ reinterpret_cast<const char*>(first_segment().data()), m_size };
        }

        [[nodiscard]]
        std::string to_string() const
        {
            if (empty()) return {};

            if (is_single_segment()) {
                return std::string{ reinterpret_cast<const char*>(first_segment().data()), m_size };
            }

            std::string result;
            result.reserve(m_size);
            for (const std::span<const std::byte>& segment : segments()) {
                result.append(reinterpret_cast<const char*>(segment.data()), segment.size());
            }

            return result;
        }
    };

// =============================================================================
// data_segment_storage
// =============================================================================

    class data_segment_storage final
    {
    private:
        const std::size_t m_segment_size;
        const std::size_t m_max_pool_size;
        const std::size_t m_total_size;

        std::byte* const m_storage;
        std::byte* const m_end;

        std::byte* m_head;
        std::byte* m_tail;

        std::size_t m_active_buffers{ 0 };

#ifdef PRINT_STATS
        std::size_t m_total_allocations{ 0 };
        std::size_t m_total_deallocations{ 0 };
        std::size_t m_reused_buffers{ 0 };
        std::size_t m_failed_allocations{ 0 };
        std::size_t m_peak_active_buffers{ 0 };
#endif

        [[nodiscard]]
        static std::size_t calculate_total_size(const std::size_t buffer_size, const std::size_t max_pool_size)
        {
            if (buffer_size == 0 || max_pool_size == 0) {
                throw std::invalid_argument("arena buffer size and capacity must be > 0");
            }
            if (max_pool_size > std::numeric_limits<std::size_t>::max() / buffer_size) {
                throw std::length_error("arena size exceeds size_t");
            }
            return buffer_size * max_pool_size;
        }

        [[nodiscard]]
        std::byte* advance(std::byte* pointer) const noexcept
        {
            pointer += m_segment_size;
            if (pointer == m_end) {
                return m_storage;
            }
            return pointer;
        }

    public:
        [[nodiscard]]
        std::span<std::byte> acquire()
        {
            if (m_active_buffers == m_max_pool_size) {
#ifdef PRINT_STATS
                ++m_failed_allocations;
#endif
                throw std::bad_alloc{};
            }

            std::byte* const buffer = m_head;
            m_head = advance(m_head);
            ++m_active_buffers;

#ifdef PRINT_STATS
            ++m_total_allocations;

            if (m_total_allocations > m_max_pool_size) {
                ++m_reused_buffers;
            }

            m_peak_active_buffers =
                std::max(m_peak_active_buffers, m_active_buffers);
#endif

            return { buffer, m_segment_size };
        }

        void release(std::span<std::byte> slot)
        {
            if (m_active_buffers == 0 || slot.data() != m_tail || slot.size() != m_segment_size) {
                throw std::invalid_argument("arena slots must be released in allocation order");
            }
            m_tail = advance(m_tail);
            --m_active_buffers;

#ifdef PRINT_STATS
            ++m_total_deallocations;
#endif
        }

        data_segment_storage(const data_segment_storage&) = delete;
        data_segment_storage& operator=(const data_segment_storage&) = delete;

        data_segment_storage(data_segment_storage&&) = delete;
        data_segment_storage& operator=(data_segment_storage&&) = delete;

        explicit data_segment_storage(const std::size_t buffer_size, const std::size_t max_pool_size)
            : m_segment_size{ buffer_size }
            , m_max_pool_size{ max_pool_size }
            , m_total_size{ calculate_total_size(buffer_size, max_pool_size) }
            , m_storage{ static_cast<std::byte*>(::operator new(m_total_size)) }
            , m_end{ m_storage + m_total_size }
            , m_head{ m_storage }
            , m_tail{ m_storage }
        {}

        ~data_segment_storage()
        {
#ifdef PRINT_STATS
            try {
                std::println("data_segment_storage usage:");
                std::println(
                    "  buffer size:         {}",
                    m_segment_size);
                std::println(
                    "  arena capacity:      {}",
                    m_max_pool_size);
                std::println(
                    "  arena bytes:         {}",
                    m_total_size);
                std::println(
                    "  total allocations:   {}",
                    m_total_allocations);
                std::println(
                    "  total deallocations: {}",
                    m_total_deallocations);
                std::println(
                    "  reused buffers:      {}",
                    m_reused_buffers);
                std::println(
                    "  failed allocations:  {}",
                    m_failed_allocations);
                std::println(
                    "  peak active:         {}",
                    m_peak_active_buffers);
                std::println(
                    "  active at shutdown:  {}",
                    m_active_buffers);
            }
            catch (...) {
            }
#endif

            assert(m_active_buffers == 0);
            ::operator delete(m_storage);
        }
    };

// =============================================================================
// data_segment (internal storage unit)
// =============================================================================

    struct data_segment
    {
    private:
        data_segment_storage& m_resource;
        const std::span<std::byte> m_buffer;
        std::span<std::byte> m_writable_span;
        std::span<const std::byte> m_readable_span;

    public:
        explicit data_segment(data_segment_storage& resource)
            : m_resource{ resource }
            , m_buffer{ resource.acquire() }
            , m_writable_span{ m_buffer }
            , m_readable_span{ m_buffer.data(), std::size_t{ 0 } }
        {}

        ~data_segment()
        {
            m_resource.release(m_buffer);
        }

        data_segment(const data_segment&) = delete;
        data_segment& operator=(const data_segment&) = delete;

        data_segment(data_segment&&) = delete;
        data_segment& operator=(data_segment&&) = delete;

        [[nodiscard]]
        std::size_t capacity() const noexcept
        {
            return m_buffer.size();
        }

        [[nodiscard]]
        std::size_t readable_size() const noexcept
        {
            return m_readable_span.size();
        }

        [[nodiscard]]
        std::span<const std::byte> readable_bytes() const noexcept
        {
            return m_readable_span;
        }

        [[nodiscard]]
        std::size_t writable_size() const noexcept
        {
            return m_writable_span.size();
        }

        [[nodiscard]]
        std::span<std::byte> writable_bytes() noexcept
        {
            return m_writable_span;
        }

        void advance_read(const std::size_t size)
        {
            if (size > m_readable_span.size()) {
                throw std::out_of_range{
                    "consume size exceeds readable size"
                };
            }

            m_readable_span = m_readable_span.subspan(size);
        }

        [[nodiscard]]
        bool full() const noexcept
        {
            return m_writable_span.empty();
        }

        [[nodiscard]]
        std::size_t copy_from(const std::byte* const source, const std::size_t size) noexcept
        {
            const std::size_t to_copy_size = std::min(m_writable_span.size(), size);
            std::memcpy(m_writable_span.data(), source, to_copy_size);
            m_readable_span = { m_readable_span.data(), m_readable_span.size() + to_copy_size };
            m_writable_span = m_writable_span.subspan(to_copy_size);
            return to_copy_size;
        }
    };

// =============================================================================
// read_result
// =============================================================================

    struct read_result
    {
    private:
        segmented_byte_view m_buffer;
        bool m_completed;
        bool m_cancelled;

        static segmented_byte_view make_readable_view(const std::deque<data_segment>& segments)
        {
            segmented_byte_view result;
            for (const data_segment& segment : segments) {
                if (segment.readable_size() != 0) {
                    if (result.empty()) result.reserve_segments(segments.size());
                    result.append_segment(segment.readable_bytes());
                }
            }
            return result;
        }

    public:
        explicit read_result(const std::deque<data_segment>& segments, bool completed, std::size_t& pending_read_size, bool cancelled = false)
            : m_buffer(make_readable_view(segments))
            , m_completed(completed)
            , m_cancelled(cancelled)
        {
            pending_read_size = m_buffer.size();
        }

        explicit read_result(bool cancelled)
            : m_buffer{}
            , m_completed(false)
            , m_cancelled(cancelled)
        {}

        read_result() = delete;
        read_result(const read_result&) = delete;
        read_result& operator=(const read_result&) = delete;
        read_result(read_result&&) noexcept = default;

        explicit constexpr operator bool() const noexcept
        {
            return !m_cancelled;
        }

        [[nodiscard]]
        const segmented_byte_view& buffer() const noexcept
        {
            return m_buffer;
        }

        [[nodiscard]]
        bool completed() const noexcept
        {
            return m_completed;
        }

        [[nodiscard]]
        bool cancelled() const noexcept
        {
            return m_cancelled;
        }
    };

// =============================================================================
// pipeline
// =============================================================================

    struct pipe_options {
        std::size_t buffer_size = 1024 * 4;
        std::size_t resume_writer_threshold = 1024 * 32;
        std::size_t pause_writer_threshold = 1024 * 128;
    };

    class pipeline
    {
    private:
        friend class pipe_writer;
        friend class pipe_reader;

        struct data_available_predicate
        {
            const pipeline& m_pipeline;
            const std::size_t& m_min_size;

            [[nodiscard]]
            bool operator()() const noexcept
            {
                return m_pipeline.m_writer_completed || m_pipeline.m_reader_completed
                    || m_pipeline.m_cancel_pending_read
                    || (m_pipeline.m_writer_waiting && m_pipeline.m_writer_paused)
                    || (m_pipeline.m_buffered_size > m_pipeline.m_examined_size
                        && (m_min_size == 0 || m_pipeline.m_buffered_size >= m_min_size));
            }
        };
        struct space_available_predicate
        {
            const pipeline& m_pipeline;

            [[nodiscard]]
            bool operator()() const noexcept
            {
                return !m_pipeline.m_writer_paused || m_pipeline.m_cancel_pending_write;
            }
        };

        // Larger/aligned objects first.
        data_segment_storage m_allocator;
        std::deque<data_segment> m_segments{};

        mutable std::mutex m_mutex{};
        mutable std::condition_variable_any m_data_available{};
        mutable std::condition_variable_any m_space_available{};

        const std::size_t m_pause_writer_threshold;
        const std::size_t m_resume_writer_threshold;

        std::size_t m_buffer_size = 0;
        std::size_t m_buffered_size = 0;
        std::size_t m_actual_buffered_size = 0;
        std::size_t m_examined_size = 0;
        std::size_t m_pending_read_size = 0;

        bool m_reader_waiting = false;
        bool m_has_pending_read = false;
        bool m_writer_completed = false;
        bool m_reader_completed = false;
        bool m_writer_paused = false;
        bool m_writer_waiting = false;
        bool m_cancel_pending_read = false;
        bool m_cancel_pending_write = false;
        std::exception_ptr m_writer_error;
        std::exception_ptr m_reader_error;
        std::size_t m_active_reads = 0;
        std::size_t m_active_writes = 0;

        // Examined bytes still occupy the fixed arena until consumed.
        bool should_resume_writer() const noexcept
        {
            return m_buffered_size <= m_resume_writer_threshold
                && writer_available_capacity() != 0;
        }

        [[nodiscard]]
        bool has_writable_tail() const noexcept
        {
            return !m_segments.empty() && !m_segments.back().full();
        }

        [[nodiscard]]
        std::size_t segment_allocation_capacity() const noexcept
        {
            return m_actual_buffered_size < m_pause_writer_threshold
                ? m_pause_writer_threshold - m_actual_buffered_size
                : 0;
        }

        [[nodiscard]]
        std::size_t writer_available_capacity() const noexcept
        {
            if (has_writable_tail()) {
                return m_segments.back().writable_size();
            }

            return segment_allocation_capacity() >= m_buffer_size
                ? m_buffer_size
                : 0;
        }

        [[nodiscard]]
        bool should_pause_writer() const noexcept
        {
            return !has_writable_tail()
                && segment_allocation_capacity() < m_buffer_size;
        }

        bool is_any_completed() const noexcept
        {
            return m_writer_completed || m_reader_completed;
        }

        void check_read_state() const
        {
            if (m_has_pending_read || m_active_reads != 0) {
                throw std::logic_error("advance(consumed, examined) must be called before the next read");
            }
            if (m_reader_completed) {
                throw std::logic_error("pipeline reader is completed");
            }
        }

        read_result make_read_result()
        {
            if (m_writer_error) {
                std::rethrow_exception(m_writer_error);
            }
            const bool cancelled = std::exchange(m_cancel_pending_read, false);
            read_result result(m_segments, m_writer_completed, m_pending_read_size, cancelled);
            m_has_pending_read = true;
            return result;
        }

        read_result read_at_least(const std::size_t min_size, std::stop_token stop_token)
        {
            std::unique_lock lock{ m_mutex };
            check_read_state();
            if (!m_writer_completed && min_size > (m_pause_writer_threshold / m_buffer_size) * m_buffer_size) {
                throw std::length_error("minimum read size exceeds pipeline capacity");
            }

            ++m_active_reads;
            struct read_guard {
                std::size_t& count;
                ~read_guard() { --count; }
            } guard{ m_active_reads };

            m_reader_waiting = true;
            m_data_available.wait(lock, stop_token, data_available_predicate{ *this, min_size });
            m_reader_waiting = false;

            if (m_reader_completed) {
                throw std::logic_error("pipeline reader is completed");
            }
            if (stop_token.stop_requested()) {
                return read_result(true);
            }
            if (!m_writer_completed && !m_cancel_pending_read
                && !(m_buffered_size > m_examined_size
                    && (min_size == 0 || m_buffered_size >= min_size))) {
                m_examined_size = 0;
                throw std::length_error("read cannot progress within pipeline capacity; consume buffered data");
            }
            return make_read_result();
        }

        std::optional<read_result> try_read()
        {
            std::scoped_lock lock{ m_mutex };
            check_read_state();
            if (!m_writer_completed && !m_cancel_pending_read && m_buffered_size <= m_examined_size) {
                return std::nullopt;
            }
            return make_read_result();
        }

        void advance(const position& consumed, const position& examined)
        {
            const std::size_t consumed_offset = consumed.sequence_offset();
            const std::size_t examined_offset = examined.sequence_offset();

            if (consumed_offset > examined_offset) {
                throw std::invalid_argument("consumed must be <= examined");
            }

            std::unique_lock lock{ m_mutex };

            if (m_reader_completed) {
                throw std::logic_error("pipeline reader is completed");
            }

            if (!m_has_pending_read) {
                throw std::logic_error("advance called without a pending read");
            }

            if (examined_offset > m_pending_read_size) {
                throw std::out_of_range(
                    "examined exceeds the most recent read buffer length");
            }

            const bool was_paused = m_writer_paused;
            std::size_t remaining_consumed = consumed_offset;

            while (remaining_consumed > 0) {
                data_segment& head = m_segments.front();
                const std::size_t readable_size = head.readable_size();

                if (remaining_consumed < readable_size) {
                    head.advance_read(remaining_consumed);
                    m_buffered_size -= remaining_consumed;
                    break;
                }

                m_segments.pop_front();

                remaining_consumed -= readable_size;
                m_buffered_size -= readable_size;
                m_actual_buffered_size -= m_buffer_size;
            }

            m_examined_size = examined_offset - consumed_offset;

            if (m_writer_paused && should_resume_writer()) {
                m_writer_paused = false;
            }

            m_pending_read_size = 0;
            m_has_pending_read = false;

            const bool notify = (was_paused && !m_writer_paused);
            lock.unlock();
            if (notify) {
                m_space_available.notify_one();
            }
        }

        data_segment& get_segment() {
            if (m_segments.empty() || m_segments.back().full()) {
                m_segments.emplace_back(m_allocator);
                m_actual_buffered_size += m_buffer_size;
            }
            return m_segments.back();
        }

        std::size_t write(std::span<const std::byte> data, std::stop_token stop_token)
        {
            if (data.size() == 0) {
                return 0;
            }

            std::size_t copied = 0;
            {
                std::scoped_lock lock{ m_mutex };
                ++m_active_writes;
            }
            struct write_guard {
                pipeline& state;
                ~write_guard() {
                    std::scoped_lock lock{ state.m_mutex };
                    --state.m_active_writes;
                }
            } guard{ *this };

            while (!data.empty()) {
                bool notify_data_available = false;

                std::unique_lock lock{ m_mutex };
                if (m_reader_error) {
                    std::rethrow_exception(m_reader_error);
                }
                if (is_any_completed()) {
                    throw std::logic_error("pipeline is completed");
                }
                if (m_writer_paused && !m_cancel_pending_write && !stop_token.stop_requested()) {
                    m_writer_waiting = true;
                    m_data_available.notify_one();
                    m_space_available.wait(lock, stop_token, space_available_predicate{ *this });
                    m_writer_waiting = false;
                }
                if (m_reader_error) {
                    std::rethrow_exception(m_reader_error);
                }
                if (is_any_completed()) {
                    throw std::logic_error("pipeline is completed");
                }
                if (stop_token.stop_requested() || std::exchange(m_cancel_pending_write, false)) {
                    return copied;
                }

                while (!data.empty() && !m_writer_paused) {
                    if (is_any_completed()) {
                        throw std::logic_error("pipeline is completed");
                    }

                    if (stop_token.stop_requested()) {
                        lock.unlock();
                        if (notify_data_available) {
                            m_data_available.notify_one();
                        }
                        return copied;
                    }

                    const std::size_t available_capacity = writer_available_capacity();

                    if (available_capacity == 0) {
                        m_writer_paused = true;
                        break;
                    }

                    const std::size_t requested_size = std::min(data.size(), available_capacity);
                    const std::size_t copy_size = get_segment().copy_from(data.data(), requested_size);

                    data = data.subspan(copy_size);
                    m_buffered_size += copy_size;
                    copied += copy_size;

                    if (m_reader_waiting) {
                        notify_data_available = true;
                    }

                    if (should_pause_writer()) {
                        m_writer_paused = true;
                        notify_data_available = m_reader_waiting;
                    }
                }

                lock.unlock();
                if (notify_data_available) {
                    m_data_available.notify_one();
                }
            }

            return copied;
        }

        void complete_writer(std::exception_ptr error = {}) {
            {
                std::scoped_lock lock(m_mutex);
                if (!m_writer_completed) {
                    m_writer_error = std::move(error);
                    m_writer_completed = true;
                }
                m_writer_paused = false;
            }

            m_data_available.notify_all();
            m_space_available.notify_all();
        }

        void complete_reader(std::exception_ptr error = {}) {
            {
                std::scoped_lock lock{ m_mutex };
                if (!m_reader_completed) {
                    m_reader_error = std::move(error);
                    m_reader_completed = true;
                }
                m_has_pending_read = false;
                m_writer_paused = false;
                m_pending_read_size = 0;
                m_buffered_size = 0;
                m_examined_size = 0;
            }

            m_space_available.notify_all();
            m_data_available.notify_all();
        }

        void cancel_read() {
            {
                std::scoped_lock lock{ m_mutex };
                m_cancel_pending_read = true;
            }
            m_data_available.notify_all();
        }

        void cancel_write() {
            {
                std::scoped_lock lock{ m_mutex };
                m_cancel_pending_write = true;
            }
            m_space_available.notify_all();
        }

        // ----- ctor validation helpers -----
        struct validated_options_tag
        {};

        struct validated_options
        {
            std::size_t buffer_size;
            std::size_t pause_writer_threshold;
            std::size_t resume_writer_threshold;
            std::size_t max_pooled_segments;
        };

        [[nodiscard]]
        static validated_options validate_options(const pipe_options& options)
        {
            if (options.buffer_size == 0) {
                throw std::invalid_argument("buffer_size must be > 0");
            }

            if (options.pause_writer_threshold < options.buffer_size) {
                throw std::invalid_argument("pause_writer_threshold must be >= buffer_size");
            }

            if (options.resume_writer_threshold > options.pause_writer_threshold) {
                throw std::invalid_argument(
                    "resume_writer_threshold must be <= pause_writer_threshold");
            }

            const std::size_t max_pooled_segments =
                options.pause_writer_threshold / options.buffer_size;

            return {
                .buffer_size = options.buffer_size,
                .pause_writer_threshold = options.pause_writer_threshold,
                .resume_writer_threshold = options.resume_writer_threshold,
                .max_pooled_segments = max_pooled_segments,
            };
        }

        explicit pipeline(const validated_options& options, validated_options_tag)
            : m_allocator(options.buffer_size, options.max_pooled_segments)
            , m_pause_writer_threshold(options.pause_writer_threshold)
            , m_resume_writer_threshold(options.resume_writer_threshold)
            , m_buffer_size(options.buffer_size)
        {}

    public:
        pipeline(const pipeline&) = delete;
        pipeline& operator=(const pipeline&) = delete;
        pipeline(pipeline&&) = delete;
        pipeline& operator=(pipeline&&) = delete;

        ~pipeline() {
            complete_writer();
            complete_reader();
            while (!m_segments.empty()) {
                m_segments.pop_front();
            }
        }

        explicit pipeline(pipe_options options = {})
            : pipeline(validate_options(options), validated_options_tag{})
        {}

        void reset()
        {
            std::scoped_lock lock{ m_mutex };
            if (!m_writer_completed || !m_reader_completed || m_active_reads != 0 || m_active_writes != 0) {
                throw std::logic_error("both endpoints must be completed and operations finished before reset");
            }
            while (!m_segments.empty()) {
                m_segments.pop_front();
            }
            m_buffered_size = 0;
            m_actual_buffered_size = 0;
            m_examined_size = 0;
            m_pending_read_size = 0;
            m_reader_waiting = false;
            m_has_pending_read = false;
            m_writer_completed = false;
            m_reader_completed = false;
            m_writer_paused = false;
            m_writer_waiting = false;
            m_cancel_pending_read = false;
            m_cancel_pending_write = false;
            m_writer_error = {};
            m_reader_error = {};
        }
    };

// =============================================================================
// pipe_writer
// =============================================================================

    class pipe_writer {
    private:
        pipeline& m_state;

    public:
        explicit pipe_writer(pipeline& state)  noexcept
            : m_state(state)
        {}

        // Writes binary data into the pipeline.
        // data: Pointer to the bytes to write.
        // length: Number of bytes to write.
        std::size_t write(const std::byte* data, std::size_t length, std::stop_token stop_token = {})
        {
            if (data == nullptr && length > 0) {
                return 0;
            }
            return m_state.write(std::span<const std::byte>{data, length}, stop_token);
        }

        // Writes a trivially copyable value into the pipeline.
        // T: The value type.
        // value: The value to write.
        template <typename T>
            requires (std::convertible_to<const T&, std::string_view> || std::is_trivially_copyable_v<T>)
        std::size_t write(const T& value, std::stop_token stop_token = {})
        {
            if constexpr (std::convertible_to<const T&, std::string_view>)
            {
                std::string_view strView = static_cast<std::string_view>(value);
                return m_state.write(std::as_bytes(std::span{ strView.data(), strView.size() }), stop_token);
            }
            else
            {
                return m_state.write(std::as_bytes(std::span<const T>{&value, 1}), stop_token);
            }
        }

        void cancel_pending_write()
        {
            m_state.cancel_write();
        }

        // Marks the writer as complete and wakes waiting readers.
        void complete(std::exception_ptr error = {})
        {
            m_state.complete_writer(std::move(error));
        }
    };

// =============================================================================
// pipe_reader
// =============================================================================

    class pipe_reader
    {
    private:
        pipeline& m_state;

    public:
        explicit pipe_reader(pipeline& state) noexcept
            : m_state(state)
        {}

        // Reads currently available data from the pipeline.
        // Returns a read result containing the buffer and completion status.
        read_result read(std::stop_token stop_token = {}) const
        {
            return m_state.read_at_least(0, stop_token);
        }

        // Reads at least min_size bytes from the pipeline, blocking until available or completed.
        // min_size: Minimum number of bytes to read.
        // Returns a read result containing the buffer and completion status.
        read_result read_at_least(const std::size_t min_size, std::stop_token stop_token = {}) const {
            return m_state.read_at_least(min_size, stop_token);
        }

        [[nodiscard]]
        std::optional<read_result> try_read() const {
            return m_state.try_read();
        }

        void cancel_pending_read() {
            m_state.cancel_read();
        }

        // Advances the reader by consumed and examined positions from the most recent read buffer.
        // consumed: The position up to which data has been consumed.
        // examined: The position up to which data has been examined.
        void advance(const position& consumed, const position& examined) {
            m_state.advance(consumed, examined);
        }

        // Advances the reader by a single position for both consumed and examined.
        // consumed: The position treated as both consumed and examined.
        void advance(const position& consumed) {
            m_state.advance(consumed, consumed);
        }

        // Advances the reader using the sequence boundaries as consumed and examined positions.
        // sequence: The sequence whose begin/end define consumed/examined.
        void advance(const segmented_byte_view& sequence) {
            m_state.advance(sequence.begin(), sequence.end());
        }

        // Completes the reader, clears buffered state, and wakes waiting writers/readers.
        void complete(std::exception_ptr error = {}) {
            m_state.complete_reader(std::move(error));
        }
    };

// =============================================================================
// pipe_utils
// =============================================================================

    // A readable byte stream: reads up to `size` bytes into `buffer` and returns the number of bytes
    // read (> 0), 0 at end of stream, or a negative value on error.
    template<typename Source>
    concept byte_source =
        std::move_constructible<Source> &&
        std::invocable<Source&, std::byte*, std::size_t>&&
        std::convertible_to<std::invoke_result_t<Source&, std::byte*, std::size_t>, std::ptrdiff_t>;

    struct pipe_utils
    {
        // Starts a background thread that copies file bytes into the given pipeline writer and completes the writer.
        // path: Path to the source file.
        // writer: Destination pipeline writer.
        // chunkSize: Read chunk size in bytes.
        // Returns a joinable thread performing the file copy.
        static std::thread threaded_copy_file_from_path(const std::string& path, pipe_writer& writer, const std::size_t chunkSize = 4096) {
            if (chunkSize == 0) {
                throw std::invalid_argument("chunk size must be greater than zero");
            }

            {
                std::ifstream probe(path, std::ios::binary);
                if (!probe) {
                    throw std::ios_base::failure("failed to open file");
                }
            }

            return std::thread([path, &writer, chunkSize]() {
                try {
                    std::ifstream in(path, std::ios::binary);
                    if (!in) {
                        throw std::ios_base::failure("failed to open file");
                    }

                    std::vector<std::byte> buffer(chunkSize);
                    while (true) {
                        in.read(reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(buffer.size()));
                        const auto readCount = static_cast<std::size_t>(in.gcount());
                        if (readCount > 0) {
                            writer.write(buffer.data(), readCount);
                        }
                        if (in.bad() || (in.fail() && !in.eof())) {
                            throw std::ios_base::failure("failed to read file");
                        }
                        if (in.eof()) break;
                    }
                    writer.complete();
                }
                catch (...) {
                    writer.complete(std::current_exception());
                }
                });
        }

        // Starts a background thread that copies bytes from any byte source into the given pipeline
        // writer and completes the writer when the source ends or fails.
        // source: Callable `std::ptrdiff_t(std::byte* buffer, std::size_t size)` that reads up to `size`
        //         bytes and returns the number of bytes read (> 0), 0 at end of stream, or a negative
        //         value on error. It is moved into the background thread.
        //         Sockets: xtd::platform::socket_reader (xtd/platform.h).
        // writer: Destination pipeline writer.
        // chunkSize: Read chunk size in bytes.
        // Returns a joinable thread performing the copy.
        template<byte_source Source>
        static std::thread threaded_copy_from(Source source, pipe_writer& writer, std::size_t chunkSize = 4096)
        {
            if (chunkSize == 0) {
                throw std::invalid_argument("chunk size must be greater than zero");
            }

            return std::thread([source = std::move(source), &writer, chunkSize]() mutable {
                try {
                    std::vector<std::byte> buffer(chunkSize);
                    while (true) {
                        const std::ptrdiff_t readCount = std::invoke(source, buffer.data(), buffer.size());
                        if (readCount < 0) {
                            throw std::runtime_error("byte source failed");
                        }
                        if (readCount == 0) break;
                        if (static_cast<std::size_t>(readCount) > buffer.size()) {
                            throw std::length_error("byte source returned more than the buffer size");
                        }
                        writer.write(buffer.data(), static_cast<std::size_t>(readCount));
                    }
                    writer.complete();
                }
                catch (...) {
                    writer.complete(std::current_exception());
                }
                });
        }
    };

} // namespace xtd

#endif // XTD_PIPELINES_H
