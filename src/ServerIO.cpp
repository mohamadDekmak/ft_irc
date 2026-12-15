#include "Server.hpp"
#include <sys/socket.h>
#include <cerrno>
#include <new>

bool Server::readClient(int fd, IIrcSession& session)
try
{
    char bytes[4096];
    const ssize_t received = recv(fd, bytes, sizeof(bytes), 0);
    if (received == 0)
        return false;
    if (received < 0)
        return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR;

    Client& client = _connections.find(fd)->second;
    client.input.append(bytes, static_cast<std::size_t>(received));

    const std::size_t maxLineLength = 510; // 512 wire bytes including CRLF.
    std::size_t start = 0;
    std::size_t end = client.input.find("\r\n", start);
    while (end != std::string::npos)
    {
        if (end - start > maxLineLength)
            return false;
        session.onCommand(client.id, client.input.substr(start, end - start));
        if (client.disconnectRequested)
            return false;
        start = end + 2;
        end = client.input.find("\r\n", start);
    }
    client.input.erase(0, start);
    // A trailing CR can be the first byte of a split delimiter.
    return client.input.size() <= maxLineLength
        || (client.input.size() == maxLineLength + 1 && client.input[maxLineLength] == '\r');
}
catch (const std::bad_alloc&)
{
    return false;
}

bool Server::writeClient(int fd, Client& client)
{
    const std::string& line = client.output.front();
    const ssize_t sent = send(fd, line.data() + client.outputOffset,
        line.size() - client.outputOffset, 0);
    if (sent <= 0)
        return sent < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR);

    client.outputOffset += static_cast<std::size_t>(sent);
    client.queuedBytes -= static_cast<std::size_t>(sent);
    if (client.outputOffset == line.size())
    {
        client.output.pop_front();
        client.outputOffset = 0;
    }
    return true;
}

Client* Server::findClient(ClientId id)
{
    for (std::map<int, Client>::iterator it = _connections.begin();
         it != _connections.end(); ++it)
    {
        if (it->second.id == id)
            return &it->second;
    }
    return NULL;
}

bool Server::queueReply(ClientId id, const std::string& line)
{
    Client* client = findClient(id);
    const std::size_t maxQueuedBytes = 64 * 1024;
    if (!client || client->disconnectRequested
        || line.find_first_of("\r\n") != std::string::npos
        || client->queuedBytes > maxQueuedBytes - 2
        || line.size() > maxQueuedBytes - 2 - client->queuedBytes)
        return false;

    try
    {
        client->output.push_back(line + "\r\n");
    }
    catch (const std::bad_alloc&)
    {
        return false;
    }
    client->queuedBytes += client->output.back().size();
    return true;
}

void Server::requestDisconnect(ClientId id)
{
    Client* client = findClient(id);
    if (client)
        client->disconnectRequested = true;
}
