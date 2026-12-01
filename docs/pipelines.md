# xtd Pipeline Reference

This page documents the public pipeline API in a style similar to cppreference.

## Contents

1. [Overview](#1-overview)
2. [Headers and public types](#2-headers-and-public-types)
3. [`xtd::pipe_options`](#3-xtdpipe_options)
4. [`xtd::pipeline`](#4-xtdpipeline)
5. [`xtd::pipe_writer`](#5-xtdpipe_writer)
6. [`xtd::pipe_reader`](#6-xtdpipe_reader)
7. [Cancellation with `std::stop_token`](#7-cancellation-with-stdstop_token)
8. [`xtd::read_result`](#8-xtdread_result)
9. [`xtd::segmented_byte_view`](#9-xtdsegmented_byte_view)
10. [`xtd::position`](#10-xtdposition)
11. [`xtd::pipe_utils`](#11-xtdpipe_utils)
12. [Semantics and guarantees](#12-semantics-and-guarantees)
13. [Complexity](#13-complexity)
14. [How-to guides](#14-how-to-guides)
15. [Examples](#15-examples)

## 1) Overview

`xtd::pipeline` is a byte-oriented producer/consumer primitive for incremental
parsing.

Core model:

- the writer appends bytes through `pipe_writer::write(...)`;
- the reader obtains snapshots through `read()` or `read_at_least(...)`;
- each successful read must be matched by exactly one `advance(...)`, unless the reader is completed;
- segment allocation and writer pausing are controlled by thresholds;
- reads and writes accept cooperative cancellation tokens.

This is a synchronous, bounded pipeline inspired by `System.IO.Pipelines`, not
an exact implementation. Callers manage their own threads. Writes copy and
publish immediately; there is no writable-memory/advance/flush API. In
particular, the fixed arena cannot provide .NET's unbounded staging or its
examined-byte-based backpressure.

Typical use cases:

- delimiter-based protocol parsing;
- incremental binary framing;
- streaming file or socket ingestion;
- producer/consumer byte transfer with backpressure;
- cancellation-aware `std::jthread` processing.

The pipeline is designed for one logical writer and one logical reader, which
may run concurrently.

## 2) Headers and public types

```cpp
#include <xtd/pipelines.h>
```

Cancellation support uses:

```cpp
#include <stop_token>
```

Main public types:

```cpp
xtd::pipe_options
xtd::pipeline
xtd::pipe_writer
xtd::pipe_reader
xtd::read_result
xtd::segmented_byte_view
xtd::from_end
xtd::position
xtd::data_segment_storage
xtd::byte_source
xtd::pipe_utils
```

## 3) `xtd::pipe_options`

### Synopsis

```cpp
namespace xtd {

struct pipe_options {
    std::size_t buffer_size = 1024 * 4;
    std::size_t resume_writer_threshold = 1024 * 32;
    std::size_t pause_writer_threshold = 1024 * 128;
};

}
```

### Members

| Member | Meaning |
|---|---|
| `buffer_size` | Capacity of each internal data segment |
| `resume_writer_threshold` | Maximum unread byte count at which a paused writer may resume, provided writable capacity is available |
| `pause_writer_threshold` | Limit used to decide whether another full segment can be allocated |

The pipeline always uses `data_segment_storage` for its segments. The former
`arena_pool_resource` type was renamed to `data_segment_storage`; the `allocator`
option, `allocator_kind`, and `fixed_pool_resource` have been removed.

### Validation

Construction throws `std::invalid_argument` unless:

- `buffer_size > 0`;
- `pause_writer_threshold >= buffer_size` (zero does not disable backpressure);
- `resume_writer_threshold <= pause_writer_threshold`.

Allocating the arena may throw `std::bad_alloc`.

### Current threshold policy

The current implementation pauses when the tail segment is full (or absent)
and the remaining allocation budget is less than `buffer_size`. It resumes on
reader advancement only when:

```cpp
unread_bytes <= resume_writer_threshold && writable_capacity_available
```

The allocation budget counts whole live segments, including partially consumed
ones. Examining bytes alone does not release storage or resume a writer. This
differs from .NET, where examination can release backpressure even if data is
retained. A zero resume threshold is supported: the writer resumes after all
unread data is consumed and capacity is available.

The usable capacity is `floor(pause_writer_threshold / buffer_size) * buffer_size`.
Choose it large enough for the largest frame that must remain buffered. If a
reader needs more data while a writer is blocked and cannot resume, the read
throws `std::length_error` rather than deadlocking. Partially consumed segments
can reduce the usable capacity for a particular read.

### Large writes

A large write is incremental rather than atomic:

1. bytes are copied into one or more internal segments;
2. when no writable tail or full-segment allocation capacity remains, the writer pauses;
3. the same `write()` call waits for reader consumption;
4. it resumes when the current resumption conditions above are met;
5. it continues until complete, cancellation is observed, or it fails.

A successful `write()` can therefore block in the middle of its input.

## 4) `xtd::pipeline`

### Synopsis

```cpp
namespace xtd {

class pipeline {
public:
    explicit pipeline(pipe_options options = {});
    ~pipeline();
    void reset();

    pipeline(const pipeline&) = delete;
    pipeline& operator=(const pipeline&) = delete;
    pipeline(pipeline&&) = delete;
    pipeline& operator=(pipeline&&) = delete;
};

}
```

### Construction

```cpp
xtd::pipeline pipe;

xtd::pipeline tuned({
    .buffer_size = 4096,
    .resume_writer_threshold = 32768,
    .pause_writer_threshold = 131072,
});
```

Construct endpoints separately from the shared pipeline:

```cpp
xtd::pipe_reader reader{pipe};
xtd::pipe_writer writer{pipe};
```

### Lifetime

Each endpoint holds a reference to the pipeline and must not outlive it.

The pipeline destructor completes both sides. Threads using the endpoints must
still stop and join before destruction; destructor completion is not a lifetime
synchronization mechanism.

`reset()` reuses the pipeline and its arena after both endpoints have completed
and all active reads and writes have returned. It clears buffered data,
cancellation and errors. It throws `std::logic_error` if those conditions are
not met. Synchronize callers so no operation can start concurrently with reset;
all previous read views and positions are invalid afterward.

### Internal segment pooling

The implementation stores data in fixed-size segments. `data_segment_storage`
allocates one contiguous arena at pipeline construction, sized for
`floor(pause_writer_threshold / buffer_size)` segments. Snapshots expose segmented
views without flattening.

`data_segment_storage` is a specialized fixed-slot ring, not a
`std::pmr::memory_resource`. It is constructed with positive
`(buffer_size, max_pool_size)` values. `acquire()` returns a writable byte span;
`release(slot)` requires the exact span for the oldest outstanding slot and
throws `std::invalid_argument` otherwise, without changing the pool. Acquiring
from a full pool throws `std::bad_alloc`. All slots must be returned before
destruction. The arena is not thread-safe; the pipeline synchronizes access.
Invalid dimensions throw `std::invalid_argument` and size overflow throws
`std::length_error`. Define `PRINT_STATS` to print allocator statistics on destruction.

The header also exposes `data_segment`, the internal non-copyable, non-movable
storage unit. Construct it with an arena that must outlive it; segments must be
destroyed in allocation order. An invalid destruction order terminates the
program because a destructor cannot propagate a release error. Its public operations include `capacity()`,
`readable_size()`, `readable_bytes()`, `writable_size()`, `writable_bytes()`,
`advance_read(size)`, `full()`, and `copy_from(source, size)`;
`advance_read` throws `std::out_of_range` if it exceeds the readable bytes.

## 5) `xtd::pipe_writer`

### Synopsis

```cpp
namespace xtd {

class pipe_writer {
public:
    explicit pipe_writer(pipeline& state) noexcept;

    std::size_t write(
        const std::byte* data,
        std::size_t length,
        std::stop_token stop_token = {});

    template<class T>
        requires (
            std::convertible_to<const T&, std::string_view> ||
            std::is_trivially_copyable_v<T>)
    std::size_t write(
        const T& value,
        std::stop_token stop_token = {});

    void cancel_pending_write();
    void complete(std::exception_ptr error = {});
};

}
```

### `write(const std::byte*, std::size_t, std::stop_token)`

```cpp
std::size_t write(
    const std::byte* data,
    std::size_t length,
    std::stop_token stop_token = {});
```

Writes raw bytes.

Behavior:

- `length == 0` returns `0`;
- `data == nullptr` returns `0`, including for non-zero length;
- a non-empty write after either endpoint completes throws `std::logic_error`;
- the call may block due to backpressure;
- successful completion returns `length`;
- when cancellation is observed, it returns the number of bytes already committed.

A stopped token wakes a writer paused by backpressure. `cancel_pending_write()`
also cancels a pending write, or the next non-empty write if none is pending.
Both return the number of bytes already written and leave the pipeline open.

A cancelled write is not rolled back:

```cpp
const std::size_t written =
    writer.write(data, length, stop_token);

// 0 <= written && written <= length
```

When `written < length`, the prefix `[data, data + written)` may already be
visible to the reader.

### Typed `write`

```cpp
template<class T>
std::size_t write(
    const T& value,
    std::stop_token stop_token = {});
```

The overload participates only when `T` is string-view-convertible or trivially
copyable.

#### String-like values

For `T` convertible to `std::string_view`, the string's byte sequence is
written:

```cpp
writer.write("abc");                 // 3 bytes
writer.write(std::string{"abc"});    // 3 bytes
writer.write(std::string_view{"abc"});
```

#### Trivially copyable values

Otherwise, the native object representation is written:

```cpp
writer.write(std::uint32_t{42});
writer.write(std::array{1, 2, 3});
```

This is not portable serialization:

- endianness may differ;
- object layout and ABI may differ;
- padding bytes are included;
- persistent or network protocols should encode fields explicitly.

Cancellation can produce a partial object representation. Applications that
require atomic records should frame or stage records above the pipeline.

### `complete`

```cpp
void complete(std::exception_ptr error = {});
```

Marks the writer completed and wakes blocked readers and writers. If an error
is supplied, subsequent reads rethrow it instead of returning buffered data.

Properties:

- idempotent;
- buffered bytes remain readable;
- later non-empty `write(...)` calls throw `std::logic_error`;
- completion does not imply that buffered data ends on an application message
  boundary.

## 6) `xtd::pipe_reader`

### Synopsis

```cpp
namespace xtd {

class pipe_reader {
public:
    explicit pipe_reader(pipeline& state) noexcept;

    [[nodiscard]]
    read_result read(std::stop_token stop_token = {}) const;

    [[nodiscard]]
    read_result read_at_least(
        std::size_t min_bytes,
        std::stop_token stop_token = {}) const;

    std::optional<read_result> try_read() const;
    void cancel_pending_read();

    void advance(
        const position& consumed,
        const position& examined);

    void advance(const position& consumed);
    void advance(const segmented_byte_view& sequence);

    void complete(std::exception_ptr error = {});
};

}
```

### `read`

```cpp
read_result read(std::stop_token stop_token = {}) const;
```

Equivalent to:

```cpp
reader.read_at_least(0, stop_token);
```

The call waits until:

- new unexamined data is available;
- the writer is completed; or
- cancellation is requested.

Reader completion wakes a blocked read, which throws `std::logic_error`.

A successful read creates a pending-read state. Exactly one matching
`advance(...)` is required before the next read.

The call throws `std::logic_error` when:

- the reader was completed before the call;
- a previous successful read has not been advanced.

A cancelled read returns a cancelled `read_result`; it does not create a pending
read and does not require `advance(...)`.

### `read_at_least`

```cpp
read_result read_at_least(
    std::size_t min_bytes,
    std::stop_token stop_token = {}) const;
```

Waits until one of these conditions is true:

- the writer is completed;
- at least `min_bytes` are buffered and some data remains unexamined;
- cancellation is requested.

Writer completion may return fewer than `min_bytes`.

The minimum is a wake/read condition, not a guarantee after completion. While
the writer is open, a minimum exceeding usable arena capacity throws
`std::length_error`. A read also throws that exception if a writer is blocked and the read cannot become
eligible without consuming data; handle this as an oversized/incomplete frame.
After this stalled-read error, the buffered data becomes unexamined again so a
subsequent `try_read()` can retrieve it for consumption or abandonment.

### `try_read` and `cancel_pending_read`

`try_read()` returns `std::nullopt` immediately if no result is available;
otherwise it returns a snapshot, including on writer completion or explicit
cancellation. A returned snapshot requires `advance()` even when cancelled.
`cancel_pending_read()` wakes a pending read or cancels the next read, without
completing the reader. Its result exposes the current buffered data and has
`cancelled() == true`. A stop-token cancellation instead returns an empty result
without establishing a pending read.

### `advance(consumed, examined)`

```cpp
void advance(
    const position& consumed,
    const position& examined);
```

Reports progress for the most recent successful read.

- `consumed`: bytes before this position may be discarded and recycled.
- `examined`: bytes before this position were inspected by the parser.

Requirements:

- one successful read is pending;
- `consumed <= examined`;
- `examined` does not exceed the pending read length;
- the reader is not completed.

Errors:

- protocol-state violations throw `std::logic_error`;
- `consumed > examined` throws `std::invalid_argument`;
- `examined` beyond the pending read length throws `std::out_of_range`.

Consuming data reduces `buffered_size` and can resume a paused writer.

Examining without consuming changes when the next read becomes eligible, but
does not free storage or independently resume the writer.

### Convenience overloads

```cpp
reader.advance(consumed);
```

Equivalent to:

```cpp
reader.advance(consumed, consumed);
```

And:

```cpp
reader.advance(sequence);
```

Equivalent to:

```cpp
reader.advance(sequence.begin(), sequence.end());
```

This consumes up to `sequence.begin()` and marks through `sequence.end()` as
examined.

### `complete`

```cpp
void complete(std::exception_ptr error = {});
```

Completes the reader. If an error is supplied, subsequent writes rethrow it.

Effects:

- clears buffered accounting and pending-read state;
- clears writer pause state and notifies waiting writers and readers;
- later reads and advances throw `std::logic_error`;
- idempotent.

Unread data is no longer available for reading. Reader completion wakes an
already-blocked reader, which reports that the reader is completed.

## 7) Cancellation with `std::stop_token`

Supported blocking operations:

| Endpoint | Operation | Cancellation result |
|---|---|---|
| Writer | `write(..., stop_token)` | Number of bytes already written when cancellation is observed |
| Reader | `read(stop_token)` | Cancelled/false `read_result` |
| Reader | `read_at_least(n, stop_token)` | Cancelled/false `read_result` |

A default-constructed token preserves non-cancellable behavior.

A stop request:

- wakes the corresponding `condition_variable_any` wait, including a paused write;
- does not complete either endpoint;
- does not discard committed bytes;
- does not undo a previous successful read;
- does not create a pending read when cancellation occurs before a snapshot.

Read protocol and completion checks happen before the stop check. A stopped
read token therefore does not suppress `std::logic_error` for a completed reader
or pending read.

### Detecting a cancelled read

`read_result` has an explicit Boolean conversion:

```cpp
xtd::read_result result = reader.read(stop_token);

if (!result) {
    // The read was cancelled.
}
```

Cancellation is also available through `result.cancelled()`. Explicit
`cancel_pending_read()` returns a snapshot that requires advancement, unlike a
stop-token cancellation.

### Already-stopped tokens

```cpp
std::stop_source source;
source.request_stop();

xtd::read_result result = reader.read(source.get_token());
// !result

std::size_t written =
    writer.write("payload", source.get_token());
// written == 0 if the pipeline is not already completed
```

### Partial write policy

A caller must handle partial writes explicitly:

```cpp
const std::size_t written =
    writer.write(frame.data(), frame.size(), stop_token);

if (written != frame.size()) {
    // A frame prefix may already be in the stream.
    // Decide whether to complete, abort the protocol, or discard the pipeline.
}
```

Cancellation does not provide transactional framing.

### Pending read interaction

Cancellation only applies while obtaining a new snapshot.

Once a successful `read_result` exists, the caller must still call
`advance(...)`, even if its token is later stopped.

## 8) `xtd::read_result`

### Synopsis

```cpp
namespace xtd {

struct read_result {
    explicit read_result(const std::deque<data_segment>& segments,
                         bool completed, std::size_t& pending_read_size,
                         bool cancelled = false);
    explicit read_result(bool cancelled);
    read_result() = delete;
    read_result(const read_result&) = delete;
    read_result& operator=(const read_result&) = delete;
    read_result(read_result&&) noexcept = default;

    explicit constexpr
    operator bool() const noexcept;

    [[nodiscard]]
    const segmented_byte_view& buffer() const noexcept;

    [[nodiscard]]
    bool completed() const noexcept;

    [[nodiscard]]
    bool cancelled() const noexcept;
};

}
```

Normally results are obtained from a reader. The public constructors build a
snapshot from segments and set `pending_read_size`, or construct an empty result
with the supplied cancellation flag. Results are non-copyable and move-constructible.

### `operator bool`

```cpp
explicit operator bool() const noexcept;
```

Returns:

- `true` for a normal read result;
- `false` for a cancelled read.

### `buffer`

```cpp
const segmented_byte_view& buffer() const noexcept;
```

Returns the read snapshot.

The view is non-owning and references pipeline-managed storage.

### `completed`

```cpp
bool completed() const noexcept;
```

Reports the writer-completed state captured when the read result was created.

`completed()` can be `true` while `buffer()` is non-empty.

### Buffer lifetime

The reference returned by `buffer()` requires the read result to remain alive.
The range returned by `segments()` holds the snapshot descriptors independently,
but not the payload; its iterators require the range itself to remain alive.
Payload references, slices, spans and positions must not be used beyond the
matching `advance(...)`, reader completion, or pipeline destruction.
Do not retain them after advancing.

## 9) `xtd::segmented_byte_view`

Represents a logical byte range backed by zero or more segments.

### Key members

```cpp
position begin() const noexcept;
position end() const noexcept;

std::size_t size() const noexcept;
bool empty() const noexcept;
std::size_t segment_count() const noexcept;
bool is_single_segment() const noexcept;

// Returns a bidirectional range of std::span<const std::byte>.
auto segments() const noexcept;

segmented_byte_view slice(const position& end) const;

segmented_byte_view slice(
    const position& begin,
    const position& end) const;

segmented_byte_view slice(
    std::size_t begin_offset,
    const position& end) const;

segmented_byte_view slice(
    std::size_t begin_offset,
    std::size_t size) const;

void slice_in_place(const position& end);

void slice_in_place(
    const position& begin,
    const position& end);

void slice_in_place(
    std::size_t begin_offset,
    const position& end);

void slice_in_place(
    std::size_t begin_offset,
    std::size_t size);

const std::byte& operator[](std::size_t index) const;
const std::byte& operator[](const position& pos) const;
const std::byte& operator[](const xtd::from_end& from_end) const;

position position_of(const std::byte value) const;
position position_of(const char value) const;
position position_of_any(const std::span<const std::byte> values) const;
position position_of_any(const std::span<const char> values) const;
position position_of_sequence(const std::span<const std::byte> sequence) const;
position position_of_any(const std::string_view values) const;
position position_of_sequence(const std::string_view sequence) const;

std::size_t copy_to(
    std::span<std::byte> destination) const noexcept;

std::size_t copy_to(
    std::byte* destination,
    std::size_t destination_size) const;

std::size_t copy_to(
    std::vector<std::byte>& destination) const noexcept;

template<class T>
    requires (
        std::is_trivially_copyable_v<T> &&
        !std::is_convertible_v<T, std::string_view>)
bool copy_to(T& destination) const;

std::span<const std::byte> first_segment() const noexcept;
std::string_view as_string_view() const;

std::string to_string() const;
```

```cpp
struct from_end {
    std::size_t m_offset;
    constexpr from_end(std::size_t offset);
};
```

Views are obtained from read results and can be copied or sliced; their default
constructor is not public.

### Segment access

`segments()` exposes the currently sliced spans as a bidirectional range. It
does not copy payload bytes. This replaces the former contiguous span of span
descriptors; callers requiring contiguous descriptors must copy the range.

The returned range is a value independent of later changes to the view. Keep the
range alive while using its iterators; an iterator taken directly from a temporary
range would dangle. `first_segment()` returns the first payload span by value,
or an empty span for an empty view. `is_single_segment()` is true only for
exactly one segment; it is false for an empty view.

### Slicing

Position-based slices use offsets relative to the original read snapshot;
slices preserve those offsets. Offset-based slices are relative to the current
view's beginning. `slice(end)` uses the current view's beginning and an
exclusive end; `slice(begin_offset, size)` uses a relative offset and length.

Invalid ranges throw `std::out_of_range`.

`slice_in_place(...)` uses the same overload families as `slice(...)`, but
mutates the current view instead of returning a new one.

Example:

```cpp
xtd::segmented_byte_view working = sequence;
working.slice_in_place(working.begin(), newline);
```

### Indexing

`operator[](std::size_t)` indexes from the current view begin (`0`-based).

`operator[](position)` validates range.

`operator[](xtd::from_end{n})` indexes from the view end (`1`-based), where:

- `xtd::from_end{1}` is the last byte;
- `xtd::from_end{size()}` is the first byte.

Out-of-range indexing throws `std::out_of_range`.

### Searching

```cpp
xtd::position newline = sequence.position_of('\n');
```

Returns an invalid/default position when no match exists:

```cpp
if (xtd::position newline = sequence.position_of('\n')) {
    // Found.
}
```

`position_of_any(...)` finds the first byte matching any supplied byte or
character; an empty set returns an invalid position. Sequence searches can cross
segment boundaries. `position_of_sequence(...)` returns a matching position, or
an invalid/default position when no match exists. Its per-segment search checks
in-segment matches before boundary matches, so it does not always return the
earlier boundary match when both exist in the same segment. An empty pattern
returns an invalid/default position. Multi-segment sequence searches can be slow.

### Copying

Pointer/span/vector copies truncate to the smaller of source and destination
sizes.

```cpp
std::vector<std::byte> destination(128);
const std::size_t copied = sequence.copy_to(destination);
```

The pointer overload throws `std::invalid_argument` for a null destination
with non-zero size. Typed copying requires at least `sizeof(T)` source bytes,
throws `std::out_of_range` if insufficient, and copies exactly the destination
object size, returning `true`.

### Contiguous reads

`first_segment()` exposes the first segment, which need not cover the whole
view. `as_string_view()` exposes the whole view without copying only when it
has exactly one segment; otherwise, including an empty view, it throws
`std::logic_error`. Use `is_single_segment()` to check first.

### `to_string`

Copies the complete logical view into a `std::string`, preserving segment order.

## 10) `xtd::position`

A lightweight offset cursor.

Typical operations include:

```cpp
explicit position();                 // not found, offset 0
explicit position(std::size_t offset); // found
bool operator()() const noexcept;
explicit operator bool() const noexcept;

std::size_t sequence_offset() const noexcept;

position operator+(std::size_t offset) const noexcept;
position operator-(std::size_t offset) const noexcept;
position& operator+=(std::size_t offset) noexcept;
position& operator-=(std::size_t offset) noexcept;

position& operator++() noexcept;
position& operator--() noexcept;
position operator++(int) noexcept;
position operator--(int) noexcept;

bool operator==(const position&) const noexcept;
bool operator!=(const position&) const noexcept;
bool operator>(const position&) const noexcept;
bool operator<(const position&) const noexcept;
bool operator>=(const position&) const noexcept;
bool operator<=(const position&) const noexcept;
```

The Boolean conversion and call operator report whether the position was found;
comparisons use offsets only, ignoring that flag. `+` and `-` construct found
positions, while compound arithmetic and increment/decrement retain the flag.
Search results should be checked before using their offsets.

Position arithmetic:

- is `noexcept`;
- does not clamp;
- does not validate against a sequence end;
- uses unsigned `std::size_t` arithmetic.

A position can therefore be constructed past the end. Later slicing or
advancing rejects it.

Positions from older reads should be treated as stale after `advance(...)`.

## 11) `xtd::pipe_utils`

### Synopsis

```cpp
namespace xtd {

struct pipe_utils {
    static std::thread threaded_copy_file_from_path(
        const std::string& path,
        pipe_writer& writer,
        std::size_t chunk_size = 4096);

    template<byte_source Source>
    static std::thread threaded_copy_from(
        Source source,
        pipe_writer& writer,
        std::size_t chunk_size = 4096);
};

}
```

### File copy

Starts a joinable thread that reads a file in chunks, writes each chunk to the
pipeline, and completes the writer before exiting.

Throws before starting the thread when:

- `chunk_size == 0` (`std::invalid_argument`);
- the file cannot be opened by the initial probe (`std::ios_base::failure`).

Worker failures, including a failed reopen or read, complete the writer with
an exception which the reader can observe. Keep the writer and pipeline alive
until the returned thread has been joined.

### Generic copy (`threaded_copy_from`)

Starts a joinable thread that repeatedly calls a **byte source** and writes what
it returns to the pipeline. A byte source is any move-constructible callable
satisfying the `xtd::byte_source` concept:

```cpp
std::ptrdiff_t source(std::byte* buffer, std::size_t size);
// > 0 : number of bytes read into buffer
//   0 : end of stream
// < 0 : error
```

`xtd/pipelines.h` depends only on the standard library; OS-specific sources live
elsewhere. Sockets use `xtd::platform::socket_reader` from `xtd/platform.h`:

```cpp
#include <xtd/pipelines.h>
#include <xtd/platform.h>

std::thread copier = xtd::pipe_utils::threaded_copy_from(
    xtd::platform::socket_reader{socket}, writer);
```

Validation:

- zero chunk size throws `std::invalid_argument`;
- `socket_reader` throws `std::invalid_argument` for `xtd::platform::invalid_socket`.

The copy loop:

- stops when the source returns `0` (end of stream);
- completes the writer with an error on a negative value, an oversized count,
  or an exception from the source or writer.

The source must return no more than the supplied buffer size. Keep the writer
and pipeline alive until the thread is joined.

`socket_reader` retries interrupted receives (`EINTR` / `WSAEINTR`) and never
closes the socket.

### Cancellation limitation

The current `pipe_utils` helpers do not accept a `std::stop_token`.

They use the non-cancellable writer overload and can therefore remain blocked by
pipeline backpressure until reader progress or endpoint completion occurs.

A custom `std::jthread` loop can pass its token to `writer.write(...)`, but must
also account for blocking I/O in the source.

## 12) Semantics and guarantees

### Read/advance protocol

For each successful read:

1. inspect `result.buffer()`;
2. choose consumed and examined positions;
3. call exactly one `advance(...)` (or complete the reader to abandon the read);
4. perform the next read.

A stop-token-cancelled read requires no advance. A result returned by explicit
`cancel_pending_read()` is a snapshot and requires advancement.

Calling another read while a snapshot remains pending throws.

### Data availability and examined bytes

A read becomes eligible when:

- the writer completes; or
- data exists beyond the previously examined prefix and the minimum-size
  requirement is met.

Consequences:

- consume none, examine none: the same bytes can be returned again;
- consume none, examine all: the next read waits for new data, writer completion, or cancellation, unless the writer is blocked and no progress is possible;
- consume bytes: whole consumed segments are released and a paused writer may resume.

### Backpressure

Allocation and resumption use whole allocated segments, not just readable bytes;
see [Current threshold policy](#current-threshold-policy) for the exact checks.
A partially consumed segment still occupies its full allocation. A single write
may cross multiple pause/resume cycles.

### Completion

Writer completion:

- preserves buffered bytes;
- allows the reader to observe `completed() == true`;
- makes future non-empty writes fail.

Reader completion:

- discards buffered bytes;
- invalidates pending state;
- makes future reads and advances fail;
- wakes blocked writers.

### Cancellation

Cancellation:

- is operation-scoped;
- preserves endpoint state and bytes already written;
- returns a false read result or, when observed by a write, a partial count;
- wakes a paused write.

### Thread safety

Supported model:

- one logical writer;
- one logical reader;
- writer and reader may run concurrently.

Pipeline state transitions use internal synchronization, but the intended
protocol is single-writer/single-reader; the lock is not held for an entire
large write. Do not concurrently:

- call `read()` from multiple threads;
- advance while another thread processes the pending snapshot;
- reuse positions from another snapshot.

No fairness guarantee is provided.

### Notifications

A writer notifies a waiting reader after appending data.

Reader advancement can notify one paused writer when the resumption conditions
are met. Completion and explicit cancellation wake the relevant waits.

## 13) Complexity

Typical costs, excluding blocking and allocation:

| Operation | Typical complexity |
|---|---:|
| Append bytes | O(number of copied bytes) |
| Build read snapshot | O(number of segments) |
| Copy view | O(1) |
| Slice view | O(number of traversed segments) |
| Consume bytes | O(number of removed/partially advanced segments) |
| `position_of` | O(view size) |
| `copy_to` | O(number of copied bytes) |
| `to_string` | O(view size) |
| Position arithmetic | O(1) |

A read snapshot copies readable spans into a chain of descriptors. Copies and
slices share that chain without copying payload bytes. Building a non-empty
snapshot allocates descriptor storage; the payload remains in the pipeline arena.
Views remain valid only until the reader advances or completes.

## 14) How-to guides

### Configure backpressure

```cpp
xtd::pipeline pipe({
    .buffer_size = 4096,
    .resume_writer_threshold = 32 * 1024,
    .pause_writer_threshold = 128 * 1024,
});
```

Choose a pause threshold large enough for the largest frame that may remain
unconsumed during parsing. The pause threshold must fit at least one segment;
the resume threshold may be zero.

### Consume an entire snapshot

```cpp
xtd::read_result result = reader.read();

if (result) {
    const auto& buffer = result.buffer();
    process(buffer);
    reader.advance(buffer.end());
}
```

### Retain an incomplete suffix

```cpp
auto result = reader.read();
const auto& buffer = result.buffer();

xtd::position delimiter = buffer.position_of('\n');

if (delimiter) {
    process(buffer.slice(buffer.begin(), delimiter));
    reader.advance(delimiter + 1, buffer.end());
} else {
    reader.advance(buffer.begin(), buffer.end());
}
```

This consumes nothing and examines all data when no delimiter is found. If more
than one line may already be buffered, process all complete lines before marking
the suffix examined, as in the delimiter parser below.

### Read a minimum number of bytes

```cpp
auto result = reader.read_at_least(header_size, stop_token);

if (!result) {
    // Cancelled.
} else {
    const auto& buffer = result.buffer();
    if (buffer.size() >= header_size) {
        parse_header(buffer);
    }
    reader.advance(buffer.end());
}
```

Writer completion can still produce fewer bytes; the example consumes them too.

### Request cancellation of a write

```cpp
const std::size_t written =
    writer.write(payload.data(), payload.size(), stop_token);

if (written != payload.size()) {
    handle_partial_stream(written);
}
```

A stopped token also wakes a paused write; see section 7.

### Copy a view into a struct

```cpp
Header header{};

if (buffer.size() >= sizeof(header)) {
    (void)buffer.copy_to(header);
    // Native representation was copied.
}
```

An undersized buffer throws `std::out_of_range` if copied without the check.
Use explicit serialization for portable protocols.

## 15) Examples

### Cancellable reader loop

```cpp
#include <xtd/pipelines.h>

#include <stop_token>
#include <thread>

std::jthread start_parser(
    xtd::pipeline& pipe,
    void (*parse)(const xtd::segmented_byte_view&))
{
    return std::jthread([&pipe, parse](std::stop_token stop_token) {
        xtd::pipe_reader reader{pipe};

        while (true) {
            xtd::read_result result = reader.read(stop_token);

            if (!result) {
                break;
            }

            const xtd::segmented_byte_view& buffer = result.buffer();
            parse(buffer);
            reader.advance(buffer.end(), buffer.end());

            if (result.completed()) {
                break;
            }
        }
    });
}
```

Keep `pipe` alive until the returned thread is joined.

### Large writer with a cancellation token

The reader must continue making progress or complete the pipeline if the writer
is paused; a stop request alone may not unblock it. `payload` is a byte buffer.

```cpp
std::jthread producer([&](std::stop_token stop_token) {
    xtd::pipe_writer writer{pipe};

    const std::size_t written =
        writer.write(payload.data(), payload.size(), stop_token);

    if (written == payload.size()) {
        writer.complete();
    } else {
        // The reader may already have seen the written prefix.
        handle_cancelled_write(written);
        writer.complete();
    }
});
```

### Delimiter parser retaining an incomplete suffix

```cpp
while (xtd::read_result result = reader.read(stop_token)) {
    const auto& buffer = result.buffer();
    xtd::segmented_byte_view remaining = buffer;

    while (xtd::position newline = remaining.position_of('\n')) {
        process_line(
            remaining.slice(remaining.begin(), newline));

        remaining =
            remaining.slice(newline + 1, remaining.end());
    }

    if (result.completed() && !remaining.empty()) {
        handle_incomplete_final_line(remaining);
    }

    reader.advance(remaining.begin(), remaining.end());

    if (result.completed()) {
        break;
    }
}
```

### File ingestion with a cancellation token without `pipe_utils`

The token interrupts a paused pipeline write but does not interrupt file reads.

```cpp
std::jthread producer([&](std::stop_token stop_token) {
    std::ifstream input(path, std::ios::binary);
    std::vector<std::byte> buffer(4096);

    while (!stop_token.stop_requested() && input) {
        input.read(
            reinterpret_cast<char*>(buffer.data()),
            static_cast<std::streamsize>(buffer.size()));

        const std::size_t count =
            static_cast<std::size_t>(input.gcount());

        if (count == 0) {
            break;
        }

        const std::size_t written =
            writer.write(buffer.data(), count, stop_token);

        if (written != count) {
            break;
        }
    }

    writer.complete();
});
```

## See also

- [`tests/pipelines.cpp`](../tests/pipelines.cpp)
- [`tests/pipelines/pipeline_tests.h`](../tests/pipelines/pipeline_tests.h)
- [`tests/pipelines/segmented_byte_view_tests.h`](../tests/pipelines/segmented_byte_view_tests.h)
- [`tests/pipelines/custom_pool_resource_tests.h`](../tests/pipelines/custom_pool_resource_tests.h)
- [`tests/pipelines/position_tests.h`](../tests/pipelines/position_tests.h)
- [`include/xtd/pipelines.h`](../include/xtd/pipelines.h)
