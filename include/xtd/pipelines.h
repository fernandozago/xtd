#ifndef XTD_PIPELINES_H
#define XTD_PIPELINES_H

// =============================================================================
// xtd/pipelines.h - byte-oriented streaming with backpressure
//
//   xtd::pipeline              shared segmented buffer (single writer / single reader)
//   xtd::pipe_writer           write / complete, pauses at pause_writer_threshold
//   xtd::pipe_reader           read / read_at_least / advance / complete
//   xtd::read_result           result of a read: buffer + completion state
//   xtd::segmented_byte_view   non-owning view over the buffered segments
//   xtd::position, from_end    positions inside a segmented_byte_view
//   xtd::fixed_pool_resource   default segment allocator
//   xtd::arena_pool_resource   alternative allocator (selectable with XTD_ALLOW_EXPERIMENTAL)
//   xtd::pipe_utils            ingestion helpers: files and any byte_source
//                              (sockets via xtd::platform::socket_reader)
//
// Configuration macros:
//   XTD_ALLOW_EXPERIMENTAL  enables the experimental allocator_kind values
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
#include <fstream>
#include <functional>
#include <memory>
#include <memory_resource>
#include <mutex>
#include <new>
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
            return position{m_offset + offset};
        }

        [[nodiscard]]
        position operator-(const std::size_t offset) const noexcept
        {
            return position{m_offset - offset};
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

} // namespace xtd

// =============================================================================
// segmented_byte_view
// =============================================================================

namespace xtd
{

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

    std::vector<std::span<const std::byte>> m_segments;
    std::size_t m_begin_offset;
    std::size_t m_size;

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

    [[nodiscard]]
    std::vector<std::span<const std::byte>> make_slice_segments(const std::size_t slice_begin, const std::size_t slice_end) const
    {
        validate_slice_range(slice_begin, slice_end);

        std::vector<std::span<const std::byte>> result;

        if (slice_begin == slice_end) {
            return result;
        }

        result.reserve(m_segments.size());

        std::size_t segment_begin = m_begin_offset;

        for (const std::span<const std::byte>& segment : m_segments) {
            const std::size_t segment_end = segment_begin + segment.size();

            if (segment_end <= slice_begin) {
                segment_begin = segment_end;
                continue;
            }

            if (segment_begin >= slice_end) {
                break;
            }

            const std::size_t overlap_begin = std::max(segment_begin, slice_begin);
            const std::size_t overlap_end = std::min(segment_end, slice_end);

            result.emplace_back(
                segment.subspan(
                    overlap_begin - segment_begin,
                    overlap_end - overlap_begin
                )
            );

            segment_begin = segment_end;
        }

        return result;
    }

    void slice_in_place_absolute(const slice_range& range)
    {
        m_segments = make_slice_segments(range.begin, range.end);
        m_begin_offset = range.begin;
        m_size = range.end - range.begin;
    }

    explicit segmented_byte_view(const segmented_byte_view& source, const slice_range& range)
        : m_segments(source.make_slice_segments(range.begin, range.end))
        , m_begin_offset(range.begin)
        , m_size(range.end - range.begin)
    {
    }

    explicit segmented_byte_view(std::vector<std::span<const std::byte>>&& segments, std::size_t size)
        : m_segments(std::move(segments))
        , m_begin_offset(0)
        , m_size(size)
    {
    }

    explicit segmented_byte_view()
        : m_segments()
        , m_begin_offset(0)
        , m_size(0)
    {
    }

public:
    [[nodiscard]]
    position begin() const noexcept
    {
        return position{m_begin_offset};
    }

    [[nodiscard]]
    position end() const noexcept
    {
        return position{end_offset()};
    }

    [[nodiscard]]
    bool is_single_segment() const noexcept
    {
        return m_segments.size() == 1;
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
        return m_segments.size();
    }

    [[nodiscard]]
    std::span<const std::span<const std::byte>> segments() const noexcept
    {
        return {m_segments.data(), m_segments.size()};
    }

    [[nodiscard]]
    segmented_byte_view slice(const position& end) const
    {
        return segmented_byte_view{*this, resolve_slice_range(end)};
    }

    [[nodiscard]]
    segmented_byte_view slice(const position& begin, const position& end) const
    {
        return segmented_byte_view{*this, resolve_slice_range(begin, end)};
    }

    [[nodiscard]]
    segmented_byte_view slice(const std::size_t begin_offset, const position& end) const
    {
        return segmented_byte_view{*this, resolve_slice_range(begin_offset, end)};
    }

    [[nodiscard]]
    segmented_byte_view slice(const std::size_t begin_offset, const std::size_t size) const
    {
        return segmented_byte_view{*this, resolve_slice_range(begin_offset, size)};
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
        for (auto iterator = m_segments.rbegin(); iterator != m_segments.rend(); ++iterator) {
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

        for (const std::span<const std::byte>& segment : m_segments) {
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
        for (const std::span<const std::byte>& segment : m_segments) {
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
        for (const std::span<const std::byte>& segment : m_segments) {
            const auto found = std::ranges::find_first_of(segment, values);

            if (found != segment.end()) {
                const auto distance = static_cast<std::size_t>(
                    std::ranges::distance(segment.begin(), found));

                return position{segment_begin + distance};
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
        auto joined_segments = m_segments | std::views::join;
        for (const std::span<const std::byte>& segment : m_segments) {
            /*
            * Fast check: sequence contained entirely in this segment.
            */
            if (const auto found = std::ranges::search(segment, sequence); !found.empty()) {
                return position{
                    m_begin_offset +
                    segment_offset +
                    static_cast<std::size_t>(
                        found.begin() - segment.begin()
                    )
                };
            }

            // no more work to do if this is the last segment
            if (is_single_segment()) {
                break;
            }

            /*
            * Slow check around the boundary:
            *
            *   last sequence.size() - 1 bytes of this segment
            *   +
            *   first sequence.size() - 1 following bytes
            */
            const std::size_t tail_size = std::min(segment.size(), sequence.size() - 1);

            if (tail_size != 0) {
                const std::size_t boundary_offset = segment_offset + segment.size() - tail_size;
                const std::size_t boundary_size = tail_size + sequence.size() - 1;

                auto boundary = joined_segments
                    | std::views::drop(boundary_offset)
                    | std::views::take(boundary_size);

                if (const auto boundary_found = std::ranges::search(boundary, sequence); !boundary_found.empty()) {
                    const auto offset_in_boundary = static_cast<std::size_t>(
                        std::ranges::distance(boundary.begin(),boundary_found.begin())
                    );

                    return position{m_begin_offset + boundary_offset + offset_in_boundary};
                }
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
            std::ranges::copy(m_segments.front().subspan(0, target_size), destination.begin());
            return target_size;
        }
        
        std::size_t copied = 0;
        for (const std::span<const std::byte>& segment : m_segments) {
            if (copied == target_size) {
                break;
            }

            const std::size_t chunk_size = std::min(segment.size(), target_size - copied);

            std::ranges::copy(
                segment.subspan(0, chunk_size),
                destination.subspan(copied, chunk_size).begin()
            );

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
        return m_segments.front();
    }

    [[nodiscard]]

    std::string_view as_string_view() const
    {
        if (!is_single_segment()) {
            throw std::logic_error(
                "buffer must be a single segment to convert to string_view");
        }
        return std::string_view{reinterpret_cast<const char*>(m_segments.front().data()), m_size};
    }

    [[nodiscard]]
    std::string to_string() const
    {
        if (empty()) return {};
        
        if (is_single_segment()) {
            return std::string{reinterpret_cast<const char*>(m_segments.front().data()), m_size};
        }
        
        std::string result;
        result.reserve(m_size);
        for (const std::span<const std::byte>& segment : m_segments) {
            result.append(reinterpret_cast<const char*>(segment.data()), segment.size());
        }

        return result;
    }
};

} // namespace xtd

// =============================================================================
// data_segment (internal storage unit)
// =============================================================================

namespace xtd
{

struct data_segment
{
private:
    std::pmr::memory_resource& m_resource;
    std::byte* m_buffer;
    std::span<std::byte> m_writable_span;
    std::span<const std::byte> m_readable_span;
    const std::size_t m_capacity;

public:
    static constexpr std::size_t buffer_alignment = alignof(std::byte);

    explicit data_segment(const std::size_t buffer_size, std::pmr::memory_resource& resource)
        : m_resource{resource}
        , m_buffer{static_cast<std::byte*>(resource.allocate(buffer_size, buffer_alignment))}
        , m_writable_span{m_buffer, buffer_size}
        , m_readable_span{m_buffer, std::size_t{0}}
        , m_capacity{buffer_size}
    {
        assert(buffer_size > 0);
    }

    ~data_segment()
    {
        m_resource.deallocate(m_buffer, m_capacity, buffer_alignment);
    }

    data_segment(const data_segment&) = delete;
    data_segment& operator=(const data_segment&) = delete;

    data_segment(data_segment&&) = delete;
    data_segment& operator=(data_segment&&) = delete;

    [[nodiscard]]
    std::size_t capacity() const noexcept
    {
        return m_capacity;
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
        m_readable_span = {m_readable_span.data(), m_readable_span.size() + to_copy_size};
        m_writable_span = m_writable_span.subspan(to_copy_size);
        return to_copy_size;
    }
};

} // namespace xtd

// =============================================================================
// read_result
// =============================================================================

namespace xtd
{

struct read_result
{
private:
    const segmented_byte_view m_buffer;
    const bool m_completed;
    const bool m_cancelled;

    static segmented_byte_view make_readable_view(const std::deque<data_segment>& segments)
    {
        std::vector<std::span<const std::byte>> readable_segments;
        readable_segments.reserve(segments.size());

        std::size_t total_size = 0;

        for (const data_segment& segment : segments) {
            const std::size_t readable_size = segment.readable_size();

            if (readable_size != 0) {
                readable_segments.emplace_back(segment.readable_bytes());
                total_size += readable_size;
            }
        }

        return segmented_byte_view{
            std::move(readable_segments),
            total_size
        };
    }

public:
    explicit read_result(const std::deque<data_segment>& segments, bool completed, std::size_t& pending_read_size)
        : m_buffer(make_readable_view(segments))
        , m_completed(completed)
        , m_cancelled(false)
    {
        pending_read_size = m_buffer.size();
    }

    explicit read_result(bool cancelled)
        : m_buffer{}
        , m_completed(false)
        , m_cancelled(cancelled)
    {
    }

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
};

} // namespace xtd

// =============================================================================
// fixed_pool_resource
// =============================================================================

namespace xtd
{

class fixed_pool_resource final : public std::pmr::memory_resource
{
private:
    static constexpr std::size_t buffer_alignment = alignof(std::byte);

    std::vector<void*> m_available_buffers;

    [[maybe_unused]] const std::size_t m_buffer_size;      // only read by assert() (Debug)
    const std::size_t m_max_pool_size;

    #ifdef PRINT_STATS
    std::size_t m_reused_buffers{0};
    std::size_t m_discarded_buffers{0};
    std::size_t m_created_buffers{0};
    std::size_t m_active_buffers{0};
    std::size_t m_peak_active_buffers{0};
    std::size_t m_current_total_buffers{0};
    std::size_t m_peak_total_buffers{0};
    #endif

    [[nodiscard]]
    void* do_allocate([[maybe_unused]] const std::size_t bytes, [[maybe_unused]] const std::size_t alignment) override
    {
        assert(bytes > 0);
        assert(alignment == buffer_alignment);

        if (m_available_buffers.empty()) {
            #ifdef PRINT_STATS
            ++m_created_buffers;
            ++m_active_buffers;
            ++m_current_total_buffers;
            m_peak_active_buffers = std::max(m_peak_active_buffers, m_active_buffers);
            m_peak_total_buffers = std::max(m_peak_total_buffers, m_current_total_buffers);
            #endif
            return ::operator new(bytes);
        }

        void* buffer = m_available_buffers.back();
        m_available_buffers.pop_back();

        #ifdef PRINT_STATS
        ++m_reused_buffers;
        ++m_active_buffers;
        m_peak_active_buffers = std::max(m_peak_active_buffers, m_active_buffers);
        #endif

        return buffer;
    }

    void do_deallocate(void* const pointer, [[maybe_unused]] const std::size_t bytes, [[maybe_unused]] const std::size_t alignment) noexcept override
    {
        assert(pointer != nullptr);
        assert(bytes == m_buffer_size);
        assert(alignment == buffer_alignment);

        #ifdef PRINT_STATS
        assert(m_active_buffers > 0);
        --m_active_buffers;
        #endif

        if (m_available_buffers.size() < m_max_pool_size) {
            m_available_buffers.push_back(pointer);
            return;
        }

        #ifdef PRINT_STATS
        ++m_discarded_buffers;
        assert(m_current_total_buffers > 0);
        --m_current_total_buffers;
        #endif

        ::operator delete(pointer);
    }

    [[nodiscard]]
    bool do_is_equal(
        const std::pmr::memory_resource& other) const noexcept override
    {
        return this == &other;
    }

public:
    fixed_pool_resource(const fixed_pool_resource&) = delete;
    fixed_pool_resource& operator=(const fixed_pool_resource&) = delete;

    fixed_pool_resource(fixed_pool_resource&&) = delete;
    fixed_pool_resource& operator=(fixed_pool_resource&&) = delete;

    explicit fixed_pool_resource(const std::size_t buffer_size, const std::size_t max_pool_size)
        : m_buffer_size{buffer_size}
        , m_max_pool_size{max_pool_size}
    {
        assert(max_pool_size > 0);
        assert(buffer_size > 0);

        m_available_buffers.reserve(max_pool_size);
    }

    ~fixed_pool_resource() override
    {
        #ifdef PRINT_STATS
        try {
            std::println("fixed_pool_resource usage:");
            std::println("  max pool size:      {}", m_max_pool_size);
            std::println("  created buffers:    {}", m_created_buffers);
            std::println("  retained buffers:   {}", m_available_buffers.size());
            std::println("  reused buffers:     {}", m_reused_buffers);
            std::println("  discarded buffers:  {}", m_discarded_buffers);
            std::println("  peak active:        {}", m_peak_active_buffers);
            std::println("  peak total:         {}", m_peak_total_buffers);
        }
        catch (...) {
            // Destructors must not allow logging failures to escape.
        }
        #endif

        for (void* buffer : m_available_buffers) {
            ::operator delete(buffer);
        }

        m_available_buffers.clear();
    }

    [[nodiscard]]
    std::size_t pool_size() const noexcept
    {
        return m_available_buffers.size();
    }

    [[nodiscard]]
    std::size_t max_pool_size() const noexcept
    {
        return m_max_pool_size;
    }
};

} // namespace xtd

// =============================================================================
// arena_pool_resource
// =============================================================================

namespace xtd
{

class arena_pool_resource final : public std::pmr::memory_resource
{
private:
    static constexpr std::size_t buffer_alignment = alignof(std::byte);

    const std::size_t m_segment_size;
    [[maybe_unused]] const std::size_t m_max_pool_size;    // only read by assert() and PRINT_STATS
    const std::size_t m_total_size;

    std::byte* const m_storage;
    std::byte* const m_end;

    std::byte* m_head;
    std::byte* m_tail;

    std::size_t m_active_buffers{0};

#ifdef PRINT_STATS
    std::size_t m_total_allocations{0};
    std::size_t m_total_deallocations{0};
    std::size_t m_reused_buffers{0};
    std::size_t m_failed_allocations{0};
    std::size_t m_peak_active_buffers{0};
#endif

    [[nodiscard]]
    static std::size_t calculate_total_size(const std::size_t buffer_size, const std::size_t max_pool_size)
    {
        assert(buffer_size > 0);
        assert(max_pool_size > 0);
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

    [[nodiscard]]
    void* do_allocate([[maybe_unused]] const std::size_t bytes, [[maybe_unused]] const std::size_t alignment) override
    {
        assert(bytes == m_segment_size);
        assert(alignment == buffer_alignment);
        assert(m_active_buffers != m_max_pool_size);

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

        return buffer;
    }

    void do_deallocate([[maybe_unused]] void* const pointer, [[maybe_unused]] const std::size_t bytes, [[maybe_unused]] const std::size_t alignment) noexcept override
    {
        assert(m_active_buffers > 0);
        m_tail = advance(m_tail);
        --m_active_buffers;

#ifdef PRINT_STATS
        ++m_total_deallocations;
#endif
    }

    [[nodiscard]]
    bool do_is_equal(
        const std::pmr::memory_resource& other) const noexcept override
    {
        return this == &other;
    }

public:
    arena_pool_resource(const arena_pool_resource&) = delete;
    arena_pool_resource& operator=(const arena_pool_resource&) = delete;

    arena_pool_resource(arena_pool_resource&&) = delete;
    arena_pool_resource& operator=(arena_pool_resource&&) = delete;

    explicit arena_pool_resource(const std::size_t buffer_size, const std::size_t max_pool_size)
        : m_segment_size{buffer_size}
        , m_max_pool_size{max_pool_size}
        , m_total_size{calculate_total_size(buffer_size,max_pool_size)}
        , m_storage{static_cast<std::byte*>(::operator new(m_total_size))}
        , m_end{m_storage + m_total_size}
        , m_head{m_storage}
        , m_tail{m_storage}
    {
    }

    ~arena_pool_resource() override
    {
#ifdef PRINT_STATS
        try {
            std::println("arena_pool_resource usage:");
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

} // namespace xtd

// =============================================================================
// pipeline
// =============================================================================

namespace xtd
{
    enum class allocator_kind {
        /* Default -- Still best throughput -- xtd::fixed_pool_resource */
        fixed_pool_resource, 

        #ifdef XTD_ALLOW_EXPERIMENTAL
        arena_pool_resource,
        unsynchronized_pool_resource,
        #else
        /* Experimental -- Using xtd::arena_pool_resource */
        arena_pool_resource [[deprecated("arena_pool_resource support is experimental.")]],
        /* Experimental -- Using std::pmr::unsynchronized_pool_resource */
        unsynchronized_pool_resource [[deprecated("unsynchronized_pool_resource support is experimental.")]],
        #endif
    };

    struct pipe_options {
        std::size_t buffer_size = 1024 * 4;
        std::size_t resume_writer_threshold = 1024 * 32;
        std::size_t pause_writer_threshold = 1024 * 128;
        allocator_kind allocator = allocator_kind::fixed_pool_resource;
    };

    class pipeline
    {
    private:
        friend class pipe_writer;
        friend class pipe_reader;
        using memory_resource_ptr = std::unique_ptr<std::pmr::memory_resource>;

        struct data_available_predicate
        {
            const pipeline& m_pipeline;
            const std::size_t& m_min_size;

            [[nodiscard]]
            bool operator()() const noexcept
            {
                return m_pipeline.m_writer_completed
                    || (
                        m_pipeline.m_buffered_size > m_pipeline.m_examined_size 
                        && (m_min_size == 0 || m_pipeline.m_buffered_size >= m_min_size)
                    ); 
            }
        };
        struct space_available_predicate
        {
            const pipeline& m_pipeline;

            [[nodiscard]]
            bool operator()() const noexcept
            {
                return !m_pipeline.m_writer_paused;
            }
        };

        // Larger/aligned objects first.
        //xtd::fixed_buffer_pool m_data_segment_pool;
        //std::pmr::unsynchronized_pool_resource m_allocator;
        memory_resource_ptr m_allocator;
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

        // Writer backpressure is based only on the total amount of unconsumed buffered data.
        //
        // `m_examined_size` must not affect writer resumption. Examined bytes are still
        // owned by the pipeline and cannot be recycled until the reader consumes them.
        //
        // Using examined bytes as available capacity could let the buffer grow without
        // bound when the reader repeatedly examines data without consuming it.
        //
        // The configured pause and resume thresholds must therefore be large enough to
        // accommodate the largest expected message.
        bool should_resume_writer() const noexcept
        {
            return m_buffer_size <= m_resume_writer_threshold
                && m_actual_buffered_size < m_pause_writer_threshold;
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
        read_result read_at_least(const std::size_t min_size, std::stop_token stop_token)
        {
            std::unique_lock lock{m_mutex};
                
            if (m_has_pending_read) {
                throw std::logic_error(
                    "advance(consumed, examined) must be called before the next read");
            }
                
            if (m_reader_completed) {
                throw std::logic_error("pipeline reader is completed");
            }

            if (!m_writer_completed) {
                m_reader_waiting = true;
                m_data_available.wait(lock, stop_token, data_available_predicate{*this, min_size});
                m_reader_waiting = false;
            }
        
            if (stop_token.stop_requested()) {
                return read_result(true);
            }

            m_has_pending_read = true;

            return xtd::read_result (
                m_segments,
                m_writer_completed,
                m_pending_read_size
            );
        }

        void advance(const position& consumed, const position& examined)
        {
            const std::size_t consumed_offset = consumed.sequence_offset();
            const std::size_t examined_offset = examined.sequence_offset();

            if (consumed_offset > examined_offset) {
                throw std::invalid_argument("consumed must be <= examined");
            }

            std::unique_lock lock{m_mutex};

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
                m_segments.emplace_back(m_buffer_size, *m_allocator);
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

            while (!data.empty()) {
                bool notify_data_available = false;

                std::unique_lock lock{m_mutex};
                if (is_any_completed()) {
                    throw std::logic_error("pipeline is completed");
                }
                m_space_available.wait(lock, stop_token, space_available_predicate{*this});

                
                while (!data.empty() && !m_writer_paused) {
                    if (is_any_completed()) {
                        throw std::logic_error("pipeline is completed");
                    }
        
                    if (stop_token.stop_requested()) {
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
                    }
                }

                lock.unlock();
                if (notify_data_available) {
                    m_data_available.notify_one();
                }
            }

            return copied;
        }

        void complete_writer() {
            {
                std::scoped_lock lock(m_mutex);
                m_writer_paused = false;
                m_writer_completed = true;
            }

            m_data_available.notify_all();
            m_space_available.notify_all();
        }

        void complete_reader() {
            {
                std::scoped_lock lock{m_mutex};
                m_reader_completed = true;
                m_has_pending_read = false;
                m_writer_paused = false;
                m_pending_read_size = 0;
                m_buffered_size = 0;
                m_actual_buffered_size = 0;
                m_examined_size = 0;
            }

            m_space_available.notify_all();
            m_data_available.notify_all();
        }

        // ----- ctor validation helpers -----
        struct validated_options_tag
        {
        };

        struct validated_options
        {
            std::size_t buffer_size;
            std::size_t pause_writer_threshold;
            std::size_t resume_writer_threshold;
            std::size_t max_pooled_segments;
            allocator_kind allocator;
        };

        [[nodiscard]]
        static validated_options validate_options(const pipe_options& options)
        {
            if (options.buffer_size == 0) {
                throw std::invalid_argument("buffer_size must be > 0");
            }

            if (options.pause_writer_threshold == 0) {
                throw std::invalid_argument("pause_writer_threshold must be > 0");
            }

            if (options.resume_writer_threshold > options.pause_writer_threshold) {
                throw std::invalid_argument(
                    "resume_writer_threshold must be <= pause_writer_threshold");
            }

            const std::size_t max_pooled_segments =
                options.pause_writer_threshold / options.buffer_size
                + static_cast<std::size_t>(options.pause_writer_threshold % options.buffer_size != 0);

            return {
                .buffer_size = options.buffer_size,
                .pause_writer_threshold = options.pause_writer_threshold,
                .resume_writer_threshold = options.resume_writer_threshold,
                .max_pooled_segments = max_pooled_segments,
                .allocator = options.allocator,
            };
        }

        [[nodiscard]]
        memory_resource_ptr make_allocator([[maybe_unused]] const allocator_kind kind, const validated_options& options)
        {
            #ifdef XTD_ALLOW_EXPERIMENTAL
            switch (kind) {
                case allocator_kind::fixed_pool_resource:
                    return std::make_unique<xtd::fixed_pool_resource>(options.buffer_size, options.max_pooled_segments);

                case allocator_kind::arena_pool_resource:
                    return std::make_unique<xtd::arena_pool_resource>(options.buffer_size, options.max_pooled_segments);
                
                case allocator_kind::unsynchronized_pool_resource:
                    return std::make_unique<std::pmr::unsynchronized_pool_resource>(std::pmr::pool_options{
                        .max_blocks_per_chunk = options.max_pooled_segments,
                        .largest_required_pool_block = options.buffer_size
                    });
                    
                    default:
                    throw std::invalid_argument{"unsupported allocator kind"};
                }
            #else
            return std::make_unique<xtd::fixed_pool_resource>(options.buffer_size, options.max_pooled_segments);
            #endif
        }

        explicit pipeline(const validated_options& options, validated_options_tag)
            : m_allocator(make_allocator(options.allocator, options))
            , m_pause_writer_threshold(options.pause_writer_threshold)
            , m_resume_writer_threshold(options.resume_writer_threshold)
            , m_buffer_size(options.buffer_size)
        {
        }

    public:
        pipeline(const pipeline&) = delete;
        pipeline& operator=(const pipeline&) = delete;
        pipeline(pipeline&&) = delete;
        pipeline& operator=(pipeline&&) = delete;

        ~pipeline() {
            complete_writer();
            complete_reader();
        }

        explicit pipeline(pipe_options options = {})
            : pipeline(validate_options(options), validated_options_tag{})
        {
        }
    };

} // namespace xtd

// =============================================================================
// pipe_writer
// =============================================================================

namespace xtd {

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
                return m_state.write(std::as_bytes(std::span{strView.data(), strView.size()}), stop_token);
            }
            else
            {
                return m_state.write(std::as_bytes(std::span<const T>{&value, 1}), stop_token);
            }
        }

        // Marks the writer as complete and wakes waiting readers.
        void complete()
        {
            m_state.complete_writer();
        }
    };

} // namespace xtd

// =============================================================================
// pipe_reader
// =============================================================================

namespace xtd
{

    class pipe_reader
    {
    private:
        pipeline& m_state;
                
    public:
        explicit pipe_reader(pipeline& state) noexcept 
            : m_state(state)
        {
        }
        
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
        void complete() {
            m_state.complete_reader();
        }
    };

} // namespace xtd

// =============================================================================
// pipe_utils
// =============================================================================

namespace xtd
{

// A readable byte stream: reads up to `size` bytes into `buffer` and returns the number of bytes
// read (> 0), 0 at end of stream, or a negative value on error.
template<typename Source>
concept byte_source =
    std::move_constructible<Source> &&
    std::invocable<Source&, std::byte*, std::size_t> &&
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
            std::ifstream in(path, std::ios::binary);
            if (!in) {
                writer.complete();
                return;
            }

            std::vector<std::byte> buffer(chunkSize);

            while (true) {
                in.read(reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(buffer.size()));
                const auto readCount = static_cast<std::size_t>(in.gcount());

                if (readCount > 0) {
                    writer.write(buffer.data(), readCount);
                }

                if (in.eof() || in.fail()) break;
            }

            writer.complete();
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
            std::vector<std::byte> buffer(chunkSize);

            while (true) {
                const std::ptrdiff_t readCount = std::invoke(source, buffer.data(), buffer.size());

                if (readCount <= 0) break;

                writer.write(buffer.data(), static_cast<std::size_t>(readCount));
            }

            writer.complete();
        });
    }
};

} // namespace xtd

#endif // XTD_PIPELINES_H
