# xtd Logging Reference

This page documents the public logging API in a style similar to cppreference.

## Contents

1. [Overview](#1-overview)
2. [Header and public types](#2-header-and-public-types)
3. [Log levels](#3-log-levels)
4. [`xtd::logger`](#4-xtdlogger)
5. [Logging macros](#5-logging-macros)
6. [Messages and formatting](#6-messages-and-formatting)
7. [`xtd::log_sink`](#7-xtdlog_sink)
8. [`xtd::file_sink`](#8-xtdfile_sink)
9. [`xtd::otel_sink`](#9-xtdotel_sink)
10. [Custom sinks](#10-custom-sinks)
11. [Semantics and guarantees](#11-semantics-and-guarantees)
12. [Build configuration](#12-build-configuration)
13. [How-to guides](#13-how-to-guides)
14. [Examples](#14-examples)

## 1) Overview

`xtd/logging.h` provides an asynchronous logger with pluggable sinks.

- Call sites format nothing and write nothing: they create a message object and
  hand it to a background worker thread.
- The worker thread formats the message once and delivers it to every sink.
- Sinks write to the console, to a file, or to an OpenTelemetry collector.

The logger is built on `xtd::channel` (see [channels.md](channels.md)) and on
the portability layer in `xtd/platform.h`.

Primary use cases include:

- application logging with very little work on the calling thread;
- colored console output and plain log files at the same time;
- shipping logs to an OpenTelemetry (OTLP/HTTP JSON) collector such as Grafana
  Loki or OpenObserve;
- logging exceptions together with their type and message.

## 2) Header and public types

### Header

```cpp
#include <xtd/logging.h>
```

The header includes `<xtd/channels.h>` and `<xtd/platform.h>`. libcurl is
included only when the CURL transport is selected
([section 12](#12-build-configuration)).

The `LOG_*` macros use `__VA_OPT__`, so MSVC needs `/Zc:preprocessor`
(the xtd CMake targets already set it).

### Public types

```cpp
xtd::log_level
xtd::exception_info
xtd::log_message
xtd::log_message_impl<Args...>
xtd::log_sink_opts
xtd::log_sink
xtd::file_sink_opts
xtd::file_sink
xtd::otel_sink_opts
xtd::otel_sink
xtd::logger
```

and the macros `LOG`, `LOG_EX`, `LOG_TRACE`, `LOG_DEBUG`, `LOG_INFO`,
`LOG_WARN`, `LOG_WARN_EX`, `LOG_ERROR`, `LOG_ERROR_EX`, `LOG_FATAL` and
`LOG_FATAL_EX`.

## 3) Log levels

```cpp
enum class log_level {
	trace,
	debug,
	information,
	warning,
	error,
	critical
};
```

Levels are ordered from least to most severe. Each sink has a minimum level and
discards messages below it.

| `log_level` | Macro | Console/file label | OTLP `severityText` | OTLP `severityNumber` |
|---|---|---|---|---|
| `trace` | `LOG_TRACE` | `TRACE` | `TRACE` | 1 |
| `debug` | `LOG_DEBUG` | `DEBUG` | `DEBUG` | 5 |
| `information` | `LOG_INFO` | `INFO.` | `INFO` | 9 |
| `warning` | `LOG_WARN` | `WARN.` | `WARN` | 13 |
| `error` | `LOG_ERROR` | `ERROR` | `ERROR` | 17 |
| `critical` | `LOG_FATAL` | `FATAL` | `FATAL` | 21 |

Console colors (when enabled): `TRACE` gray, `DEBUG` cyan, `INFO.` green,
`WARN.` yellow, `ERROR` red, `FATAL` magenta.

## 4) `xtd::logger`

### Synopsis

```cpp
namespace xtd {

class logger {
public:
	logger();
	~logger();

	logger(const logger&) = delete;
	logger& operator=(const logger&) = delete;

	static logger& instance();

	template<typename T, typename... Args>
	void add_sink(Args&&... args);

	template<typename... Args>
	void log(std::optional<exception_info>&& ex,
			 std::source_location&& location,
			 log_level level,
			 std::format_string<Args...> format,
			 Args&&... args);
};

}
```

### `instance`

```cpp
static logger& instance();
```

Returns the process-wide logger, created on first use. The `LOG_*` macros always
use this instance.

You can also construct your own `logger` objects (the tests do). A `logger` is
neither copyable nor movable.

### `add_sink`

```cpp
template<typename T, typename... Args>
void add_sink(Args&&... args);
```

Constructs a sink of type `T` in place from `args...` and registers it. `T` must
derive from `log_sink`.

```cpp
auto& logger = xtd::logger::instance();

logger.add_sink<xtd::log_sink>(xtd::log_sink_opts{});
logger.add_sink<xtd::file_sink>(xtd::file_sink_opts{.file_path = "app.log"});
```

Sinks whose `own_channel()` returns `false` (`log_sink`, `file_sink`) share the
logger's worker thread. Sinks that return `true` (`otel_sink`) have their own
queue and worker thread and receive messages directly from the logging thread.

Constructors may throw (for example `file_sink_opts` with an empty path, or a
file that cannot be opened). The exception propagates out of `add_sink` and the
sink is not registered.

**Register every sink before the first message is logged.** `add_sink` is not
synchronized with the worker thread and must not run concurrently with logging.

### `log`

```cpp
template<typename... Args>
void log(std::optional<exception_info>&& ex,
		 std::source_location&& location,
		 log_level level,
		 std::format_string<Args...> format,
		 Args&&... args);
```

Builds a message and queues it for delivery. `format` is checked at compile time
by `std::format_string`. Prefer the macros, which fill in the source location
for you.

### Destructor

The destructor completes the internal queue and joins the worker thread, so every
message already queued is delivered before it returns. `otel_sink` flushes its
own queue when it is destroyed.

For `logger::instance()` this happens at program exit.

## 5) Logging macros

```cpp
LOG_TRACE(format, args...)
LOG_DEBUG(format, args...)
LOG_INFO(format, args...)
LOG_WARN(format, args...)
LOG_ERROR(format, args...)
LOG_FATAL(format, args...)

LOG_WARN_EX(ex, format, args...)
LOG_ERROR_EX(ex, format, args...)
LOG_FATAL_EX(ex, format, args...)

LOG(level, format, args...)
LOG_EX(ex, level, format, args...)
```

Every macro logs through `logger::instance()` and captures
`std::source_location::current()` at the call site. `LOG_FATAL` logs at
`log_level::critical`.

`ex` must be a `std::exception`. Only warning, error and critical have `_EX`
shortcuts; use `LOG_EX(ex, level, ...)` for other levels.

The macros expand to an unqualified `logger::instance()`. Outside namespace
`xtd`, either prefix the macro with `xtd::` (macros ignore namespaces, so this
simply produces the qualified name) or add `using namespace xtd;`:

```cpp
xtd::LOG_INFO("listening on port {}", port);
xtd::LOG_ERROR_EX(ex, "request {} failed", request_id);
```

## 6) Messages and formatting

### Format strings

Messages use `std::format` syntax. The format string and argument types are
verified at compile time.

### Asynchronous formatting

The call site only copies its arguments; formatting happens later on the worker
thread, once per message, and is shared by all sinks. An exception thrown while
formatting is caught and replaced by a message of the form
`Error formatting message: <what> -> format=<format string>`.

### Argument ownership

Because formatting is deferred, arguments are stored in the message:

- `std::string_view`, `char[N]` and `const char*` arguments are copied into a
  `std::string` (a null `const char*` becomes an empty string);
- every other argument is copied or moved into the message.

Arguments must therefore be copyable or movable, and must remain valid to format
after the original object has been destroyed.

### `exception_info`

```cpp
struct exception_info {
	std::string type;     // typeid(ex).name()
	std::string message;  // ex.what()

	exception_info(const std::exception& ex);
};
```

`type` is the implementation-defined `typeid(...).name()`: a mangled name on
GCC/Clang and a readable name on MSVC.

### `log_message`

The abstract base type that sinks receive.

```cpp
struct log_message {
	const std::string_view format() const;
	const std::source_location& location() const;
	const log_level& level() const;
	const std::chrono::system_clock::time_point& timestamp() const;

	bool has_exception() const;
	const exception_info& exception() const;   // only valid when has_exception()

	std::tuple<std::string, int, std::string> get_timestamp(bool use_local_time) const;

	virtual const std::string& get_formatted_message() const = 0;
	virtual const std::vector<std::string>& get_formatted_args() const = 0;
};
```

- `get_formatted_message()` returns the fully formatted text.
- `get_formatted_args()` returns each argument formatted on its own (used for the
  OTLP `log.args` attribute).
- `get_timestamp(use_local_time)` returns the date and time
  (`YYYY-MM-DDTHH:MM:SS`), the microseconds, and the UTC offset (`Z` for UTC,
  `+HH:MM` for local time).
- `timestamp()` is taken when the message is created, on the calling thread.
- Calling `exception()` when `has_exception()` is `false` is undefined behavior.

`log_message_impl<Args...>` is the concrete type created by `logger::log`; user
code normally does not use it.

## 7) `xtd::log_sink`

The console / file-descriptor sink and the base class of every sink.

### Options

```cpp
struct log_sink_opts {
	log_level min_log_level = log_level::information;
	platform::file_descriptor fd = platform::stdout_file_descriptor;
	bool use_local_time = true;
	bool use_structured_log = false;
	bool use_colors = true;
	bool flush_on_write = true;

	void validate() const;
};
```

| Field | Default | Meaning |
|---|---|---|
| `min_log_level` | `information` | Messages below this level are discarded |
| `fd` | stdout | Destination file descriptor. **The sink does not own it**: the caller closes it |
| `use_local_time` | `true` | Local time with UTC offset; `false` writes UTC with `Z` |
| `use_structured_log` | `false` | Currently has no effect on `log_sink` or `file_sink` |
| `use_colors` | `true` | ANSI colored level labels |
| `flush_on_write` | `true` | Calls `platform::fd_sync` after every message |

When `use_colors` is `true`, the constructor enables virtual terminal processing
on Windows consoles.

### Synopsis

```cpp
class log_sink {
public:
	explicit log_sink(const log_sink_opts& opts, bool own_channel = false);
	virtual ~log_sink() = default;

	bool own_channel() const noexcept;
	virtual void write(const std::shared_ptr<log_message>& message);

protected:
	platform::file_descriptor m_fd;

	void write_message_log(const std::shared_ptr<log_message>& message) const;
	virtual void write_to_output(std::string_view data) const;
};
```

### Output format

```text
[<date>T<time>.<microseconds><offset>] <LEVEL> <<file>:<line>> <message>
```

For example:

```text
[2026-11-30T19:15:05.009123-03:00] INFO. <samples/chat/server.h:80> Server is listening on port: 8080
```

A message with an exception adds a second line:

```text
[2026-11-30T19:15:05.009123-03:00] ERROR <samples/chat/server.h:99> poll failed
	-> [Exception] St12system_error: poll error text
```

`<file>` is `std::source_location::file_name()`, which depends on the compiler
and build (relative or absolute path).

### Writing to a file descriptor

```cpp
xtd::logger::instance().add_sink<xtd::log_sink>(xtd::log_sink_opts{
	.min_log_level = xtd::log_level::trace,
	.fd = my_fd,
	.use_colors = false,
});
```

## 8) `xtd::file_sink`

Writes plain (uncolored) log lines to a file. It derives from `log_sink` and uses
the same output format.

### Options

```cpp
struct file_sink_opts {
	log_level min_log_level = log_level::information;
	std::string file_path;
	bool use_local_time = true;
	bool flush_on_write = true;

	void validate() const;
};
```

`file_path` is required: `validate()` throws `std::invalid_argument` when it is
empty or only whitespace.

### Behavior

- Missing parent directories are created.
- The file is **created or truncated** when the sink is constructed; existing
  content is discarded.
- If the file cannot be opened, the constructor throws `std::runtime_error`
  (`failed to open log file: <path>`).
- The sink owns the file descriptor and closes it when destroyed.
- `file_sink` is not copyable; it is movable.

```cpp
xtd::logger::instance().add_sink<xtd::file_sink>(xtd::file_sink_opts{
	.min_log_level = xtd::log_level::trace,
	.file_path = "logs/app.trace.log",
	.use_local_time = false,
});
```

## 9) `xtd::otel_sink`

Sends logs to an OpenTelemetry collector using OTLP over HTTP with a JSON body
(`POST` to the collector's logs endpoint, for example `/v1/logs`).

### Options

```cpp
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

	void validate() const;
};
```

| Field | Required | Meaning |
|---|---|---|
| `min_log_level` | no | Minimum level sent |
| `endpoint` | **yes** | Full URL, such as `http://localhost:4318/v1/logs` |
| `auth_token` | no | Sent verbatim as the `Authorization` header value, for example `Basic abc...` |
| `service_namespace` | **yes** | `service.namespace` resource attribute; also sent as the `stream-name` header |
| `service_name` | **yes** | `service.name` resource attribute |
| `service_version` | **yes** | `service.version` resource attribute |
| `service_instance_id` | **yes** | `service.instance.id` resource attribute |
| `environment_name` | **yes** | `deployment.environment.name` resource attribute |
| `batch_size` | no | Maximum number of log records per HTTP request (greater than 0) |
| `use_local_time` | no | Accepted for symmetry with the other sinks; OTLP timestamps are always UTC nanoseconds since the epoch |

`validate()` throws `std::invalid_argument` when a required string is empty or
only whitespace, when `auth_token` is non-empty but only whitespace, or when
`batch_size` is `0`. The constructor calls `validate()`.

### Endpoint

- `http://host[:port]/path`. When the scheme is omitted, `http` is assumed; when
  the port is omitted, `80` is used.
- IPv6 literals use brackets: `http://[::1]:4318/v1/logs`.
- **`https://` requires the CURL transport.** The native transport throws
  `std::invalid_argument` ("https is not supported by this transport").
- The constructor throws `std::invalid_argument` for an invalid host or port.

### Resource and record attributes

Every request carries these resource attributes: `service.namespace`,
`service.name`, `service.version`, `service.instance.id`, `host.name`,
`deployment.environment.name`, `telemetry.sdk.name` (`xtd.logging`) and
`telemetry.sdk.language` (`cpp`). The instrumentation scope is `xtd.logging`.

Each log record contains:

- `timeUnixNano`, `severityNumber`, `severityText` and the formatted message as
  `body`;
- `log.format`: the original format string;
- `log.args`: the individually formatted arguments (only when there are
  arguments);
- `code.file.path` (`file:line`) and `code.function.name`;
- `exception.type` and `exception.message` when the message has an exception.

### Batching and delivery

`otel_sink` owns a queue and a worker thread. The worker waits for a message,
then collects up to `batch_size` messages that are already queued and sends them
in a single HTTP request. There is no timer: a lone message is sent immediately.

Delivery is best effort:

- a request that cannot be sent (name resolution, connection, timeout or send
  failure) is dropped and logging continues; no error is reported unless
  `OTEL_DEBUG_TRANSPORT` is defined;
- the HTTP response is read and discarded;
- connections last for one request (`Connection: close`);
- the connection timeout is 1 second and the I/O timeout is 3 seconds.

Logging threads never wait for the network: `write` only enqueues the message.

### Lifetime

The destructor completes the sink's queue, waits for the worker to send what is
queued, and joins it. On Windows, the native transport keeps Winsock initialized
until that drain completes. Delivery remains best effort.

```cpp
xtd::logger::instance().add_sink<xtd::otel_sink>(xtd::otel_sink_opts{
	.min_log_level = xtd::log_level::trace,
	.endpoint = "http://localhost:4318/v1/logs",
	.service_namespace = "chat-app",
	.service_name = "chat-app",
	.service_version = "1.0.0",
	.service_instance_id = "instance-1",
	.environment_name = "development",
});
```

OpenObserve (basic authentication):

```cpp
.endpoint = "http://localhost:5080/api/default/v1/logs",
.auth_token = "Basic <base64(user:password)>",
```

## 10) Custom sinks

Derive from `log_sink` and override `write`, or override `write_to_output` to
reuse the standard formatting with a different destination.

```cpp
class memory_sink : public xtd::log_sink {
public:
	memory_sink() : xtd::log_sink(xtd::log_sink_opts{.use_colors = false}) {}

	void write_to_output(std::string_view data) const override {
		std::scoped_lock lock(m_mutex);
		m_lines.emplace_back(data);
	}

private:
	mutable std::mutex m_mutex;
	mutable std::vector<std::string> m_lines;
};

xtd::logger::instance().add_sink<memory_sink>();
```

`write_to_output` is called on the logger's worker thread.

To deliver messages on a thread of your own (as `otel_sink` does), construct the
base class with `own_channel = true`:

```cpp
log_sink(opts, /*own_channel=*/true)
```

With `own_channel == true`, `logger::log` calls the sink's `write` directly on the
**logging thread**, so `write` must be fast and thread-safe and should hand the
message to its own queue.

## 11) Semantics and guarantees

### Threading

- `logger::log` and the `LOG_*` macros may be called from any number of threads
  concurrently.
- Messages from a single thread reach the shared-worker sinks in order. Messages
  from different threads are ordered by when they were queued.
- Sinks that share the worker thread (`log_sink`, `file_sink`) are called from
  that one thread, so they need no locking of their own.
- `add_sink` is not thread-safe with respect to logging: add all sinks first.

### Never blocks, never fails

The logger queue is unbounded and `log` uses a non-blocking push, so a call never
waits for a sink. There is no backpressure: if sinks are slower than the
producers, queued messages accumulate in memory.

`log` throws only if building the message throws (for example copying an
argument).

### Filtering

Each sink applies its own `min_log_level`. A message is still created and queued
when no sink would accept it, but it is cheap to skip. When the logger has no
shared-worker sinks, nothing is queued.

### Shutdown

Destroying a logger delivers everything already queued. Messages logged after
destruction begins are not guaranteed to be delivered. For
`logger::instance()`, avoid logging from static destructors that may run after
the logger has been destroyed.

### Exceptions

Exceptions thrown by a sink's `write` on the worker thread are not caught by the
logger; an uncaught exception terminates the process.

## 12) Build configuration

The OpenTelemetry sink has two HTTP transports, selected at compile time:

| Macro | Transport | `https` | Extra dependency |
|---|---|---|---|
| `XTD_OTEL_TRANSPORT_NATIVE` | Plain sockets | No | None (default) |
| `XTD_OTEL_TRANSPORT_CURL` | libcurl | Yes | libcurl |

Define only one. If neither is defined, the native transport is used. Defining
both is a compile error. `OTEL_NATIVE_REQUEST` is a legacy alias for
`XTD_OTEL_TRANSPORT_NATIVE`.

With CMake, set the option `XTD_OTEL_TRANSPORT` to `AUTO` (default, libcurl when
installed), `CURL` or `NATIVE`. Linking the `xtd::xtd` target applies the
matching definition and libraries.

Define `OTEL_DEBUG_TRANSPORT` (CMake option `XTD_OTEL_DEBUG_TRANSPORT`) to print
every OTEL request and response, including transport errors, to stdout.

Without CMake:

```bash
g++ -std=c++23 -pthread -I./include -DXTD_OTEL_TRANSPORT_CURL app.cpp -lcurl -o app
```

## 13) How-to guides

### Log to the console and to files

```cpp
auto& logger = xtd::logger::instance();

logger.add_sink<xtd::log_sink>(xtd::log_sink_opts{});
logger.add_sink<xtd::file_sink>(xtd::file_sink_opts{.file_path = "app.log"});

xtd::LOG_INFO("started");
```

### Keep a verbose file and a quiet console

```cpp
logger.add_sink<xtd::log_sink>(xtd::log_sink_opts{
	.min_log_level = xtd::log_level::warning,
});
logger.add_sink<xtd::file_sink>(xtd::file_sink_opts{
	.min_log_level = xtd::log_level::trace,
	.file_path = "app.trace.log",
});
```

### Log an exception

```cpp
try {
	run();
} catch (const std::exception& ex) {
	xtd::LOG_ERROR_EX(ex, "run failed for job {}", job_id);
}
```

### Use UTC timestamps

```cpp
xtd::log_sink_opts{.use_local_time = false}
xtd::file_sink_opts{.file_path = "app.log", .use_local_time = false}
```

### Write to a pipe or a custom descriptor

```cpp
xtd::platform::file_descriptor fds[2];
xtd::platform::fd_pipe(fds);

logger.add_sink<xtd::log_sink>(xtd::log_sink_opts{
	.fd = fds[1],
	.use_colors = false,
});
```

The sink does not close `fds[1]`; close both ends yourself after the logger has
delivered its messages.

### Use a logger that is not global

```cpp
{
	xtd::logger logger;
	logger.add_sink<xtd::log_sink>(xtd::log_sink_opts{});

	logger.log(std::nullopt, std::source_location::current(),
			   xtd::log_level::information, "value = {}", 42);
}   // all queued messages are delivered here
```

The `LOG_*` macros always use `logger::instance()`.

## 14) Examples

### Minimal application

```cpp
#include <xtd/logging.h>

int main()
{
	xtd::logger::instance().add_sink<xtd::log_sink>(xtd::log_sink_opts{
		.min_log_level = xtd::log_level::trace,
	});

	xtd::LOG_INFO("hello, {}", "world");
	xtd::LOG_DEBUG("answer = {}", 42);

	try {
		throw std::runtime_error("boom");
	} catch (const std::exception& ex) {
		xtd::LOG_ERROR_EX(ex, "caught");
	}

	return 0;   // the logger flushes at exit
}
```

### Console, files and OpenTelemetry

```cpp
auto& logger = xtd::logger::instance();

logger.add_sink<xtd::log_sink>(xtd::log_sink_opts{
	.min_log_level = xtd::log_level::information,
});

logger.add_sink<xtd::file_sink>(xtd::file_sink_opts{
	.min_log_level = xtd::log_level::trace,
	.file_path = "app.trace.log",
	.use_local_time = false,
});

logger.add_sink<xtd::otel_sink>(xtd::otel_sink_opts{
	.min_log_level = xtd::log_level::trace,
	.endpoint = "http://localhost:4318/v1/logs",
	.service_namespace = "chat-app",
	.service_name = "chat-app",
	.service_version = "1.0.0",
	.service_instance_id = "instance-1",
	.environment_name = "development",
});
```

## See also

- [`samples/chat/chat.cpp`](../samples/chat/chat.cpp)
- [`tests/logging.cpp`](../tests/logging.cpp)
- [`include/xtd/logging.h`](../include/xtd/logging.h)
- [Channel API reference](channels.md)
