#ifndef XTD_PLATFORM_H
#define XTD_PLATFORM_H

// =============================================================================
// xtd/platform.h - operating-system abstraction layer
//
// Thin, header-only wrappers over the POSIX and Win32 APIs used by xtd:
//
//   * file descriptors ........ fd_write, fd_read, fd_sync, fd_open_for_write, fd_pipe
//   * calendar time ........... to_local_time, to_utc_time
//   * BSD sockets ............. socket_handle, open_socket, socket_send/receive, socket_reader,
//                               poll_sockets, connect_with_timeout, ...
//   * process / console ....... hostname, executable_path, current_rss_kb,
//                               enable_virtual_terminal, configure_console
//   * threads ................. thread_cpu_time
//
// Platform macros (exactly one is defined):
//   XTD_PLATFORM_WINDOWS  - Win32 (MSVC, clang-cl, MinGW)
//   XTD_PLATFORM_POSIX    - Linux, macOS and other POSIX systems
//
// Dependencies: C++23 standard library, OS headers. Windows: ws2_32 (linked
// automatically by MSVC through #pragma comment).
// =============================================================================

// -----------------------------------------------------------------------------
// Platform detection
// -----------------------------------------------------------------------------
#if defined(_WIN32)
#define XTD_PLATFORM_WINDOWS 1
#elif defined(__unix__) || defined(__unix) || defined(__APPLE__)
#define XTD_PLATFORM_POSIX 1
#else
#error "xtd: unsupported platform (expected Windows or a POSIX system)"
#endif

// -----------------------------------------------------------------------------
// Operating-system headers
// -----------------------------------------------------------------------------
#ifdef XTD_PLATFORM_WINDOWS
    // Keep <windows.h> lean and prevent the min/max macros from breaking std::min/std::max.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

// <winsock2.h> must be included before <windows.h>.
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include <fcntl.h>
#include <io.h>
#include <psapi.h>
#include <share.h>
#include <sys/stat.h>

#ifdef _MSC_VER
    // Header-only library: request the Winsock import library automatically.
#pragma comment(lib, "ws2_32.lib")
#endif
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/types.h>
#include <unistd.h>

#if defined(__APPLE__)
#include <mach-o/dyld.h>
#include <mach/mach.h>
#endif
#endif

// -----------------------------------------------------------------------------
// Standard library
// -----------------------------------------------------------------------------
#include <cerrno>
#include <chrono>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>

// =============================================================================
// File descriptors
// =============================================================================

namespace xtd
{
    namespace platform
    {
        using file_descriptor = int;

        inline constexpr file_descriptor invalid_file_descriptor = -1;
        inline constexpr file_descriptor stdin_file_descriptor = 0;
        inline constexpr file_descriptor stdout_file_descriptor = 1;
        inline constexpr file_descriptor stderr_file_descriptor = 2;

        // Signed byte count returned by read/write operations (negative on error).
        using io_result = std::ptrdiff_t;

        namespace detail
        {
#ifdef XTD_PLATFORM_WINDOWS
            // The CRT functions take `unsigned int` sizes; larger buffers are processed in chunks.
            [[nodiscard]]
                constexpr unsigned int clamp_io_size(std::size_t size) noexcept
            {
                return size > static_cast<std::size_t>(INT_MAX)
                    ? static_cast<unsigned int>(INT_MAX)
                    : static_cast<unsigned int>(size);
            }
#endif
        }

        // Writes up to `size` bytes. Returns the number of bytes written or a negative value on error (see errno).
        [[nodiscard]]
        inline io_result fd_write(file_descriptor fd, const void* data, std::size_t size) noexcept
        {
#ifdef XTD_PLATFORM_WINDOWS
            return ::_write(fd, data, detail::clamp_io_size(size));
#else
            return ::write(fd, data, size);
#endif
        }

        // Reads up to `size` bytes. Returns the number of bytes read, 0 on EOF, or a negative value on error.
        [[nodiscard]]
        inline io_result fd_read(file_descriptor fd, void* data, std::size_t size) noexcept
        {
#ifdef XTD_PLATFORM_WINDOWS
            return ::_read(fd, data, detail::clamp_io_size(size));
#else
            return ::read(fd, data, size);
#endif
        }

        // Writes the whole buffer, retrying on partial writes and EINTR. Returns false on error.
        [[nodiscard]]
        inline bool fd_write_all(file_descriptor fd, std::string_view data) noexcept
        {
            while (!data.empty())
            {
                const io_result written = fd_write(fd, data.data(), data.size());

                if (written < 0)
                {
                    if (errno == EINTR)
                    {
                        continue;
                    }
                    return false;
                }

                data.remove_prefix(static_cast<std::size_t>(written));
            }

            return true;
        }

        // Flushes buffered data to the underlying device. Returns 0 on success.
        // Pipes, consoles and other character devices have nothing to flush and always succeed.
        inline int fd_sync(file_descriptor fd) noexcept
        {
#ifdef XTD_PLATFORM_WINDOWS
            // FlushFileBuffers (used by _commit) blocks on pipes until the reader drains them,
            // so only regular disk files are committed.
            const intptr_t os_handle = ::_get_osfhandle(fd);
            if (os_handle == -1)
            {
                return -1;
            }

            if (::GetFileType(reinterpret_cast<HANDLE>(os_handle)) != FILE_TYPE_DISK)
            {
                return 0;
            }

            return ::_commit(fd);
#else
            return ::fsync(fd);
#endif
        }

        // Closes the descriptor. Returns 0 on success.
        inline int fd_close(file_descriptor fd) noexcept
        {
#ifdef XTD_PLATFORM_WINDOWS
            return ::_close(fd);
#else
            return ::close(fd);
#endif
        }

        // Opens (creating or truncating) a file for binary writing.
        // Returns the new descriptor or invalid_file_descriptor on error (see errno).
        [[nodiscard]]
        inline file_descriptor fd_open_for_write(const std::string& path) noexcept
        {
#ifdef XTD_PLATFORM_WINDOWS
            file_descriptor fd = invalid_file_descriptor;
            const errno_t result = ::_sopen_s(
                &fd,
                path.c_str(),
                _O_WRONLY | _O_CREAT | _O_TRUNC | _O_BINARY | _O_NOINHERIT,
                _SH_DENYNO,
                _S_IREAD | _S_IWRITE);

            return result == 0 ? fd : invalid_file_descriptor;
#else
            int flags = O_WRONLY | O_CREAT | O_TRUNC;
#ifdef O_CLOEXEC
            flags |= O_CLOEXEC;
#endif
            return ::open(path.c_str(), flags, 0644);
#endif
        }

        // Creates an anonymous pipe: fds[0] is the read end, fds[1] the write end. Returns 0 on success.
        inline int fd_pipe(file_descriptor(&fds)[2]) noexcept
        {
#ifdef XTD_PLATFORM_WINDOWS
            return ::_pipe(fds, 64 * 1024, _O_BINARY | _O_NOINHERIT);
#else
            return ::pipe(fds);
#endif
        }

        // =============================================================================
        // Calendar time
        // =============================================================================

            // Converts `time` to local calendar time. Returns false on failure.
        [[nodiscard]]
        inline bool to_local_time(std::time_t time, std::tm& out) noexcept
        {
#ifdef XTD_PLATFORM_WINDOWS
            return ::localtime_s(&out, &time) == 0;
#else
            return ::localtime_r(&time, &out) != nullptr;
#endif
        }

        // Converts `time` to UTC calendar time. Returns false on failure.
        [[nodiscard]] inline bool to_utc_time(std::time_t time, std::tm& out) noexcept
        {
#ifdef XTD_PLATFORM_WINDOWS
            return ::gmtime_s(&out, &time) == 0;
#else
            return ::gmtime_r(&time, &out) != nullptr;
#endif
        }

        // =============================================================================
        // BSD sockets (POSIX sockets / Winsock2)
        // =============================================================================

#ifdef XTD_PLATFORM_WINDOWS
        using socket_handle = SOCKET;
        using socket_length = int;
        using poll_descriptor = WSAPOLLFD;

        inline constexpr socket_handle invalid_socket = INVALID_SOCKET;
#else
        using socket_handle = int;
        using socket_length = socklen_t;
        using poll_descriptor = pollfd;

        inline constexpr socket_handle invalid_socket = -1;
#endif

        // Signed byte count returned by send/recv (negative on error).
        using socket_io_result = std::ptrdiff_t;

        enum class shutdown_mode { receive, send, both };

        // -------------------------------------------------------------------------
        // Runtime initialization (WSAStartup / WSACleanup on Windows, no-op on POSIX)
        // -------------------------------------------------------------------------
        namespace detail
        {
#ifdef XTD_PLATFORM_WINDOWS
            class winsock_runtime
            {
            private:
                int m_result = -1;

            public:
                winsock_runtime()
                {
                    WSADATA data{};
                    m_result = ::WSAStartup(MAKEWORD(2, 2), &data);
                }

                ~winsock_runtime()
                {
                    if (m_result == 0) ::WSACleanup();
                }

                winsock_runtime(const winsock_runtime&) = delete;
                winsock_runtime& operator=(const winsock_runtime&) = delete;

                [[nodiscard]]
                int result() const noexcept
                {
                    return m_result;
                }
            };
#endif
        }

        // Makes sure the socket subsystem is initialized. Safe to call from any thread, any number of times.
        // Throws std::system_error if initialization fails.
        inline void ensure_socket_runtime()
        {
#ifdef XTD_PLATFORM_WINDOWS
            static const detail::winsock_runtime runtime;

            if (runtime.result() != 0)
                throw std::system_error{ runtime.result(), std::system_category(), "WSAStartup failed" };
#endif
        }

        // -------------------------------------------------------------------------
        // Error handling
        // -------------------------------------------------------------------------

        // Last socket error for the calling thread (WSAGetLastError() / errno).
        [[nodiscard]] inline int last_socket_error() noexcept
        {
#ifdef XTD_PLATFORM_WINDOWS
            return ::WSAGetLastError();
#else
            return errno;
#endif
        }

        [[nodiscard]] inline bool is_interrupted(int error) noexcept
        {
#ifdef XTD_PLATFORM_WINDOWS
            return error == WSAEINTR;
#else
            return error == EINTR;
#endif
        }

        [[nodiscard]] inline bool is_would_block(int error) noexcept
        {
#ifdef XTD_PLATFORM_WINDOWS
            return error == WSAEWOULDBLOCK;
#else
#if defined(EWOULDBLOCK) && EWOULDBLOCK != EAGAIN
            return error == EAGAIN || error == EWOULDBLOCK;
#else
            // Linux defines EWOULDBLOCK as EAGAIN (comparing both trips -Wlogical-op).
            return error == EAGAIN;
#endif
#endif
        }

        [[nodiscard]] inline bool is_connect_in_progress(int error) noexcept
        {
#ifdef XTD_PLATFORM_WINDOWS
            return error == WSAEWOULDBLOCK || error == WSAEINPROGRESS;
#else
            return error == EINPROGRESS;
#endif
        }

        // Builds a std::system_error from the last socket error.
        [[nodiscard]] inline std::system_error socket_error(const char* what)
        {
            return std::system_error{ last_socket_error(), std::system_category(), what };
        }

        // -------------------------------------------------------------------------
        // Socket lifetime
        // -------------------------------------------------------------------------

        [[nodiscard]] constexpr bool is_valid_socket(socket_handle socket) noexcept
        {
            return socket != invalid_socket;
        }

        namespace detail
        {
            [[nodiscard]] inline socket_handle open_socket_initialized(int family, int type, int protocol)
            {
#ifdef XTD_PLATFORM_WINDOWS
                return ::WSASocketW(family, type, protocol, nullptr, 0, WSA_FLAG_OVERLAPPED | WSA_FLAG_NO_HANDLE_INHERIT);
#elif defined(SOCK_CLOEXEC)
                return ::socket(family, type | SOCK_CLOEXEC, protocol);
#else
                const socket_handle socket = ::socket(family, type, protocol);
                if (socket >= 0) (void)::fcntl(socket, F_SETFD, FD_CLOEXEC);
                return socket;
#endif
            }
        }

        // Creates a socket that is not inherited by child processes. Returns invalid_socket on error.
        [[nodiscard]] inline socket_handle open_socket(int family, int type, int protocol = 0)
        {
            ensure_socket_runtime();
            return detail::open_socket_initialized(family, type, protocol);
        }

        inline int close_socket(socket_handle socket) noexcept
        {
#ifdef XTD_PLATFORM_WINDOWS
            return ::closesocket(socket);
#else
            return ::close(socket);
#endif
        }

        inline int shutdown_socket(socket_handle socket, shutdown_mode mode) noexcept
        {
#ifdef XTD_PLATFORM_WINDOWS
            const int how = mode == shutdown_mode::receive ? SD_RECEIVE
                : mode == shutdown_mode::send ? SD_SEND
                : SD_BOTH;
#else
            const int how = mode == shutdown_mode::receive ? SHUT_RD
                : mode == shutdown_mode::send ? SHUT_WR
                : SHUT_RDWR;
#endif
            return ::shutdown(socket, how);
        }

        // -------------------------------------------------------------------------
        // Socket options
        // -------------------------------------------------------------------------

        [[nodiscard]] inline bool set_non_blocking(socket_handle socket, bool enabled) noexcept
        {
#ifdef XTD_PLATFORM_WINDOWS
            u_long mode = enabled ? 1UL : 0UL;
            return ::ioctlsocket(socket, FIONBIO, &mode) == 0;
#else
            const int flags = ::fcntl(socket, F_GETFL, 0);
            if (flags < 0) return false;

            const int updated = enabled ? (flags | O_NONBLOCK) : (flags & ~O_NONBLOCK);
            return updated == flags || ::fcntl(socket, F_SETFL, updated) == 0;
#endif
        }

        // Applies the same send and receive timeout to a blocking socket.
        inline bool set_io_timeout(socket_handle socket, std::chrono::milliseconds timeout) noexcept
        {
#ifdef XTD_PLATFORM_WINDOWS
            const DWORD value = static_cast<DWORD>(timeout.count());
            const char* data = reinterpret_cast<const char*>(&value);

            return ::setsockopt(socket, SOL_SOCKET, SO_SNDTIMEO, data, sizeof(value)) == 0
                && ::setsockopt(socket, SOL_SOCKET, SO_RCVTIMEO, data, sizeof(value)) == 0;
#else
            const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(timeout);
            const auto micros = std::chrono::duration_cast<std::chrono::microseconds>(timeout - seconds);

            // Plain assignments: the representations already match time_t/suseconds_t on LP64
            // targets, where an explicit cast would trigger -Wuseless-cast.
            timeval value{};
            value.tv_sec = seconds.count();
            value.tv_usec = micros.count();

            return ::setsockopt(socket, SOL_SOCKET, SO_SNDTIMEO, &value, sizeof(value)) == 0
                && ::setsockopt(socket, SOL_SOCKET, SO_RCVTIMEO, &value, sizeof(value)) == 0;
#endif
        }

        // Allows a listening socket to be re-bound immediately after a restart.
        // On Windows SO_REUSEADDR allows port hijacking, so SO_EXCLUSIVEADDRUSE is used instead.
        inline bool set_reuse_address(socket_handle socket) noexcept
        {
            const int enabled = 1;
#ifdef XTD_PLATFORM_WINDOWS
            return ::setsockopt(socket, SOL_SOCKET, SO_EXCLUSIVEADDRUSE,
                reinterpret_cast<const char*>(&enabled), sizeof(enabled)) == 0;
#else
            return ::setsockopt(socket, SOL_SOCKET, SO_REUSEADDR, &enabled, sizeof(enabled)) == 0;
#endif
        }

        // Pending error (SO_ERROR) of the socket, or the getsockopt error if it cannot be read.
        [[nodiscard]] inline int pending_socket_error(socket_handle socket) noexcept
        {
            int error = 0;
            socket_length size = sizeof(error);

#ifdef XTD_PLATFORM_WINDOWS
            if (::getsockopt(socket, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&error), &size) != 0)
            {
#else
            if (::getsockopt(socket, SOL_SOCKET, SO_ERROR, &error, &size) != 0)
            {
#endif
                return last_socket_error();
            }

            return error;
        }

        // -------------------------------------------------------------------------
        // Data transfer
        // -------------------------------------------------------------------------

        // Sends up to `size` bytes. Never raises SIGPIPE. Returns bytes sent or a negative value on error.
        [[nodiscard]] inline socket_io_result socket_send(socket_handle socket, const void* data, std::size_t size) noexcept
        {
#ifdef XTD_PLATFORM_WINDOWS
            const int length = size > static_cast<std::size_t>(INT_MAX) ? INT_MAX : static_cast<int>(size);
            return ::send(socket, static_cast<const char*>(data), length, 0);
#elif defined(MSG_NOSIGNAL)
            return ::send(socket, data, size, MSG_NOSIGNAL);
#else
            return ::send(socket, data, size, 0);
#endif
        }

        // Receives up to `size` bytes. Returns bytes received, 0 on orderly shutdown, or a negative value on error.
        [[nodiscard]] inline socket_io_result socket_receive(socket_handle socket, void* data, std::size_t size) noexcept
        {
#ifdef XTD_PLATFORM_WINDOWS
            const int length = size > static_cast<std::size_t>(INT_MAX) ? INT_MAX : static_cast<int>(size);
            return ::recv(socket, static_cast<char*>(data), length, 0);
#else
            return ::recv(socket, data, size, 0);
#endif
        }

        // Sends the whole buffer on a blocking socket, retrying on partial sends and interruptions.
        [[nodiscard]] inline bool socket_send_all(socket_handle socket, std::string_view data) noexcept
        {
            while (!data.empty())
            {
                const socket_io_result sent = socket_send(socket, data.data(), data.size());

                if (sent > 0)
                {
                    data.remove_prefix(static_cast<std::size_t>(sent));
                    continue;
                }

                if (sent < 0 && is_interrupted(last_socket_error())) continue;

                return false;
            }

            return true;
        }

        // Byte-source adapter over a connected socket, usable wherever a reader callable
        // `std::ptrdiff_t(std::byte*, std::size_t)` is expected, e.g.:
        //
        //     xtd::pipe_utils::threaded_copy_from(xtd::platform::socket_reader{socket}, writer);
        //
        // Each call blocks until data arrives and returns the number of bytes received (> 0),
        // 0 when the peer shut down the connection, or a negative value on error. Interrupted
        // calls are retried. The socket is not owned: it is never closed by the reader.
        class socket_reader
        {
        public:
            // Throws std::invalid_argument when `socket` is invalid_socket.
            explicit socket_reader(socket_handle socket)
                : m_socket(socket)
            {
                if (!is_valid_socket(socket))
                    throw std::invalid_argument("socket must be a valid descriptor");
            }

            [[nodiscard]] socket_io_result operator()(std::byte* buffer, std::size_t size) const noexcept
            {
                while (true)
                {
                    const socket_io_result received = socket_receive(m_socket, buffer, size);
                    if (received < 0 && is_interrupted(last_socket_error())) continue;
                    return received;
                }
            }

            [[nodiscard]] socket_handle handle() const noexcept { return m_socket; }

        private:
            socket_handle m_socket;
        };

        // -------------------------------------------------------------------------
        // Readiness
        // -------------------------------------------------------------------------

        // poll() / WSAPoll(). Returns the number of ready descriptors, 0 on timeout, negative on error.
        // A negative `timeout_ms` waits indefinitely.
        [[nodiscard]] inline int poll_sockets(poll_descriptor * descriptors, std::size_t count, int timeout_ms) noexcept
        {
#ifdef XTD_PLATFORM_WINDOWS
            return ::WSAPoll(descriptors, static_cast<ULONG>(count), timeout_ms);
#else
            const nfds_t descriptor_count = count;
            return ::poll(descriptors, descriptor_count, timeout_ms);
#endif
        }

        // Connects a socket with a bounded wait. The socket is left in blocking mode on success.
        // `address_length` accepts both socklen_t (POSIX addrinfo) and size_t (Windows addrinfo).
        [[nodiscard]] inline bool connect_with_timeout(
            socket_handle socket,
            const sockaddr * address,
            std::size_t address_length,
            std::chrono::milliseconds timeout) noexcept
        {
            if (!set_non_blocking(socket, true))
            {
                return false;
            }

            bool connected = ::connect(socket, address, static_cast<socket_length>(address_length)) == 0;

            if (!connected && is_connect_in_progress(last_socket_error()))
            {
                poll_descriptor descriptor{};
                descriptor.fd = socket;
                descriptor.events = POLLOUT;

                int ready = 0;
                do
                {
                    ready = poll_sockets(&descriptor, 1, static_cast<int>(timeout.count()));
                } while (ready < 0 && is_interrupted(last_socket_error()));

                connected = ready > 0
                    && (descriptor.revents & POLLOUT) != 0
                    && pending_socket_error(socket) == 0;
            }

            return connected && set_non_blocking(socket, false);
        }

        // =============================================================================
        // Process, host and console
        // =============================================================================

            // Host name of the current machine, or "unknown" if it cannot be determined.
        [[nodiscard]] inline std::string hostname()
        {
#ifdef XTD_PLATFORM_WINDOWS
            char buffer[MAX_COMPUTERNAME_LENGTH * 4 + 1] = {};
            DWORD size = sizeof(buffer);

            if (::GetComputerNameExA(ComputerNameDnsHostname, buffer, &size) && size > 0)
                return std::string{ buffer, size };
#else
            char buffer[256] = {};

            if (::gethostname(buffer, sizeof(buffer) - 1) == 0)
                return std::string{ buffer };
#endif
            return "unknown";
        }

        // Absolute path of the running executable.
        [[nodiscard]] inline std::filesystem::path executable_path()
        {
#ifdef XTD_PLATFORM_WINDOWS
            std::wstring buffer(MAX_PATH, L'\0');

            while (true)
            {
                const DWORD length = ::GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));

                if (length == 0)
                    throw std::runtime_error{ "GetModuleFileNameW failed" };

                if (length < buffer.size())
                {
                    buffer.resize(length);
                    return std::filesystem::path{ buffer };
                }

                buffer.resize(buffer.size() * 2);
            }
#elif defined(__APPLE__)
            std::uint32_t size = 0;
            (void)::_NSGetExecutablePath(nullptr, &size);

            std::string buffer(size, '\0');
            if (::_NSGetExecutablePath(buffer.data(), &size) != 0)
                throw std::runtime_error{ "_NSGetExecutablePath failed" };

            return std::filesystem::canonical(buffer.c_str());
#else
            return std::filesystem::read_symlink("/proc/self/exe");
#endif
        }

        // Resident set size (physical memory in use) of the current process, in KiB.
        [[nodiscard]] inline std::size_t current_rss_kb()
        {
#ifdef XTD_PLATFORM_WINDOWS
            PROCESS_MEMORY_COUNTERS counters{};
            counters.cb = sizeof(counters);

            if (!::GetProcessMemoryInfo(::GetCurrentProcess(), &counters, sizeof(counters)))
                throw std::runtime_error{ "GetProcessMemoryInfo failed" };

            return counters.WorkingSetSize / 1024;
#elif defined(__APPLE__)
            mach_task_basic_info info{};
            mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;

            if (::task_info(::mach_task_self(), MACH_TASK_BASIC_INFO, reinterpret_cast<task_info_t>(&info), &count) != KERN_SUCCESS)
                throw std::runtime_error{ "task_info failed" };

            return static_cast<std::size_t>(info.resident_size / 1024);
#else
            std::ifstream status("/proc/self/status");
            if (!status)
            {
                throw std::runtime_error{ "failed to read /proc/self/status" };
            }

            std::string key;
            while (status >> key)
            {
                if (key == "VmRSS:")
                {
                    std::size_t value_kb = 0;
                    status >> value_kb;
                    return value_kb;
                }

                std::string rest_of_line;
                std::getline(status, rest_of_line);
            }

            throw std::runtime_error{ "VmRSS not found in /proc/self/status" };
#endif
        }

        // Enables ANSI escape sequence processing when `fd` refers to a Windows console.
        // Always succeeds on POSIX terminals. Returns false when the descriptor is not a console
        // or the console does not support virtual terminal sequences.
        inline bool enable_virtual_terminal(file_descriptor fd) noexcept
        {
#ifdef XTD_PLATFORM_WINDOWS
            const intptr_t os_handle = ::_get_osfhandle(fd);
            if (os_handle == -1)
            {
                return false;
            }

            const HANDLE handle = reinterpret_cast<HANDLE>(os_handle);
            DWORD mode = 0;

            if (!::GetConsoleMode(handle, &mode))
                return false;

            if ((mode & ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0)
                return true;

            return ::SetConsoleMode(handle, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0;
#else
            (void)fd;
            return true;
#endif
        }

        // Configures the attached console for UTF-8 input/output and ANSI colors.
        // No-op on POSIX systems, where terminals are expected to be UTF-8 already.
        inline void configure_console() noexcept
        {
#ifdef XTD_PLATFORM_WINDOWS
            (void)::SetConsoleOutputCP(CP_UTF8);
            (void)::SetConsoleCP(CP_UTF8);
            (void)enable_virtual_terminal(stdout_file_descriptor);
            (void)enable_virtual_terminal(stderr_file_descriptor);
#endif
        }

        // =============================================================================
        // Thread diagnostics
        // =============================================================================

            // Total CPU time (user + kernel) consumed so far by the given running thread.
            // Returns std::nullopt when the platform cannot measure per-thread CPU time.
        [[nodiscard]] inline std::optional<std::chrono::nanoseconds> thread_cpu_time(std::thread::native_handle_type thread) noexcept
        {
#ifdef XTD_PLATFORM_WINDOWS
            FILETIME creation{};
            FILETIME exit{};
            FILETIME kernel{};
            FILETIME user{};

            if (!::GetThreadTimes(static_cast<HANDLE>(thread), &creation, &exit, &kernel, &user))
                return std::nullopt;

            const auto to_100ns = [](const FILETIME& value)
            {
                return (static_cast<unsigned long long>(value.dwHighDateTime) << 32) | value.dwLowDateTime;
            };

            // FILETIME is expressed in 100-nanosecond intervals.
            return std::chrono::nanoseconds{ static_cast<long long>((to_100ns(kernel) + to_100ns(user)) * 100ULL) };
#elif defined(__APPLE__)
            (void)thread;
            return std::nullopt;
#else
            clockid_t clock{};
            if (::pthread_getcpuclockid(thread, &clock) != 0)
                return std::nullopt;

            timespec value{};
            if (::clock_gettime(clock, &value) != 0)
                return std::nullopt;

            return std::chrono::seconds{ value.tv_sec } + std::chrono::nanoseconds{ value.tv_nsec };
#endif
        }

    } // namespace platform
} // namespace xtd

#endif // XTD_PLATFORM_H
