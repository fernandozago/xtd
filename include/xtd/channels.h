#ifndef XTD_CHANNELS_H
#define XTD_CHANNELS_H

// =============================================================================
// xtd/channels.h - thread-safe, message-oriented producer/consumer channels
//
//   xtd::channel<T>         bounded or unbounded MPMC queue
//   xtd::channel_writer<T>  push / emplace / try_push / complete
//   xtd::channel_reader<T>  read / try_read / read_all / size
//
// Dependencies: C++23 standard library only.
// Documentation: docs/channels.md
// =============================================================================

#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <mutex>
#include <optional>
#include <queue>
#include <stop_token>
#include <utility>

// Workaround for GCC PR 121142 (https://gcc.gnu.org/bugzilla/show_bug.cgi?id=121142):
// std::generator may trigger a false-positive -Wnull-dereference warning.
#if defined(__GNUC__) && !defined(__clang__)
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wnull-dereference"
#endif

#include <generator>

#if defined(__GNUC__) && !defined(__clang__)
    #pragma GCC diagnostic pop
#endif

// =============================================================================
// Enumerations
// =============================================================================

namespace xtd
{
    enum class block_strategy : std::uint8_t
    {
        WAIT,
        TRY
    };

    enum class channel_read_errors : std::uint8_t {
        REQUEST_CANCELLED = 1,
        CHANNEL_EMPTY = 2,
    };
} // namespace xtd

// =============================================================================
// channel<T>
// =============================================================================

namespace xtd
{
    template<typename T>
    class channel_writer;

    template<typename T>
    class channel_reader;

    template<typename T>
    class channel
    {
    private:
        friend class channel_writer<T>;
        friend class channel_reader<T>;

        struct can_read_predicate
        {
            const channel& m_channel;

            bool operator()() const noexcept
            {
                return m_channel.m_writer_completed || !m_channel.m_queue.empty();
            }
        };

        struct can_write_predicate
        {
            const channel& m_channel;

            bool operator()() const noexcept
            {
                return m_channel.m_writer_completed || !m_channel.full();
            }
        };

        std::queue<T> m_queue{};

        std::condition_variable_any m_not_full{};
        std::condition_variable_any m_not_empty{};
        mutable std::mutex m_mutex{};

        std::size_t m_read_waiters = 0;
        std::size_t m_write_waiters = 0;

        const std::size_t m_capacity;

        bool m_writer_completed = false;

        bool full() const noexcept
        {
            return m_capacity > 0 && m_queue.size() >= m_capacity;
        }

        bool internal_wait_to_write(std::unique_lock<std::mutex>& lock, const std::stop_token stop_token)
        {
            if (!stop_token.stop_requested() && !m_writer_completed && full())
            {
                ++m_write_waiters;
                m_not_full.wait(lock, stop_token, can_write_predicate{*this});
                --m_write_waiters;
            }

            return !stop_token.stop_requested() && !m_writer_completed && !full();
        }

        template<typename... Args>
        bool emplace(const std::stop_token stop_token, const block_strategy strategy, Args&&... args)
        requires std::constructible_from<T, Args...>
        {
            std::unique_lock lock(m_mutex);

            if (strategy == block_strategy::WAIT)
            {
                if (!internal_wait_to_write(lock, stop_token)) {
                    return false;
                }
            }
            else {
                if (m_writer_completed || full()) {
                    return false;
                }
            }

            m_queue.emplace(std::forward<Args>(args)...);

            const bool notify = m_read_waiters != 0;
            lock.unlock();
            if (notify) {
                m_not_empty.notify_one();
            }

            return true;
        }

        void complete_writer()
        {
            {
                std::scoped_lock lock(m_mutex);
                m_writer_completed = true;
            }
            m_not_empty.notify_all();
            m_not_full.notify_all();
        }

        bool wait_to_read(const std::stop_token stop_token)
        {
            std::unique_lock lock(m_mutex);
            return internal_wait_to_read(lock, stop_token).has_value();
        }

        std::expected<void, channel_read_errors> internal_wait_to_read(std::unique_lock<std::mutex>& lock, const std::stop_token stop_token)
        {
            if (!stop_token.stop_requested() && !m_writer_completed && m_queue.empty())
            {
                ++m_read_waiters;
                m_not_empty.wait(lock, stop_token, can_read_predicate{*this});
                --m_read_waiters;
            }

            if (stop_token.stop_requested()) {
                return std::unexpected<channel_read_errors>(channel_read_errors::REQUEST_CANCELLED);
            }

            if (m_queue.empty()) {
                return std::unexpected<channel_read_errors>(channel_read_errors::CHANNEL_EMPTY);
            }

            return {};
        }

        std::expected<T, channel_read_errors> read(const std::stop_token stop_token, const block_strategy strategy)
        {
            std::unique_lock lock(m_mutex);

            if (strategy == block_strategy::WAIT)
            {
                if (const auto result = internal_wait_to_read(lock, stop_token); !result) {
                    return std::unexpected<channel_read_errors>(result.error());
                }
            }
            else {
                if (m_queue.empty()) {
                    return std::unexpected<channel_read_errors>(channel_read_errors::CHANNEL_EMPTY);
                }
            }

            std::expected<T, channel_read_errors> result(std::in_place, std::move(m_queue.front()));
            m_queue.pop();

            const bool notify = m_write_waiters != 0;
            lock.unlock();
            if (notify) {
                m_not_full.notify_one();
            }

            return result;
        }

        // This function is a generator that yields all items in the channel until the stop_token is requested or the channel is empty.
        // The improvement avoid moving/copying items out of the channel, instead it yields references to the items in the channel.
        std::generator<T> read_all(std::stop_token stop_token = {}) {
            while (!stop_token.stop_requested())
            {
                std::expected<T, channel_read_errors> result = read(stop_token, block_strategy::WAIT);
                if (!result) break;
                co_yield std::move(*result);
            }
        }

        [[nodiscard]]
        std::size_t size() const
        {
            std::lock_guard lock(m_mutex);
            return m_queue.size();
        }

    public:
        explicit channel(const std::size_t capacity = 0)
            : m_capacity(capacity)
        {
        }

        channel(const channel&) = delete;
        channel& operator=(const channel&) = delete;
        channel(channel&&) = delete;
        channel& operator=(channel&&) = delete;

        ~channel()
        {
            complete_writer();
        }
    };
}

// =============================================================================
// channel_writer<T>
// =============================================================================

namespace xtd
{
    template<typename T>
    class channel_writer
    {   
    private:
        channel<T>& m_channel;
        
    public:
        explicit channel_writer(channel<T>& channel) noexcept
            : m_channel(channel)
        {
        }

        [[nodiscard]]
        bool push(const T& value)
        requires std::copy_constructible<T>
        {
            return m_channel.emplace({}, block_strategy::WAIT, value);
        }

        [[nodiscard]]
        bool push(std::stop_token stop_token, const T& value)
        requires std::copy_constructible<T>
        {
            return m_channel.emplace(stop_token, block_strategy::WAIT, value);
        }

        [[nodiscard]]
        bool push(T&& value)
        requires std::move_constructible<T>
        {
            return m_channel.emplace({}, block_strategy::WAIT, std::move(value));
        }

        [[nodiscard]]
        bool push(std::stop_token stop_token, T&& value)
        requires std::move_constructible<T>
        {
            return m_channel.emplace(stop_token, block_strategy::WAIT, std::move(value));
        }

        template<typename... Args>
        [[nodiscard]]
        bool emplace(Args&&... args)
        requires std::constructible_from<T, Args...>
        {
            return m_channel.emplace({}, block_strategy::WAIT, std::forward<Args>(args)...);
        }

        template<typename... Args>
        [[nodiscard]]
        bool emplace(std::stop_token stop_token, Args&&... args)
        requires std::constructible_from<T, Args...>
        {
            return m_channel.emplace(stop_token, block_strategy::WAIT, std::forward<Args>(args)...);
        }

        [[nodiscard]]
        bool try_push(const T& value)
        requires std::copy_constructible<T>
        {
            return m_channel.emplace({}, block_strategy::TRY, value);
        }

        [[nodiscard]]
        bool try_push(T&& value)
        requires std::move_constructible<T>
        {
            return m_channel.emplace({}, block_strategy::TRY, std::move(value));
        }

        template<typename... Args>
        [[nodiscard]]
        bool try_emplace(Args&&... args)
        requires std::constructible_from<T, Args...>
        {
            return m_channel.emplace({}, block_strategy::TRY, std::forward<Args>(args)...);
        }

        void complete()
        {
            m_channel.complete_writer();
        }
    };
}

// =============================================================================
// channel_reader<T>
// =============================================================================

namespace xtd
{
    template<typename T>
    class channel_reader
    {

    private:
        channel<T>& m_channel;
        
    public:
        explicit channel_reader(channel<T>& channel) noexcept
            : m_channel(channel)
        {
        }

        [[nodiscard]]
        std::expected<T, channel_read_errors> try_read()
        {
            return m_channel.read({}, block_strategy::TRY);
        }

        [[nodiscard]]
        std::expected<T, channel_read_errors> read(std::stop_token stop_token = {})
        {
            return m_channel.read(stop_token, block_strategy::WAIT);
        }

        std::generator<T> read_all(std::stop_token stop_token = {}) {
            return m_channel.read_all(stop_token);
        }

        [[nodiscard]]
        bool wait_to_read(std::stop_token stop_token = {})
        {
            return m_channel.wait_to_read(stop_token);
        }

        [[nodiscard]]
        std::size_t size() const
        {
            return m_channel.size();
        }
    };
}

#endif // XTD_CHANNELS_H
