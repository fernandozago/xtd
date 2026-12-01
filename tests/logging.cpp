#include "third_party/catch2/catch_amalgamated.hpp"

#include <xtd/logging.h>
#include <xtd/platform.h>

#include <array>
#include <cstdio>
#include <functional>
#include <source_location>
#include <string>
#include <system_error>
#include <vector>

//#define DEBUG_TEST

namespace xtd_logging_tests {
    struct LoggingTests {
        static std::string_view get_plain_level_strings(xtd::log_level level) {
            return xtd::log_sink::plain_level_strings[static_cast<size_t>(level)];
        }

        static std::string_view get_colored_level_strings(xtd::log_level level) {
            return xtd::log_sink::colored_level_strings[static_cast<size_t>(level)];
        }
    };

    TEST_CASE_METHOD(LoggingTests, "file sink options reject empty file path")
    {
        xtd::file_sink_opts opts;
        opts.file_path = "";

        REQUIRE_THROWS_AS(opts.validate(), std::invalid_argument);
    }

    TEST_CASE_METHOD(LoggingTests, "string option validation preserves empty and whitespace behavior")
    {
        CHECK_THROWS_WITH(xtd::utils::validate_required_string("field", ""), "field cannot be empty");
        CHECK_THROWS_WITH(xtd::utils::validate_required_string("field", " \t"), "field cannot be empty or whitespace");
        CHECK_NOTHROW(xtd::utils::validate_required_string("field", " value "));
        CHECK_NOTHROW(xtd::utils::validate_optional_non_whitespace_string("field", ""));
        CHECK_THROWS_WITH(xtd::utils::validate_optional_non_whitespace_string("field", " \t"), "field cannot be empty or whitespace");
        CHECK_NOTHROW(xtd::utils::validate_optional_non_whitespace_string("field", " value "));
    }

    TEST_CASE_METHOD(LoggingTests, "otel sink options reject invalid combinations")
    {
        const auto valid_opts = []() {
            xtd::otel_sink_opts opts;
            opts.endpoint = "http://localhost:4318/v1/logs";
            opts.auth_token = "Bearer token";
            opts.service_namespace = "chat-app";
            opts.service_name = "chat-app";
            opts.service_version = "1.0.0";
            opts.service_instance_id = "instance-1";
            opts.environment_name = "development";
            opts.batch_size = 10;
            return opts;
        };

        const auto invalid_cases = std::vector<std::function<void(xtd::otel_sink_opts&)>>{
            [](xtd::otel_sink_opts& opts) { opts.endpoint = ""; },
            [](xtd::otel_sink_opts& opts) { opts.endpoint = "   "; },
            [](xtd::otel_sink_opts& opts) { opts.auth_token = "   "; },
            [](xtd::otel_sink_opts& opts) { opts.service_namespace = ""; },
            [](xtd::otel_sink_opts& opts) { opts.service_namespace = "   "; },
            [](xtd::otel_sink_opts& opts) { opts.service_name = ""; },
            [](xtd::otel_sink_opts& opts) { opts.service_name = "   "; },
            [](xtd::otel_sink_opts& opts) { opts.service_version = ""; },
            [](xtd::otel_sink_opts& opts) { opts.service_version = "   "; },
            [](xtd::otel_sink_opts& opts) { opts.service_instance_id = ""; },
            [](xtd::otel_sink_opts& opts) { opts.service_instance_id = "   "; },
            [](xtd::otel_sink_opts& opts) { opts.environment_name = ""; },
            [](xtd::otel_sink_opts& opts) { opts.environment_name = "   "; },
            [](xtd::otel_sink_opts& opts) { opts.batch_size = 0; },
        };

        for (const auto& mutate : invalid_cases) {
            auto opts = valid_opts();
            mutate(opts);
            REQUIRE_THROWS_AS(opts.validate(), std::invalid_argument);
        }
    }

    TEST_CASE_METHOD(LoggingTests, "otel record serialization preserves attributes and escaping")
    {
        const std::runtime_error error{"bad \"input\"\n"};
        xtd::log_message_impl<std::string> message{
            std::make_optional(xtd::exception_info{error}), std::source_location::current(),
            xtd::log_level::warning, "value {}", std::string{"a\"\\\n"}};
        const auto nanos = std::chrono::duration_cast<std::chrono::nanoseconds>(
            message.timestamp().time_since_epoch()).count();
        const auto& location = message.location();
        const std::string expected =
            "{\"timeUnixNano\":\"" + std::to_string(nanos) +
            "\",\"severityNumber\":13,\"severityText\":\"WARN\","
            "\"body\":{\"stringValue\":\"value a\\\"\\\\\\n\"},\"attributes\":["
            "{\"key\":\"log.format\",\"value\":{\"stringValue\":\"value {}\"}},"
            "{\"key\":\"log.args\",\"value\":{\"kvlistValue\":{\"values\":["
            "{\"key\":\"arg0\",\"value\":{\"stringValue\":\"a\\\"\\\\\\n\"}}]}}},"
            "{\"key\":\"code.file.path\",\"value\":{\"stringValue\":\"" +
            xtd::otel_serializer::escape_json(location.file_name()) + ":" + std::to_string(location.line()) +
            "\"}},{\"key\":\"code.function.name\",\"value\":{\"stringValue\":\"" +
            xtd::otel_serializer::escape_json(location.function_name()) +
            "\"}},{\"key\":\"exception.type\",\"value\":{\"stringValue\":\"" +
            xtd::otel_serializer::escape_json(message.exception().type) +
            "\"}},{\"key\":\"exception.message\",\"value\":{\"stringValue\":\"bad \\\"input\\\"\\n\"}}]}";

        CHECK(xtd::otel_serializer::serialize_record(message) == expected);
    }

    TEST_CASE_METHOD(LoggingTests, "otel record omits absent arguments and exception")
    {
        xtd::log_message_impl<> message{std::nullopt, std::source_location::current(),
            xtd::log_level::information, "heartbeat"};
        const std::string json = xtd::otel_serializer::serialize_record(message);

        CHECK(json.find("\"body\":{\"stringValue\":\"heartbeat\"}") != std::string::npos);
        CHECK(json.find("\"key\":\"log.format\",\"value\":{\"stringValue\":\"heartbeat\"}") != std::string::npos);
        CHECK(json.find("\"key\":\"log.args\"") == std::string::npos);
        CHECK(json.find("\"key\":\"exception.type\"") == std::string::npos);
        CHECK(json.find("\"key\":\"exception.message\"") == std::string::npos);
    }

    TEST_CASE_METHOD(LoggingTests, "console sink writes formatted message")
    {
        const auto level = GENERATE(
            xtd::log_level::trace,
            xtd::log_level::debug,
            xtd::log_level::information,
            xtd::log_level::warning,
            xtd::log_level::error,
            xtd::log_level::critical
        );

        const std::string value = GENERATE("a", "b");
        const bool use_colors = GENERATE(true, false);
        const bool use_local_time = GENERATE(true, false);
        const bool flush_on_write = GENERATE(true, false);
        const std::optional<std::system_error> exception = GENERATE(
            std::optional<std::system_error>{std::nullopt},
            std::optional<std::system_error>{{EPERM, std::generic_category(), "some generic error"}}
        );

        xtd::platform::file_descriptor fds[2];
        REQUIRE(xtd::platform::fd_pipe(fds) == 0);

        const xtd::platform::file_descriptor read_fd  = fds[0];
        const xtd::platform::file_descriptor write_fd = fds[1];

        {
            xtd::logger _logger;

            _logger.add_sink<xtd::log_sink>(xtd::log_sink_opts {
                .min_log_level = xtd::log_level::trace,
                .fd = write_fd,
                .use_local_time = use_local_time,
                .use_colors = use_colors,
                .flush_on_write = flush_on_write
            });

            #ifdef DEBUG_TEST
            _logger.add_sink<xtd::log_sink>(xtd::log_sink_opts {
                .min_log_level = xtd::log_level::trace,
                .use_local_time = use_local_time,
                .use_colors = use_colors,
                .flush_on_write = flush_on_write
            });
            #endif

            _logger.log(exception, std::source_location::current(), level, "teste {}", value);
        }
        
        if (!flush_on_write) {
            //force flush on exit when log_sink not flushing on write
            (void)xtd::platform::fd_sync(write_fd);
        }

        // sinks does not own the fd`s
        (void)xtd::platform::fd_close(write_fd);

        char buffer[4096] {};
        const auto size = xtd::platform::fd_read(read_fd, buffer, sizeof(buffer) - 1);

        REQUIRE(size >= 0);

        const std::string output(
            buffer,
            static_cast<std::size_t>(size)
        );

        (void)xtd::platform::fd_close(read_fd);

        CAPTURE(level);
        CAPTURE(use_colors);
        CAPTURE(use_local_time);
        CAPTURE(flush_on_write);
        CAPTURE(exception);
        CHECK(output.find(std::format("teste {}\n", value)) != std::string::npos);
        // std::source_location::file_name() is compiler/build dependent: it may be relative
        // ("tests/logging.cpp") or absolute, with '/' or '\' separators.
        CHECK(output.find("logging.cpp:") != std::string::npos);
        if (exception) {
            CHECK(output.find("-> [Exception]") != std::string::npos);
            CHECK(output.find("system_error") != std::string::npos);
            // The errno description text is implementation defined (e.g. "Operation not permitted"
            // on glibc, "operation not permitted" on MSVC), so only the prefix is checked.
            CHECK(output.find("some generic error: ") != std::string::npos);
        }

        CHECK(output.find(LoggingTests::get_plain_level_strings(level)) != std::string::npos);
        if (use_colors) {
            CHECK(output.find(LoggingTests::get_colored_level_strings(level)) != std::string::npos);
        }
    }

    TEST_CASE_METHOD(LoggingTests, "otel sink test") {
        // All combinations go through ONE logger: each logger flushes its batch over its own
        // connection on destruction, and a failed connection costs ~1s each (timeout/retries).
        constexpr std::array levels{
            xtd::log_level::trace,
            xtd::log_level::debug,
            xtd::log_level::information,
            xtd::log_level::warning,
            xtd::log_level::error,
            xtd::log_level::critical
        };
        const std::array<std::string, 2> values{"a", "b"};
        const std::array<std::optional<std::system_error>, 2> exceptions{
            std::optional<std::system_error>{std::nullopt},
            std::optional<std::system_error>{{EPERM, std::generic_category(), "some generic error"}}
        };

        {
            xtd::logger _logger;

            _logger.add_sink<xtd::otel_sink>(xtd::otel_sink_opts {
                .min_log_level = xtd::log_level::trace,
                // IP literal on purpose: an unresolvable hostname (e.g. "otel-lgtm" outside docker)
                // makes getaddrinfo block for seconds per record on Windows.
                .endpoint = "http://127.0.0.1:4318/v1/logs",
                .service_namespace = "test-app",
                .service_name = "test-app",
                .service_version = "1.0.0",
                .service_instance_id = "instance-test",
                .environment_name = "test",
            });

            for (const auto level : levels) {
                for (const auto& value : values) {
                    for (const auto& exception : exceptions) {
                        _logger.log(exception, std::source_location::current(), level, "otel test {}", value);
                    }
                }
            }
        }

        CHECK(true);
    }
}
