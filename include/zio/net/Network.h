#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "zio/core/Platform.h"

namespace zio::net
{

using PeerId = std::uint32_t;

inline constexpr std::size_t kDefaultMaxMessageBytes = 16 * 1024 * 1024;

enum class EventType
{
    Connected,
    Message,
    Disconnected,
};

struct Event
{
    EventType type = EventType::Message;
    PeerId peer    = 0;
    std::vector<std::uint8_t> data;

    std::string text() const { return std::string(data.begin(), data.end()); }
};

class ZIO_API Connection
{
public:
    Connection();
    ~Connection();
    Connection(const Connection&)            = delete;
    Connection& operator=(const Connection&) = delete;

    bool listen(std::uint16_t port, std::string* error = nullptr);
    bool connect(const std::string& host, std::uint16_t port, std::string* error = nullptr);
    void close();

    bool listening() const;
    bool connected() const;
    std::uint16_t port() const;
    std::vector<PeerId> peers() const;

    void setMaxMessageBytes(std::size_t bytes);

    bool send(PeerId peer, const void* data, std::size_t size);
    bool send(PeerId peer, std::string_view text) { return send(peer, text.data(), text.size()); }
    void broadcast(const void* data, std::size_t size, PeerId except = 0);
    void broadcast(std::string_view text, PeerId except = 0) { broadcast(text.data(), text.size(), except); }
    void disconnect(PeerId peer);

    std::vector<Event> poll();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}
