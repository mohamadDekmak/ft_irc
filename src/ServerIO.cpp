#include "Server.hpp"
#include <sys/socket.h>
#include <cerrno>

bool Server::readClient(int fd, IIrcSession& session)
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
        start = end + 2;
        end = client.input.find("\r\n", start);
    }
    client.input.erase(0, start);
    // A trailing CR can be the first byte of a split delimiter.
    return client.input.size() <= maxLineLength
        || (client.input.size() == maxLineLength + 1 && client.input[maxLineLength] == '\r');
}

// Implemented when client management is added in C2-C4.
bool Server::queueReply(ClientId id, const std::string& line)
{
    (void)id;
    (void)line;
    return false;
}

void Server::requestDisconnect(ClientId id)
{
    (void)id;
}
