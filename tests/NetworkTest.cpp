#include <chrono>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#include "zio/net/Network.h"

using namespace zio::net;

namespace
{

int failures = 0;

void check(bool condition, const char* what)
{
    if (condition)
        return;
    std::cerr << "FALLO: " << what << "\n";
    ++failures;
}

std::vector<Event> waitFor(Connection& connection, Connection& other, EventType type, std::vector<Event>& otherEvents)
{
    std::vector<Event> found;
    for (int i = 0; i < 500 && found.empty(); ++i)
    {
        for (Event& event : other.poll())
            otherEvents.push_back(std::move(event));
        for (Event& event : connection.poll())
            if (event.type == type)
                found.push_back(std::move(event));
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return found;
}

}

int main()
{
    Connection server;
    Connection client;
    std::string error;
    std::vector<Event> ignored;

    check(server.listen(0, &error), "escuchar");
    check(server.port() != 0, "puerto");
    check(client.connect("127.0.0.1", server.port(), &error), "conectar");

    const auto joined = waitFor(server, client, EventType::Connected, ignored);
    check(joined.size() == 1, "el servidor ve al cliente");
    if (joined.empty())
        return 1;
    const PeerId guest = joined.front().peer;

    check(client.send(client.peers().front(), "hola"), "enviar");
    auto messages = waitFor(server, client, EventType::Message, ignored);
    check(!messages.empty() && messages.front().text() == "hola", "mensaje recibido");

    const std::string big(3 * 1024 * 1024, 'z');
    check(server.send(guest, big), "enviar grande");
    messages = waitFor(client, server, EventType::Message, ignored);
    check(!messages.empty() && messages.front().text() == big, "mensaje grande");

    server.setMaxMessageBytes(8);
    check(client.send(client.peers().front(), "demasiado largo para el servidor"), "enviar de mas");
    check(waitFor(server, client, EventType::Disconnected, ignored).size() == 1, "mensaje excesivo desconecta");
    check(server.peers().empty(), "sin pares");
    check(waitFor(client, server, EventType::Disconnected, ignored).size() == 1, "el cliente se entera");

    Connection lost;
    const auto closedPort = server.port();
    server.close();
    check(!lost.connect("127.0.0.1", closedPort, &error) && !error.empty(), "sin servidor");

    return failures == 0 ? 0 : 1;
}
