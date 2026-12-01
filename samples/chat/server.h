#pragma once

// -----------------------------------------------------------------------------
// Portable single-threaded TCP chat server.
//
// Readiness is multiplexed with poll() on POSIX and WSAPoll() on Windows (both
// exposed through xtd::platform::poll_sockets). Console input is not a socket
// on Windows, so "press Enter to stop" is detected by a small helper thread
// instead of being part of the poll set.
// -----------------------------------------------------------------------------

#include <algorithm>
#include <array>
#include <atomic>
#include <execution>
#include <format>
#include <iostream>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

#include "connection_handler.h"
#include <xtd/logging.h>
#include <xtd/platform.h>

inline constexpr int SERVER_MAX_LISTEN_BACKLOG = 16;
inline constexpr int SERVER_POLL_INTERVAL_MS = 200;
inline constexpr int SERVER_MAX_SEND_TIMEOUT_MS = 100;
inline constexpr std::size_t SERVER_MAX_BUFFER_SIZE = 4096;

class server
{
private:
    using socket_handle = xtd::platform::socket_handle;

    struct connection_info
    {
        int id = 0;
        std::atomic<socket_handle> socket{ xtd::platform::invalid_socket };
        mutable std::mutex m_connection_mutex;
        std::unique_ptr<connection_handler<server>> m_connection;
    };
    using connection_info_ptr = std::shared_ptr<connection_info>;

    std::uint16_t m_port;
    socket_handle m_listen_socket{ xtd::platform::invalid_socket };

    std::mutex m_clients_mutex;
    std::unordered_map<int, connection_info_ptr> m_clients;
    int m_next_client_id = 1;

    std::array<char, SERVER_MAX_BUFFER_SIZE> m_receive_buffer{};

    // Shared with the (detached) console watcher so it can outlive the server safely.
    std::shared_ptr<std::atomic_bool> m_stop_requested = std::make_shared<std::atomic_bool>(false);

    friend connection_handler<server>;

public:
    explicit server(std::uint16_t port)
        : m_port(port)
    {
        try
        {
            m_listen_socket = create_listen_socket();
        }
        catch (...)
        {
            cleanup();
            throw;
        }
    }

    ~server()
    {
        cleanup();
    }

    server(const server&) = delete;
    server& operator=(const server&) = delete;

    void run()
    {
        xtd::LOG_INFO("Server is listening on port: {}", m_port);
        xtd::LOG_INFO("Press Enter to stop the server.");

        start_console_watcher();

        std::vector<xtd::platform::poll_descriptor> descriptors;
        std::vector<int> client_ids;

        while (!m_stop_requested->load())
        {
            build_poll_set(descriptors, client_ids);

            const int count = xtd::platform::poll_sockets(descriptors.data(), descriptors.size(), SERVER_POLL_INTERVAL_MS);

            if (count < 0)
            {
                if (xtd::platform::is_interrupted(xtd::platform::last_socket_error())) continue;
                const std::system_error err = xtd::platform::socket_error("poll failed");
                xtd::LOG_ERROR_EX(err, "poll failed");
                throw err;
            }

            if (count == 0)
            {
                continue;
            }

            xtd::LOG_TRACE("poll returned {} ready descriptors", count);

            if (descriptors[0].revents != 0)
                handle_incoming_connections();

            for (std::size_t i = 1; i < descriptors.size(); ++i)
            {
                if (descriptors[i].revents == 0) continue;
                const int client_id = client_ids[i - 1];
                xtd::LOG_TRACE("processing event for client #{}: revents = {}", client_id, poll_events_to_string(descriptors[i].revents));
                process_client_event(client_id, descriptors[i].revents);
            }
        }

        broadcast("[📣: I'm shutting down... Bye! 👋]\n");
    }

private:
    // -------------------------------------------------------------------------
    // API used by connection_handler<server>
    // -------------------------------------------------------------------------
    void reply(const int client_id, std::string_view message) noexcept
    {
        if (auto client = find_client(client_id); client && !send_data(*client, message))
            disconnect_client(client_id);
    }

    void broadcast(std::string_view message) noexcept
    {
        std::vector<connection_info_ptr> connections;
        {
            std::scoped_lock lock(m_clients_mutex);
            connections.reserve(m_clients.size());
            for (const auto& [id, client] : m_clients)
                connections.emplace_back(client);
        }

        std::for_each(std::execution::par, connections.begin(), connections.end(), [&](const connection_info_ptr& client)
                      {
                          if (!send_data(*client, message)) disconnect_client(client->id);
                      });
    }

    void user_quit(int client_id) noexcept
    {
        if (auto client = find_client(client_id))
        {
            std::scoped_lock lock(client->m_connection_mutex);
            if (const socket_handle socket = client->socket.load(); xtd::platform::is_valid_socket(socket))
                (void)xtd::platform::shutdown_socket(socket, xtd::platform::shutdown_mode::both);
        }
    }

    // -------------------------------------------------------------------------
    // Event loop helpers
    // -------------------------------------------------------------------------
    void start_console_watcher()
    {
        // std::getline cannot be interrupted portably, so the watcher is detached and only
        // touches state it shares ownership of. It ends as soon as Enter is pressed or stdin closes.
        std::thread([stop = m_stop_requested]
                    {
                        std::string line;
                        std::getline(std::cin, line);
                        stop->store(true);
                    })
            .detach();
    }

    void build_poll_set(std::vector<xtd::platform::poll_descriptor>& descriptors, std::vector<int>& client_ids)
    {
        descriptors.clear();
        client_ids.clear();

        xtd::platform::poll_descriptor listen{};
        listen.fd = m_listen_socket;
        listen.events = POLLIN;
        descriptors.push_back(listen);

        std::scoped_lock lock(m_clients_mutex);
        for (const auto& [id, client] : m_clients)
        {
            const socket_handle socket = client->socket.load();
            if (!xtd::platform::is_valid_socket(socket)) continue;

            xtd::platform::poll_descriptor descriptor{};
            descriptor.fd = socket;
            descriptor.events = POLLIN;
            descriptors.push_back(descriptor);
            client_ids.push_back(id);
        }
    }

    static std::string poll_events_to_string(short events)
    {
        struct event_flag
        {
            short mask;
            const char* name;
        };

        constexpr std::array<event_flag, 5> flags{ {
            { POLLIN, "POLLIN" },
            { POLLOUT, "POLLOUT" },
            { POLLERR, "POLLERR" },
            { POLLHUP, "POLLHUP" },
            { POLLNVAL, "POLLNVAL" },
        } };

        std::string result;
        unsigned remaining = static_cast<unsigned short>(events);

        for (const event_flag& flag : flags)
        {
            if ((events & flag.mask) == 0) continue;
            if (!result.empty()) result += '|';

            result += flag.name;
            remaining &= ~static_cast<unsigned>(static_cast<unsigned short>(flag.mask));
        }

        if (remaining != 0 || result.empty())
        {
            if (!result.empty()) result += '|';
            result += std::format("0x{:X}", remaining);
        }

        return result;
    }

    socket_handle create_listen_socket() const
    {
        const socket_handle socket = xtd::platform::open_socket(AF_INET, SOCK_STREAM);
        if (!xtd::platform::is_valid_socket(socket))
        {
            const std::system_error err = xtd::platform::socket_error("failed to create listen socket");
            xtd::LOG_ERROR_EX(err, "failed to create listen socket");
            throw err;
        }

        try
        {
            if (!xtd::platform::set_reuse_address(socket))
            {
                const std::system_error err = xtd::platform::socket_error("failed to set address reuse");
                xtd::LOG_ERROR_EX(err, "failed to set address reuse");
                throw err;
            }

            sockaddr_in address{};
            address.sin_family = AF_INET;
            address.sin_addr.s_addr = htonl(INADDR_ANY);
            address.sin_port = htons(m_port);

            if (::bind(socket, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0)
            {
                const std::system_error err = xtd::platform::socket_error("failed to bind");
                xtd::LOG_ERROR_EX(err, "failed to bind on port {}", m_port);
                throw err;
            }

            if (::listen(socket, SERVER_MAX_LISTEN_BACKLOG) != 0)
            {
                const std::system_error err = xtd::platform::socket_error("failed to listen");
                xtd::LOG_ERROR_EX(err, "failed to listen");
                throw err;
            }

            if (!xtd::platform::set_non_blocking(socket, true))
            {
                const std::system_error err = xtd::platform::socket_error("failed to make listen socket non-blocking");
                xtd::LOG_ERROR_EX(err, "failed to make listen socket non-blocking");
                throw err;
            }

            return socket;
        }
        catch (...)
        {
            (void)xtd::platform::close_socket(socket);
            throw;
        }
    }

    void handle_incoming_connections()
    {
        while (true)
        {
            const socket_handle socket = ::accept(m_listen_socket, nullptr, nullptr);

            if (!xtd::platform::is_valid_socket(socket))
            {
                const int error = xtd::platform::last_socket_error();

                if (xtd::platform::is_interrupted(error)) continue;
                if (xtd::platform::is_would_block(error)) return;

                const std::system_error err{ error, std::system_category(), "failed to accept connection" };
                xtd::LOG_ERROR_EX(err, "failed to accept connection");
                throw err;
            }

            if (!xtd::platform::set_non_blocking(socket, true))
            {
                xtd::LOG_ERROR("failed to make client socket non-blocking; dropping connection");
                (void)xtd::platform::close_socket(socket);
                continue;
            }

            try
            {
                if (const int client_id = start_connection_handler(socket); client_id > 0)
                    xtd::LOG_INFO("accepted client #{}", client_id);
            }
            catch (const std::exception& ex)
            {
                xtd::LOG_ERROR_EX(ex, "failed to start connection");
            }
        }
    }

    // Registers the client and starts its handler. Returns the client id, or 0 on failure.
    int start_connection_handler(socket_handle socket)
    {
        auto client = std::make_shared<connection_info>();
        client->socket = socket;

        try
        {
            std::scoped_lock lock(m_clients_mutex);
            client->id = m_next_client_id++;
            m_clients.emplace(client->id, client);
        }
        catch (...)
        {
            close_connection(*client);
            throw;
        }

        try
        {
            client->m_connection = std::make_unique<connection_handler<server>>(client->id, *this);
            return client->id;
        }
        catch (...)
        {
            disconnect_client(client->id);
            return 0;
        }
    }

    void process_client_event(int client_id, short revents)
    {
        auto client = find_client(client_id);
        if (!client) return;

        try
        {
            const bool readable = (revents & POLLIN) != 0;
            const bool failed = (revents & (POLLERR | POLLHUP | POLLNVAL)) != 0;

            // Drain pending data first: a peer that sends and then closes reports POLLIN|POLLHUP.
            const bool alive = !readable || receive_data(*client);
            if (alive && !failed) return;
        }
        catch (const std::exception& ex)
        {
            xtd::LOG_ERROR_EX(ex, "client #{}", client_id);
        }

        disconnect_client(client_id);
    }

    connection_info_ptr find_client(int client_id)
    {
        std::scoped_lock lock(m_clients_mutex);
        const auto it = m_clients.find(client_id);
        return it == m_clients.end() ? nullptr : it->second;
    }

    bool receive_data(const connection_info& client)
    {
        while (true)
        {
            const socket_handle socket = client.socket.load();
            if (!xtd::platform::is_valid_socket(socket)) return false;

            const xtd::platform::socket_io_result size =
                xtd::platform::socket_receive(socket, m_receive_buffer.data(), m_receive_buffer.size());

            if (size > 0)
            {
                client.m_connection->receive_data(reinterpret_cast<std::byte*>(m_receive_buffer.data()), static_cast<std::size_t>(size));
                xtd::LOG_TRACE("received {} bytes from client #{}", size, client.id);
                continue;
            }

            if (size == 0) return false;
            const int error = xtd::platform::last_socket_error();

            if (xtd::platform::is_interrupted(error)) continue;
            if (xtd::platform::is_would_block(error)) return true;

            xtd::LOG_ERROR("failed to receive from client #{} (error: {}); disconnecting client", client.id, error);
            return false;
        }
    }

    [[nodiscard]]
    bool send_data(const connection_info& client, std::string_view message) noexcept
    {
        std::scoped_lock lock(client.m_connection_mutex);

        const socket_handle socket = client.socket.load();
        if (!xtd::platform::is_valid_socket(socket)) return false;

        while (!message.empty())
        {
            const xtd::platform::socket_io_result sent =
                xtd::platform::socket_send(socket, message.data(), message.size());

            if (sent > 0)
            {
                xtd::LOG_TRACE("sent {} bytes to client #{}", sent, client.id);
                message.remove_prefix(static_cast<std::size_t>(sent));
                continue;
            }

            const int error = xtd::platform::last_socket_error();

            if (sent < 0 && xtd::platform::is_interrupted(error)) continue;

            if (sent < 0 && xtd::platform::is_would_block(error))
            {
                if (!wait_writable(socket)) return false;
                continue;
            }

            return false;
        }

        return true;
    }

    static bool wait_writable(socket_handle socket) noexcept
    {
        xtd::platform::poll_descriptor descriptor{};
        descriptor.fd = socket;
        descriptor.events = POLLOUT;

        int result = 0;
        do
        {
            result = xtd::platform::poll_sockets(&descriptor, 1, SERVER_MAX_SEND_TIMEOUT_MS);
        } while (result < 0 && xtd::platform::is_interrupted(xtd::platform::last_socket_error()));

        return result > 0
               && (descriptor.revents & POLLOUT) != 0
               && (descriptor.revents & (POLLERR | POLLHUP | POLLNVAL)) == 0;
    }

    void disconnect_client(int client_id)
    {
        connection_info_ptr client;
        {
            std::scoped_lock lock(m_clients_mutex);
            auto node = m_clients.extract(client_id);
            if (node.empty()) return;
            client = std::move(node.mapped());
        }
        close_connection(*client);
    }

    static void close_connection(connection_info& client)
    {
        const socket_handle socket = client.socket.exchange(xtd::platform::invalid_socket);
        if (!xtd::platform::is_valid_socket(socket)) return;

        (void)xtd::platform::shutdown_socket(socket, xtd::platform::shutdown_mode::both);

        {
            std::scoped_lock lock(client.m_connection_mutex);
            (void)xtd::platform::close_socket(socket);
        }

        if (client.m_connection)
        {
            xtd::LOG_INFO("client #{} (AKA: `{}`) disconnected", client.id, client.m_connection->name());
            client.m_connection->close();
        }
    }

    void cleanup() noexcept
    {
        xtd::LOG_INFO("server is shutting down, cleaning up resources...");
        decltype(m_clients) clients;
        {
            std::scoped_lock lock(m_clients_mutex);
            clients.swap(m_clients);
        }

        for (auto& [id, client] : clients)
        {
            xtd::LOG_INFO("closing client #{} (AKA: `{}`)", id, client->m_connection ? client->m_connection->name() : "unknown");
            close_connection(*client);
        }

        if (xtd::platform::is_valid_socket(m_listen_socket))
            (void)xtd::platform::close_socket(std::exchange(m_listen_socket, xtd::platform::invalid_socket));
    }
};
