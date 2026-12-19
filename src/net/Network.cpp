#include "zio/net/Network.h"

#include <algorithm>
#include <map>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace zio::net
{

namespace
{

#ifdef _WIN32
using Socket = SOCKET;
constexpr Socket kNoSocket = INVALID_SOCKET;
constexpr int kSendFlags   = 0;

void closeSocket(Socket s) { closesocket(s); }
bool wouldBlock()
{
    const int code = WSAGetLastError();
    return code == WSAEWOULDBLOCK || code == WSAEINPROGRESS || code == WSAENOTCONN;
}
bool startNetwork()
{
    static const bool ok = [] {
        WSADATA data{};
        return WSAStartup(MAKEWORD(2, 2), &data) == 0;
    }();
    return ok;
}
void setNonBlocking(Socket s)
{
    u_long on = 1;
    ioctlsocket(s, FIONBIO, &on);
}
#else
using Socket = int;
constexpr Socket kNoSocket = -1;
constexpr int kSendFlags   = MSG_NOSIGNAL;

void closeSocket(Socket s) { ::close(s); }
bool wouldBlock() { return errno == EWOULDBLOCK || errno == EAGAIN || errno == EINPROGRESS || errno == EINTR; }
bool startNetwork() { return true; }
void setNonBlocking(Socket s) { fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK); }
#endif

void prepare(Socket s)
{
    setNonBlocking(s);
    int on = 1;
    setsockopt(s, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&on), sizeof(on));
}

struct Peer
{
    Socket socket = kNoSocket;
    std::vector<std::uint8_t> in;
    std::vector<std::uint8_t> out;
    bool dead = false;
};

void setError(std::string* error, const char* message)
{
    if (error)
        *error = message;
}

}

struct Connection::Impl
{
    Socket listener = kNoSocket;
    std::uint16_t port = 0;
    std::map<PeerId, Peer> peers;
    PeerId nextPeer      = 1;
    std::size_t maxBytes = kDefaultMaxMessageBytes;
    std::vector<Event> pending;

    void add(Socket socket)
    {
        prepare(socket);
        const PeerId id = nextPeer++;
        peers[id].socket = socket;
        pending.push_back({EventType::Connected, id, {}});
    }

    static void flush(Peer& peer)
    {
        while (!peer.dead && !peer.out.empty())
        {
            const int chunk = static_cast<int>(std::min<std::size_t>(peer.out.size(), 1 << 20));
            const auto sent = ::send(peer.socket, reinterpret_cast<const char*>(peer.out.data()), chunk, kSendFlags);
            if (sent > 0)
                peer.out.erase(peer.out.begin(), peer.out.begin() + sent);
            else
            {
                if (!wouldBlock())
                    peer.dead = true;
                return;
            }
        }
    }

    void read(PeerId id, Peer& peer)
    {
        std::uint8_t buffer[65536];
        for (int round = 0; round < 64 && !peer.dead; ++round)
        {
            const auto got = ::recv(peer.socket, reinterpret_cast<char*>(buffer), static_cast<int>(sizeof(buffer)), 0);
            if (got > 0)
                peer.in.insert(peer.in.end(), buffer, buffer + got);
            else
            {
                if (got == 0 || !wouldBlock())
                    peer.dead = true;
                break;
            }
        }

        std::size_t offset = 0;
        while (peer.in.size() - offset >= 4)
        {
            const std::uint8_t* head = peer.in.data() + offset;
            const std::size_t size   = static_cast<std::size_t>(head[0]) | (static_cast<std::size_t>(head[1]) << 8) |
                                     (static_cast<std::size_t>(head[2]) << 16) | (static_cast<std::size_t>(head[3]) << 24);
            if (size > maxBytes)
            {
                peer.dead = true;
                break;
            }
            if (peer.in.size() - offset - 4 < size)
                break;
            pending.push_back({EventType::Message, id, {head + 4, head + 4 + size}});
            offset += 4 + size;
        }
        peer.in.erase(peer.in.begin(), peer.in.begin() + static_cast<std::ptrdiff_t>(offset));
    }
};

Connection::Connection() : impl_(std::make_unique<Impl>()) {}

Connection::~Connection() { close(); }

bool Connection::listen(std::uint16_t port, std::string* error)
{
    close();
    if (!startNetwork())
    {
        setError(error, "No se pudo iniciar la red");
        return false;
    }
    const Socket s = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == kNoSocket)
    {
        setError(error, "No se pudo crear el socket");
        return false;
    }
#ifndef _WIN32
    int reuse = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
#endif
    sockaddr_in address{};
    address.sin_family      = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port        = htons(port);
    if (::bind(s, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0 || ::listen(s, SOMAXCONN) != 0)
    {
        setError(error, "No se pudo escuchar en ese puerto");
        closeSocket(s);
        return false;
    }
    socklen_t length = sizeof(address);
    getsockname(s, reinterpret_cast<sockaddr*>(&address), &length);
    setNonBlocking(s);
    impl_->listener = s;
    impl_->port     = ntohs(address.sin_port);
    return true;
}

bool Connection::connect(const std::string& host, std::uint16_t port, std::string* error)
{
    close();
    if (!startNetwork())
    {
        setError(error, "No se pudo iniciar la red");
        return false;
    }
    addrinfo hints{};
    hints.ai_family   = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* found   = nullptr;
    if (getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints, &found) != 0 || !found)
    {
        setError(error, "No se encontró el servidor");
        return false;
    }
    Socket connected = kNoSocket;
    for (const addrinfo* it = found; it && connected == kNoSocket; it = it->ai_next)
    {
        const Socket s = ::socket(it->ai_family, it->ai_socktype, it->ai_protocol);
        if (s == kNoSocket)
            continue;
        if (::connect(s, it->ai_addr, static_cast<int>(it->ai_addrlen)) == 0)
            connected = s;
        else
            closeSocket(s);
    }
    freeaddrinfo(found);
    if (connected == kNoSocket)
    {
        setError(error, "No se pudo conectar");
        return false;
    }
    impl_->add(connected);
    return true;
}

void Connection::close()
{
    for (auto& [id, peer] : impl_->peers)
    {
        Impl::flush(peer);
        closeSocket(peer.socket);
    }
    impl_->peers.clear();
    impl_->pending.clear();
    if (impl_->listener != kNoSocket)
        closeSocket(impl_->listener);
    impl_->listener = kNoSocket;
    impl_->port     = 0;
}

bool Connection::listening() const { return impl_->listener != kNoSocket; }

bool Connection::connected() const { return !impl_->peers.empty(); }

std::uint16_t Connection::port() const { return impl_->port; }

std::vector<PeerId> Connection::peers() const
{
    std::vector<PeerId> ids;
    for (const auto& [id, peer] : impl_->peers)
        ids.push_back(id);
    return ids;
}

void Connection::setMaxMessageBytes(std::size_t bytes) { impl_->maxBytes = bytes; }

bool Connection::send(PeerId peer, const void* data, std::size_t size)
{
    const auto it = impl_->peers.find(peer);
    if (it == impl_->peers.end() || it->second.dead || size > impl_->maxBytes || size > 0xFFFFFFFFu)
        return false;
    std::vector<std::uint8_t>& out = it->second.out;
    for (int shift = 0; shift < 32; shift += 8)
        out.push_back(static_cast<std::uint8_t>(size >> shift));
    const auto* bytes = static_cast<const std::uint8_t*>(data);
    out.insert(out.end(), bytes, bytes + size);
    Impl::flush(it->second);
    return !it->second.dead;
}

void Connection::broadcast(const void* data, std::size_t size, PeerId except)
{
    for (const PeerId id : peers())
        if (id != except)
            send(id, data, size);
}

void Connection::disconnect(PeerId peer)
{
    const auto it = impl_->peers.find(peer);
    if (it == impl_->peers.end())
        return;
    Impl::flush(it->second);
    closeSocket(it->second.socket);
    impl_->peers.erase(it);
}

std::vector<Event> Connection::poll()
{
    if (impl_->listener != kNoSocket)
        for (;;)
        {
            const Socket s = ::accept(impl_->listener, nullptr, nullptr);
            if (s == kNoSocket)
                break;
            impl_->add(s);
        }

    for (auto it = impl_->peers.begin(); it != impl_->peers.end();)
    {
        Impl::flush(it->second);
        impl_->read(it->first, it->second);
        if (it->second.dead)
        {
            impl_->pending.push_back({EventType::Disconnected, it->first, {}});
            closeSocket(it->second.socket);
            it = impl_->peers.erase(it);
        }
        else
            ++it;
    }

    std::vector<Event> events;
    events.swap(impl_->pending);
    return events;
}

}
