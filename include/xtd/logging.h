#ifndef XTD_LOGGING_H
#define XTD_LOGGING_H

// =============================================================================
// xtd/logging.h - asynchronous structured logger
//
//   xtd::logger              process-wide logger (logger::instance()) with pluggable sinks
//   LOG_TRACE ... LOG_FATAL  logging macros (and *_EX variants taking an exception)
//   xtd::log_level           trace, debug, information, warning, error, critical
//   xtd::log_message         formatted message + timestamp + source location
//   xtd::log_sink            console / file-descriptor sink (ANSI colors optional)
//   xtd::file_sink           file sink
//   xtd::otel_sink           OpenTelemetry (OTLP/HTTP JSON) sink, batched, own worker thread
//
// OpenTelemetry HTTP transport (only relevant when xtd::otel_sink is used):
//   XTD_OTEL_TRANSPORT_NATIVE  plain sockets, http only, no extra dependencies (default)
//   XTD_OTEL_TRANSPORT_CURL    libcurl, supports https; requires linking libcurl
// The CMake build defines one of them (option XTD_OTEL_TRANSPORT, AUTO picks libcurl
// when it is installed). OTEL_NATIVE_REQUEST is a legacy alias for the native transport.
// OTEL_DEBUG_TRANSPORT prints every OTEL request/response to stdout.
//
// Dependencies: C++23 standard library, xtd/channels.h, xtd/platform.h,
//               libcurl only with XTD_OTEL_TRANSPORT_CURL.
// Documentation: docs/logging.md
// =============================================================================

#include "channels.h"
#include "platform.h"

// -----------------------------------------------------------------------------
// OpenTelemetry transport selection
// -----------------------------------------------------------------------------
#if defined(OTEL_NATIVE_REQUEST) && !defined(XTD_OTEL_TRANSPORT_NATIVE)
#define XTD_OTEL_TRANSPORT_NATIVE
#endif

#if defined(XTD_OTEL_TRANSPORT_CURL) && defined(XTD_OTEL_TRANSPORT_NATIVE)
#error "Define only one of XTD_OTEL_TRANSPORT_CURL or XTD_OTEL_TRANSPORT_NATIVE"
#endif

#if !defined(XTD_OTEL_TRANSPORT_CURL) && !defined(XTD_OTEL_TRANSPORT_NATIVE)
#define XTD_OTEL_TRANSPORT_NATIVE
#endif

#ifdef XTD_OTEL_TRANSPORT_CURL
#include <curl/curl.h>
#endif

// -----------------------------------------------------------------------------
// Standard library
// -----------------------------------------------------------------------------
#include <array>
#include <cctype>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <format>
#include <iterator>
#include <memory>
#include <mutex>
#include <optional>
#include <source_location>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <typeinfo>
#include <utility>
#include <vector>

#ifdef OTEL_DEBUG_TRANSPORT
#include <print>
#endif
namespace xtd_logging_tests {
    struct LoggingTests;
}

namespace xtd
{

    // =============================================================================
    // Log levels and messages
    // =============================================================================

    enum class log_level {
        trace,
        debug,
        information,
        warning,
        error,
        critical
    };

    // <excpt.h> (pulled in by <windows.h>) defines a function-like `exception_info()` macro.
    // Suspend it while declaring xtd::exception_info so the header works in any include order.
#pragma push_macro("exception_info")
#undef exception_info

    struct exception_info {
        std::string type;
        std::string message;

        exception_info(const std::exception& ex)
            : type(typeid(ex).name())
            , message(ex.what())
        {}
    };

#pragma pop_macro("exception_info")

    struct log_message {

        virtual ~log_message() = default;

        virtual const std::string& get_formatted_message() const = 0;
        virtual const std::vector<std::string>& get_formatted_args() const = 0;

        const std::string_view format() const { return m_format; }
        const std::source_location& location() const { return m_location; }
        const log_level& level() const { return m_level; }
        const std::chrono::system_clock::time_point& timestamp() const { return m_timestamp; }
        const exception_info& exception() const { return *m_exception; }
        bool has_exception() const { return m_exception.has_value(); }

        std::tuple<std::string, int, std::string> get_timestamp(bool use_local_time) const {
            const auto time = std::chrono::system_clock::to_time_t(m_timestamp);

            std::tm tm{};
            if (!(use_local_time ? platform::to_local_time(time, tm) : platform::to_utc_time(time, tm))) {
                tm = {};
            }

            char buffer[32];
            std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%S", &tm);

            const auto microseconds =
                std::chrono::duration_cast<std::chrono::microseconds>(m_timestamp.time_since_epoch()).count() % 1'000'000;

            std::string tz = "Z";

            if (use_local_time) {
                char timezone_buffer[8];
                std::strftime(timezone_buffer, sizeof(timezone_buffer), "%z", &tm);

                tz = timezone_buffer;
                if (tz.size() == 5) {
                    tz.insert(3, ":");
                }
            }

            return { buffer, static_cast<int>(microseconds), tz };
        }


    protected:
        log_message(std::optional<exception_info>&& ex_info, std::source_location&& location, log_level level, std::string_view format)
            : m_timestamp{ std::chrono::system_clock::now() }
            , m_exception{ std::move(ex_info) }
            , m_format{ format }
            , m_location{ std::move(location) }
            , m_level{ level }
        {}

        std::chrono::system_clock::time_point m_timestamp;
        std::optional<exception_info> m_exception;
        std::string m_format;
        std::source_location m_location;
        log_level m_level;

    private:
        template <typename... Args>
        friend struct log_message_impl;
    };

    template <typename... Args>
    struct log_message_impl : public log_message {

    private:
        template <typename T>
        static auto own(T&& value) {
            using raw_t = std::remove_reference_t<T>;
            using type = std::remove_cvref_t<T>;

            if constexpr (std::is_same_v<type, std::string_view>) {
                return std::string{ value };
            }
            else if constexpr (std::is_array_v<raw_t> && std::is_same_v<std::remove_cv_t<std::remove_extent_t<raw_t>>, char>) {
                return std::string{ value };
            }
            else if constexpr (std::is_pointer_v<type> && std::is_same_v<std::remove_cv_t<std::remove_pointer_t<type>>, char>) {
                return std::string{ value ? value : "" };
            }
            else {
                return type{ std::forward<T>(value) };
            }
        }

        template <typename T>
        using owned_t = decltype(own(std::declval<T>()));

        std::tuple<owned_t<Args>...> m_args;

    private:
        mutable std::once_flag m_format_once;
        mutable std::once_flag m_format_args_once;
        mutable std::string m_formatted_message;
        mutable std::vector<std::string> m_formatted_args;

        const std::string& get_formatted_message() const override
        {
            std::call_once(m_format_once, [this] {
                m_formatted_message.reserve(128);

                try {
                    std::apply([&](const auto&... values) {
                        std::vformat_to(std::back_inserter(m_formatted_message), m_format, std::make_format_args(values...));
                        }, m_args);
                }
                catch (const std::exception& ex) {
                    m_formatted_message = std::format("Error formatting message: {} -> format=`{}`", ex.what(), m_format);
                }
                });

            return m_formatted_message;
        }

        const std::vector<std::string>& get_formatted_args() const override {
            std::call_once(m_format_args_once, [this] {
                m_formatted_args.reserve(sizeof...(Args));

                std::apply([this](const auto&... args) {
                    (m_formatted_args.push_back(std::format("{}", args)), ...);
                    }, m_args);
                });

            return m_formatted_args;
        }

    public:
        log_message_impl(std::optional<exception_info>&& ex_info, std::source_location&& location, log_level level, std::format_string<Args...> format, Args&&... args)
            : log_message{ std::forward<std::optional<exception_info>>(ex_info), std::forward<std::source_location>(location), level, std::string{ format.get() } }
            , m_args{ own(std::forward<Args>(args))... }
        {}
    };

    // =============================================================================
    // Sink options
    // =============================================================================

    namespace utils
    {
        inline void validate_required_string(std::string_view name, const std::string& value)
        {
            if (value.empty())
                throw std::invalid_argument{ std::string{ name } + " cannot be empty" };

            bool has_non_whitespace = false;
            for (const char ch : value) 
            {
                if (!std::isspace(static_cast<unsigned char>(ch))) 
                {
                    has_non_whitespace = true;
                    break;
                }
            }

            if (!has_non_whitespace)
                throw std::invalid_argument{ std::string{ name } + " cannot be empty or whitespace" };
        }

        inline void validate_optional_non_whitespace_string(std::string_view name, const std::string& value)
        {
            if (!value.empty()) validate_required_string(name, value);
        }
    }

    struct log_sink_opts {
        log_level min_log_level = log_level::information;
        platform::file_descriptor fd = platform::stdout_file_descriptor;
        bool use_local_time = true;
        bool use_structured_log = false;
        bool use_colors = true;
        bool flush_on_write = true;

        void validate() const {}
    };

    struct file_sink_opts {
        log_level min_log_level = log_level::information;
        std::string file_path;
        bool use_local_time = true;
        bool flush_on_write = true;

        void validate() const {
            utils::validate_required_string("file_path", file_path);
        }
    };

    // =============================================================================
    // log_sink (console / file descriptor)
    // =============================================================================

    class log_sink {
    private:
        log_sink_opts m_opts;
        bool m_own_channel;

        static constexpr std::array<std::string_view, 6> plain_level_strings{
            "TRACE", "DEBUG", "INFO.",
            "WARN.", "ERROR", "FATAL"
        };

        static constexpr std::array<std::string_view, 6> colored_level_strings{
            "\033[90mTRACE\033[0m", "\033[36mDEBUG\033[0m", "\033[32mINFO.\033[0m",
            "\033[33mWARN.\033[0m", "\033[31mERROR\033[0m", "\033[35mFATAL\033[0m"
        };

    public:
        friend struct xtd_logging_tests::LoggingTests;

        explicit log_sink(const log_sink_opts& opts, bool own_channel = false)
            : m_opts(opts)
            , m_own_channel(own_channel)
            , m_fd(opts.fd)
        {
            m_opts.validate();

            if (m_opts.use_colors) {
                // Windows consoles only render ANSI colors once virtual terminal processing is enabled.
                (void)platform::enable_virtual_terminal(m_fd);
            }
        }

        virtual ~log_sink() = default;

        bool own_channel() const noexcept {
            return m_own_channel;
        }

        virtual void write(const std::shared_ptr<log_message>& message) {
            if (message->level() < m_opts.min_log_level) {
                return;
            }

            write_message_log(message);
        }

    protected:
        platform::file_descriptor m_fd = platform::invalid_file_descriptor;

        void write_message_log(const std::shared_ptr<log_message>& message) const {
            const auto [fmtd_dt_tm, us, tz] = message->get_timestamp(m_opts.use_local_time);
            const std::string_view& level_str = m_opts.use_colors
                ? colored_level_strings[static_cast<std::size_t>(message->level())]
                : plain_level_strings[static_cast<std::size_t>(message->level())];

            const std::source_location& location = message->location();

            if (message->has_exception()) {
                static constexpr std::string_view log_format = "[{}.{:06}{}] {} <{}:{}> {}\n    -> [Exception] {}: {}\n";
                const exception_info& ex_info = message->exception();
                write_to_output(std::format(log_format,
                    fmtd_dt_tm, us, tz,
                    level_str,
                    location.file_name(), location.line(),
                    message->get_formatted_message(),
                    ex_info.type,
                    ex_info.message
                ));
            }
            else {
                static constexpr std::string_view log_format = "[{}.{:06}{}] {} <{}:{}> {}\n";
                write_to_output(std::format(log_format,
                    fmtd_dt_tm, us, tz,
                    level_str,
                    location.file_name(), location.line(),
                    message->get_formatted_message()
                ));
            }
        }

        virtual void write_to_output(std::string_view data) const {
            if (!platform::fd_write_all(m_fd, data)) {
                return;
            }

            if (m_opts.flush_on_write) {
                (void)platform::fd_sync(m_fd);
            }
        }
    };

    // =============================================================================
    // file_sink
    // =============================================================================

    class file_sink : public log_sink {
    private:
        std::string m_file_path;

    public:
        explicit file_sink(const file_sink_opts& opts)
            : log_sink(log_sink_opts{
                .min_log_level = opts.min_log_level,
                .use_local_time = opts.use_local_time,
                .use_colors = false,
                .flush_on_write = opts.flush_on_write,
                })
                , m_file_path(opts.file_path)
        {
            opts.validate();
            open_file();
        }

        file_sink(const file_sink&) = delete;
        file_sink& operator=(const file_sink&) = delete;
        file_sink(file_sink&&) = default;
        file_sink& operator=(file_sink&&) = default;

        ~file_sink() {
            if (m_fd != platform::invalid_file_descriptor) {
                (void)platform::fd_close(m_fd);
            }
        }

    private:
        void open_file() {
            std::filesystem::path path{ m_file_path };
            std::filesystem::path parent_path = path.parent_path();
            if (!parent_path.empty() && !std::filesystem::exists(parent_path)) {
                std::filesystem::create_directories(parent_path);
            }

            const platform::file_descriptor fd = platform::fd_open_for_write(m_file_path);
            if (fd == platform::invalid_file_descriptor) {
                throw std::runtime_error{ "failed to open log file: " + m_file_path };
            }

            m_fd = fd;
        }
    };

    // =============================================================================
    // logger and LOG_* macros
    // =============================================================================

    class logger {
    public:
        logger()
            : m_channel{}
            , m_writer{ m_channel }
            , m_sinks{}
            , m_worker{ std::jthread{ process_logs, std::ref(m_channel), std::ref(m_sinks) } }
        {}

        ~logger() {
            m_writer.complete();
            if (m_worker.joinable()) {
                m_worker.join();
            }
        }

        logger(const logger&) = delete;
        logger& operator=(const logger&) = delete;

        static logger& instance() {
            static logger instance;
            return instance;
        }

        template<typename T, typename... Args>
        void add_sink(Args&&... args) {
            std::unique_ptr<T> sink = std::make_unique<T>(std::forward<Args>(args)...);
            if (sink->own_channel()) {
                m_own_channel_sinks.push_back(std::move(sink));
            }
            else {
                m_sinks.push_back(std::move(sink));
            }
        }

        template<typename... Args>
        void log(std::optional<exception_info>&& ex, std::source_location&& location, log_level level, std::format_string<Args...> format, Args&&... args) {
            // Create a log message and push it to the channel for processing by the sinks.
            std::shared_ptr<log_message_impl<Args...>> message = std::make_shared<log_message_impl<Args...>>(
                std::forward<std::optional<exception_info>>(ex),
                std::forward<std::source_location>(location),
                level,
                format,
                std::forward<Args>(args)...
            );

            for (const auto& sink : m_own_channel_sinks) {
                // Push a copy of the message to each sink that owns its own channel.
                sink->write(message);
            }

            if (!m_sinks.empty()) {
                // Move the message to the main channel for processing by the sinks that share the channel.
                (void)m_writer.try_push(std::move(message));
            }
        }
    private:
        xtd::channel<std::shared_ptr<log_message>> m_channel;
        xtd::channel_writer<std::shared_ptr<log_message>> m_writer;
        std::vector<std::unique_ptr<log_sink>> m_sinks;
        std::vector<std::unique_ptr<log_sink>> m_own_channel_sinks;
        std::jthread m_worker;

        static void process_logs(xtd::channel<std::shared_ptr<log_message>>& channel, std::vector<std::unique_ptr<log_sink>>& sinks) {
            xtd::channel_reader<std::shared_ptr<log_message>> reader{ channel };

            for (const auto& message : reader.read_all()) {
                for (const auto& sink : sinks) {
                    sink->write(message);
                }
            }
        }
    };

#define LOG(level, format, ...) \
        logger::instance().log( \
            std::nullopt, std::source_location::current(), level, format __VA_OPT__(,) __VA_ARGS__ \
        )

#define LOG_EX(ex, level, format, ...) \
        logger::instance().log( \
            std::make_optional(xtd::exception_info{ex}), std::source_location::current(), level, format __VA_OPT__(,) __VA_ARGS__ \
        )

#define LOG_TRACE(...) \
        LOG(xtd::log_level::trace, __VA_ARGS__)

#define LOG_DEBUG(...) \
        LOG(xtd::log_level::debug, __VA_ARGS__)

#define LOG_INFO(...) \
        LOG(xtd::log_level::information, __VA_ARGS__)

#define LOG_WARN(...) \
        LOG(xtd::log_level::warning, __VA_ARGS__)

#define LOG_WARN_EX(ex, ...) \
        LOG_EX(ex, xtd::log_level::warning, __VA_ARGS__)

#define LOG_ERROR(...) \
        LOG(xtd::log_level::error, __VA_ARGS__)

#define LOG_ERROR_EX(ex, ...) \
        LOG_EX(ex, xtd::log_level::error, __VA_ARGS__)

#define LOG_FATAL(...) \
        LOG(xtd::log_level::critical, __VA_ARGS__)

#define LOG_FATAL_EX(ex, ...) \
        LOG_EX(ex, xtd::log_level::critical, __VA_ARGS__)

    // #############################################################################
    //
    //   OpenTelemetry sink
    //
    // #############################################################################

    // =============================================================================
    // Options
    // =============================================================================

    struct otel_sink_opts {
        log_level min_log_level = log_level::information;
        std::string endpoint;
        std::string auth_token = "";
        std::string service_namespace;
        std::string service_name;
        std::string service_version;
        std::string service_instance_id;
        std::string environment_name;
        std::size_t batch_size = 100;

        bool use_local_time = false;

        void validate() const {
            utils::validate_required_string("endpoint", endpoint);
            utils::validate_required_string("service_namespace", service_namespace);
            utils::validate_required_string("service_name", service_name);
            utils::validate_required_string("service_version", service_version);
            utils::validate_required_string("service_instance_id", service_instance_id);
            utils::validate_required_string("environment_name", environment_name);
            utils::validate_optional_non_whitespace_string("auth_token", auth_token);

            if (batch_size == 0) {
                throw std::invalid_argument{ "batch_size must be greater than zero" };
            }
        }
    };

    // =============================================================================
    // Transport interface
    // =============================================================================

    struct otel_transport_base {
        std::string m_host;
        std::string m_path;
        std::string m_request_prefix;
        bool m_ipv6 = false;
        int m_port = 80;

        virtual ~otel_transport_base() = default;
        virtual void send(std::string_view json_body) const = 0;
    };

    // =============================================================================
    // OTLP JSON serializer
    // =============================================================================

    namespace otel_serializer {

        static constexpr std::array<std::string_view, 6> severity_texts{
            "TRACE", "DEBUG", "INFO", "WARN", "ERROR", "FATAL"
        };

        static std::string escape_json(std::string_view value)
        {
            std::string result;
            result.reserve(value.size());

            for (const char c : value) {
                switch (c) {
                case '"':  result += "\\\""; break;
                case '\\': result += "\\\\"; break;
                case '\b': result += "\\b";  break;
                case '\f': result += "\\f";  break;
                case '\n': result += "\\n";  break;
                case '\r': result += "\\r";  break;
                case '\t': result += "\\t";  break;

                default:
                    if (static_cast<unsigned char>(c) < 0x20) {
                        result += std::format(
                            "\\u{:04x}",
                            static_cast<unsigned char>(c));
                    }
                    else {
                        result += c;
                    }
                }
            }

            return result;
        }

        inline static std::string serialize_record(const log_message& message)
        {
            const auto level = static_cast<std::size_t>(message.level());

            const auto time_nanos =
                std::chrono::duration_cast<std::chrono::nanoseconds>(
                    message.timestamp().time_since_epoch()).count();

            std::string json = std::format(
                "{{"
                "\"timeUnixNano\":\"{}\","
                "\"severityNumber\":{},"
                "\"severityText\":\"{}\","
                "\"body\":{{\"stringValue\":\"{}\"}},"
                "\"attributes\":[",
                time_nanos,
                1 + level * 4,
                severity_texts[level],
                escape_json(message.get_formatted_message()));

            bool first = true;

            const auto attribute = [&](std::string_view key, std::string_view value) {
                if (!first) json += ',';
                first = false;
                json += std::format("{{\"key\":\"{}\",\"value\":{}}}", key, value);
                };
            const auto string_attribute = [&](std::string_view key, std::string_view value) {
                attribute(key, std::format("{{\"stringValue\":\"{}\"}}", escape_json(value)));
                };

            string_attribute("log.format", message.format());

            const auto args = message.get_formatted_args();

            if (!args.empty()) {
                std::string values;

                for (std::size_t i = 0; i < args.size(); ++i) {
                    if (i) values += ',';

                    values += std::format("{{\"key\":\"arg{}\",\"value\":{{\"stringValue\":\"{}\"}}}}",
                        i, escape_json(args[i]));
                }

                attribute("log.args",
                    std::format("{{\"kvlistValue\":{{\"values\":[{}]}}}}", values));
            }

            const std::source_location& location = message.location();
            string_attribute("code.file.path", std::format("{}:{}", location.file_name(), location.line()));
            string_attribute("code.function.name", location.function_name());

            if (message.has_exception()) {
                const exception_info& ex = message.exception();
                string_attribute("exception.type", ex.type);
                string_attribute("exception.message", ex.message);
            }

            json += "]}";

            return json;
        }

    } // namespace otel_serializer

#ifdef XTD_OTEL_TRANSPORT_CURL

// =============================================================================
// libcurl transport
// =============================================================================

    struct otel_curl_transport : otel_transport_base {
        CURL* m_curl = nullptr;
        curl_slist* m_headers = nullptr;

        explicit otel_curl_transport(const otel_sink_opts& opts)
        {
            m_curl = curl_easy_init();
            if (!m_curl) {
                throw std::runtime_error{ "curl_easy_init failed" };
            }

            auto append_header = [this](const char* header) {
                curl_slist* result = curl_slist_append(m_headers, header);
                if (!result) {
                    throw std::runtime_error{ "curl_slist_append failed" };
                }

                m_headers = result;
                };

            try {
                append_header("Content-Type: application/json");

                if (!opts.auth_token.empty()) {
                    const std::string auth = std::format("Authorization: {}", opts.auth_token);
                    append_header(auth.c_str());
                }

                const std::string stream = std::format("stream-name: {}", opts.service_namespace);
                append_header(stream.c_str());

                check_setopt(curl_easy_setopt(m_curl, CURLOPT_URL, opts.endpoint.c_str()), "CURLOPT_URL");
                check_setopt(curl_easy_setopt(m_curl, CURLOPT_HTTPHEADER, m_headers), "CURLOPT_HTTPHEADER");
                check_setopt(curl_easy_setopt(m_curl, CURLOPT_POST, 1L), "CURLOPT_POST");
                check_setopt(curl_easy_setopt(m_curl, CURLOPT_WRITEFUNCTION, &discard_response), "CURLOPT_WRITEFUNCTION");

                // Avoid signal-based behavior when used from worker threads.
                check_setopt(curl_easy_setopt(m_curl, CURLOPT_NOSIGNAL, 1L), "CURLOPT_NOSIGNAL");
                check_setopt(curl_easy_setopt(m_curl, CURLOPT_CONNECTTIMEOUT_MS, 1000L), "CURLOPT_CONNECTTIMEOUT_MS");
                check_setopt(curl_easy_setopt(m_curl, CURLOPT_TIMEOUT_MS, 3000L), "CURLOPT_TIMEOUT_MS");
            }
            catch (...) {
                if (m_curl) {
                    curl_easy_cleanup(m_curl);
                    m_curl = nullptr;
                }

                if (m_headers) {
                    curl_slist_free_all(m_headers);
                    m_headers = nullptr;
                }

                throw;
            }
        }

        ~otel_curl_transport()
        {
            if (m_curl) {
                curl_easy_cleanup(m_curl);
            }

            if (m_headers) {
                curl_slist_free_all(m_headers);
            }
        }

        otel_curl_transport(const otel_curl_transport&) = delete;
        otel_curl_transport& operator=(const otel_curl_transport&) = delete;

        void send(std::string_view json_body) const override
        {
#ifdef OTEL_DEBUG_TRANSPORT
            std::println("-> Request: {}", json_body);

            std::string response;

            if (curl_easy_setopt(m_curl, CURLOPT_WRITEFUNCTION, &write_response) != CURLE_OK) {
                std::println("<- Response [Error: failed to set write callback]");
                return;
            }

            if (curl_easy_setopt(m_curl, CURLOPT_WRITEDATA, &response) != CURLE_OK) {
                std::println("<- Response [Error: failed to set response buffer]");
                return;
            }
#endif

            if (curl_easy_setopt(m_curl, CURLOPT_POSTFIELDS, json_body.data()) != CURLE_OK) {
#ifdef OTEL_DEBUG_TRANSPORT
                std::println("<- Response [Error: failed to set request body]");
#endif
                return;
            }

            if (curl_easy_setopt(
                m_curl,
                CURLOPT_POSTFIELDSIZE_LARGE,
                static_cast<curl_off_t>(json_body.size())) != CURLE_OK) {
#ifdef OTEL_DEBUG_TRANSPORT
                std::println("<- Response [Error: failed to set request body size]");
#endif
                return;
            }

            const CURLcode result = curl_easy_perform(m_curl);

#ifdef OTEL_DEBUG_TRANSPORT
            if (result != CURLE_OK) {
                std::println("<- Response [Error: {}]", curl_easy_strerror(result));
                return;
            }

            long status_code = 0;
            curl_easy_getinfo(m_curl, CURLINFO_RESPONSE_CODE, &status_code);

            std::println("<- Response [StatusCode={}] -> {}", status_code, response);
#else
            (void)result;
#endif
        }

    private:
        static void check_setopt(CURLcode result, std::string_view option)
        {
            if (result != CURLE_OK) {
                throw std::runtime_error{
                    std::format("{} failed: {}", option, curl_easy_strerror(result))
                };
            }
        }

        static size_t discard_response(char*, size_t size, size_t count, void*)
        {
            return size * count;
        }

#ifdef OTEL_DEBUG_TRANSPORT
        static size_t write_response(char* data, size_t size, size_t count, void* user_data)
        {
            const size_t data_size = size * count;

            auto& response = *static_cast<std::string*>(user_data);
            response.append(data, data_size);

            return data_size;
        }
#endif
    };

#else // XTD_OTEL_TRANSPORT_NATIVE

// =============================================================================
// Native socket transport (http only)
// =============================================================================

    struct otel_native_transport : otel_transport_base {

        static constexpr std::chrono::milliseconds connect_timeout{ 1000 };
        static constexpr std::chrono::milliseconds io_timeout{ 3000 };

#ifdef XTD_PLATFORM_WINDOWS
        // The transport can outlive the process-wide socket runtime during static destruction.
        platform::detail::winsock_runtime m_socket_runtime;
#endif

        explicit otel_native_transport(const otel_sink_opts& opts)
        {
#ifdef XTD_PLATFORM_WINDOWS
            if (m_socket_runtime.result() != 0) {
                throw std::system_error{ m_socket_runtime.result(), std::system_category(), "WSAStartup failed" };
            }
#endif
            parse_endpoint(opts.endpoint);
            build_request_prefix(opts);
        }

        static std::string host_header_for(std::string_view host, bool is_ipv6, int port)
        {
            return is_ipv6
                ? std::format("[{}]:{}", host, port)
                : std::format("{}:{}", host, port);
        }

        void build_request_prefix(const otel_sink_opts& opts)
        {
            const std::string host_header = host_header_for(m_host, m_ipv6, m_port);

            std::string request_prefix = std::format(
                "POST {} HTTP/1.1\r\n"
                "Host: {}\r\n",
                m_path, host_header);

            if (!opts.auth_token.empty()) {
                request_prefix += std::format("Authorization: {}\r\n", opts.auth_token);
            }

            request_prefix += std::format("stream-name: {}\r\n", opts.service_namespace);
            request_prefix +=
                "Content-Type: application/json\r\n"
                "Connection: close\r\n";

            m_request_prefix = std::move(request_prefix);
        }

        void send(std::string_view json_body) const override
        {
            const std::string content_length = std::format("Content-Length: {}\r\n\r\n", json_body.size());

#ifdef OTEL_DEBUG_TRANSPORT
            std::string request;
            request.reserve(m_request_prefix.size() + content_length.size() + json_body.size());
            request += m_request_prefix;
            request += content_length;
            request += json_body;
            std::println("-> Request: {}", request);
#endif

            const platform::socket_handle socket = connect_to_host();

            if (!platform::is_valid_socket(socket)) {
#ifdef OTEL_DEBUG_TRANSPORT
                std::println("<- Response [Error: failed to connect to {}:{}]", m_host, m_port);
#endif
                return;
            }

            if (!platform::socket_send_all(socket, m_request_prefix)
                || !platform::socket_send_all(socket, content_length)
                || !platform::socket_send_all(socket, json_body)) {
#ifdef OTEL_DEBUG_TRANSPORT
                std::println("<- Response [Error: send failed]");
#endif
                (void)platform::close_socket(socket);
                return;
            }

#ifdef OTEL_DEBUG_TRANSPORT
            const std::string response = read_response(socket);
            std::println("<- Response [StatusCode={}] -> {}", parse_status_code(response), response);
#else
            discard_response(socket);
#endif
            (void)platform::close_socket(socket);
        }

    private:
        void parse_endpoint(std::string endpoint)
        {
            constexpr std::string_view http_prefix = "http://";
            constexpr std::string_view https_prefix = "https://";

            if (endpoint.starts_with(https_prefix)) {
                throw std::invalid_argument{ "https is not supported by this transport" };
            }

            if (endpoint.starts_with(http_prefix)) {
                endpoint.erase(0, http_prefix.size());
            }

            const std::size_t slash = endpoint.find('/');

            const std::string authority =
                slash == std::string::npos
                ? endpoint
                : endpoint.substr(0, slash);

            m_path =
                slash == std::string::npos
                ? "/"
                : endpoint.substr(slash);

            if (authority.empty()) {
                throw std::invalid_argument{ "invalid endpoint host" };
            }

            if (authority.front() == '[') {
                m_ipv6 = true;

                const std::size_t closing_bracket = authority.find(']');

                if (closing_bracket == std::string::npos) {
                    throw std::invalid_argument{ "invalid endpoint host" };
                }

                m_host = authority.substr(1, closing_bracket - 1);

                if (closing_bracket + 1 < authority.size()) {
                    if (authority[closing_bracket + 1] != ':') {
                        throw std::invalid_argument{ "invalid endpoint" };
                    }

                    m_port = parse_port(authority.substr(closing_bracket + 2));
                }
            }
            else {
                const std::size_t colon = authority.rfind(':');

                if (colon == std::string::npos) {
                    m_host = authority;
                }
                else {
                    m_host = authority.substr(0, colon);
                    m_port = parse_port(authority.substr(colon + 1));
                }
            }

            if (m_host.empty()) {
                throw std::invalid_argument{ "invalid endpoint host" };
            }
        }

        [[nodiscard]]
        static int parse_port(const std::string& value)
        {
            if (value.empty()) {
                throw std::invalid_argument{ "invalid endpoint port" };
            }

            std::size_t parsed = 0;
            const int port = std::stoi(value, &parsed);

            if (parsed != value.size() || port <= 0 || port > 65535) {
                throw std::invalid_argument{ "invalid endpoint port" };
            }

            return port;
        }

        // Resolves the endpoint and returns a connected, blocking socket (or invalid_socket on failure).
        [[nodiscard]]
        platform::socket_handle connect_to_host() const
        {
            addrinfo hints{};
            hints.ai_family = AF_UNSPEC;
            hints.ai_socktype = SOCK_STREAM;
            hints.ai_protocol = IPPROTO_TCP;

            addrinfo* addresses = nullptr;
            const std::string port = std::to_string(m_port);
            const int gai_result = ::getaddrinfo(m_host.c_str(), port.c_str(), &hints, &addresses);

            if (gai_result != 0) {
#ifdef OTEL_DEBUG_TRANSPORT
#ifdef XTD_PLATFORM_WINDOWS
                std::println("OTEL: getaddrinfo failed: {}", ::gai_strerrorA(gai_result));
#else
                std::println("OTEL: getaddrinfo failed: {}", ::gai_strerror(gai_result));
#endif
#endif
                return platform::invalid_socket;
            }

            platform::socket_handle socket = platform::invalid_socket;

            for (const addrinfo* address = addresses; address != nullptr; address = address->ai_next) {
                socket = platform::detail::open_socket_initialized(address->ai_family, address->ai_socktype, address->ai_protocol);

                if (!platform::is_valid_socket(socket)) {
                    continue;
                }

                if (!platform::connect_with_timeout(socket, address->ai_addr, address->ai_addrlen, connect_timeout)) {
                    (void)platform::close_socket(socket);
                    socket = platform::invalid_socket;
                    continue;
                }

                (void)platform::set_io_timeout(socket, io_timeout);
                break;
            }

            ::freeaddrinfo(addresses);
            return socket;
        }

        static void discard_response(platform::socket_handle socket)
        {
            char buffer[4096];
            while (true) {
                const platform::socket_io_result received = platform::socket_receive(socket, buffer, sizeof(buffer));
                if (received > 0) continue;
                if (received < 0 && platform::is_interrupted(platform::last_socket_error())) continue;
                break;
            }
        }

#ifdef OTEL_DEBUG_TRANSPORT
        static int parse_status_code(std::string_view response)
        {
            const auto sp1 = response.find(' ');
            if (sp1 == std::string_view::npos) return 0;
            const auto sp2 = response.find_first_of(" \r\n", sp1 + 1);
            int code = 0;
            for (char c : response.substr(sp1 + 1, sp2 == std::string_view::npos ? sp2 : sp2 - sp1 - 1)) {
                if (c < '0' || c > '9') return 0;
                code = code * 10 + (c - '0');
            }
            return code;
        }

        static std::string read_response(platform::socket_handle socket)
        {
            std::string response;
            char buffer[4096];
            while (true) {
                const platform::socket_io_result received = platform::socket_receive(socket, buffer, sizeof(buffer));
                if (received > 0) { response.append(buffer, static_cast<std::size_t>(received)); continue; }
                if (received < 0 && platform::is_interrupted(platform::last_socket_error())) continue;
                break;
            }
            return response;
        }
#endif
    };

#endif // XTD_OTEL_TRANSPORT_CURL

    // =============================================================================
    // otel_sink
    // =============================================================================

    namespace detail
    {
#ifdef XTD_OTEL_TRANSPORT_CURL
        using otel_transport_impl = otel_curl_transport;
#else
        using otel_transport_impl = otel_native_transport;
#endif
    }

    class otel_sink final : public log_sink {
    private:
        static constexpr std::string_view request_header =
            "{{\"resourceLogs\":["
            "{{\"resource\":{{\"attributes\":["
            "{{\"key\":\"service.namespace\",\"value\":{{\"stringValue\":\"{}\"}}}}"
            ",{{\"key\":\"service.name\",\"value\":{{\"stringValue\":\"{}\"}}}}"
            ",{{\"key\":\"service.version\",\"value\":{{\"stringValue\":\"{}\"}}}}"
            ",{{\"key\":\"service.instance.id\",\"value\":{{\"stringValue\":\"{}\"}}}}"
            ",{{\"key\":\"host.name\",\"value\":{{\"stringValue\":\"{}\"}}}}"
            ",{{\"key\":\"deployment.environment.name\",\"value\":{{\"stringValue\":\"{}\"}}}}"
            ",{{\"key\":\"telemetry.sdk.name\",\"value\":{{\"stringValue\":\"xtd.logging\"}}}}"
            ",{{\"key\":\"telemetry.sdk.language\",\"value\":{{\"stringValue\":\"cpp\"}}}}"
            "]}},"
            "\"scopeLogs\":["
            "{{\"scope\":{{\"name\":\"xtd.logging\",\"version\":\"1.0.0\"}},"
            "\"logRecords\":[";

        static constexpr std::string_view request_footer = "]}]}]}";

        otel_sink_opts m_opts;
        std::string m_hostname;
        std::string m_body;

        xtd::channel<std::shared_ptr<log_message>> m_channel;
        xtd::channel_writer<std::shared_ptr<log_message>> m_writer;
        std::unique_ptr<otel_transport_base> m_transport;
        std::jthread m_worker;

        static void process_messages(xtd::channel<std::shared_ptr<log_message>>& channel, otel_sink& sink)
        {
            xtd::channel_reader<std::shared_ptr<log_message>> reader{ channel };
            const std::size_t batch_size = sink.m_opts.batch_size;

            while (auto message = reader.read()) {
                // Append Request Data
                std::format_to(std::back_inserter(sink.m_body), request_header,
                    sink.m_opts.service_namespace, sink.m_opts.service_name, sink.m_opts.service_version,
                    sink.m_opts.service_instance_id, sink.m_hostname, sink.m_opts.environment_name);

                sink.m_body += otel_serializer::serialize_record(**message);

                size_t msg_count = 1;

                // Append Records
                while (msg_count < batch_size) {
                    auto next_message = reader.try_read();
                    if (!next_message) break;

                    sink.m_body += ',';
                    sink.m_body += otel_serializer::serialize_record(**next_message);

                    ++msg_count;
                }

                sink.m_body += request_footer;
                sink.m_transport->send(sink.m_body);
                sink.m_body.clear();
            }
        }

    public:
        explicit otel_sink(const otel_sink_opts& opts)
            : log_sink(log_sink_opts{
                .min_log_level = opts.min_log_level,
                .fd = platform::invalid_file_descriptor,
                .use_local_time = opts.use_local_time,
                .use_structured_log = true,
                .use_colors = false,
                .flush_on_write = true,
                }, true)
                , m_opts(opts)
            , m_hostname{ platform::hostname() }
            , m_writer{ m_channel }
            , m_transport{ nullptr }
            , m_worker{}
        {
            m_opts.validate();
            m_transport = std::make_unique<detail::otel_transport_impl>(opts);
            m_worker = std::jthread{ process_messages, std::ref(m_channel), std::ref(*this) };
        }

        ~otel_sink() override
        {
            m_writer.complete();

            if (m_worker.joinable()) {
                m_worker.join();
            }
        }

    protected:
        void write(const std::shared_ptr<log_message>& message) override
        {
            if (message->level() < m_opts.min_log_level) return;
            (void)m_writer.try_push(message);
        }
    };

} // namespace xtd

#endif // XTD_LOGGING_H
