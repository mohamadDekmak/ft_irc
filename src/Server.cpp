#include "Server.hpp"
#include <sys/socket.h>
#include <netinet/in.h>
#include <fcntl.h>
#include <poll.h>
#include <unistd.h>
#include <cerrno>
#include <cstdio>
#include <iostream>
#include <cstring>
#include <vector>

Server::Server(int port, const std::string& password)
    : _port(port), _password(password), _serverFd(-1), _nextClientId(1)
{
}

Server::~Server()
{
    if (_serverFd != -1)
        close(_serverFd);
}

bool Server::createSocket()
{
    _serverFd = socket(AF_INET, SOCK_STREAM, 0);
    if (_serverFd == -1)
    {
        std::cerr << "Error: socket creation failed" << std::endl;
        return false;
    }
    if (fcntl(_serverFd, F_SETFL, O_NONBLOCK) == -1)
    {
        std::perror("fcntl: could not set listening socket to non-blocking");
        close(_serverFd);
        _serverFd = -1;
        return false;
    }
    return true;
}

bool Server::bindSocket()
{
    if (_serverFd == -1)
        return false;

    struct sockaddr_in address;
    std::memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_port = htons(_port);
    address.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(_serverFd, reinterpret_cast<struct sockaddr*>(&address),
             sizeof(address)) == -1)
    {
        std::cerr << "Error: bind failed" << std::endl;
        return false;
    }
    return true;
}

bool Server::listenSocket()
{
    if (_serverFd == -1)
        return false;

    if (listen(_serverFd, SOMAXCONN) == -1)
    {
        std::cerr << "Error: listen failed" << std::endl;
        return false;
    }
    return true;
}

bool Server::acceptClient(IIrcSession& session)
{
    const int fd = accept(_serverFd, NULL, NULL);
    if (fd == -1)
    {
        if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)
            return true;
        std::perror("accept");
        return false;
    }
    if (fcntl(fd, F_SETFL, O_NONBLOCK) == -1)
    {
        std::perror("fcntl: could not set client socket to non-blocking");
        close(fd);
        return true;
    }
    const ClientId id = _nextClientId++;
    _connections.insert(std::make_pair(fd, id));
    session.onClientConnected(id);
    std::cout << "Connected client " << id << std::endl;
    return true;
}

void Server::disconnectClient(int fd, IIrcSession& session)
{
    const std::map<int, ClientId>::iterator client = _connections.find(fd);
    const ClientId id = client->second;
    _connections.erase(client);
    close(fd);
    session.onClientDisconnected(id);
    std::cout << "Disconnected client " << id << std::endl;
}

int Server::run(IIrcSession& session)
{
    bool running = true;
    while (running)
    {
        std::vector<struct pollfd> sockets;
        struct pollfd listener = {_serverFd, POLLIN, 0};
        sockets.push_back(listener);
        for (std::map<int, ClientId>::const_iterator client = _connections.begin();
             client != _connections.end(); ++client)
        {
            struct pollfd socket = {client->first, POLLIN, 0};
            sockets.push_back(socket);
        }
        if (poll(&sockets[0], sockets.size(), -1) == -1)
        {
            if (errno == EINTR)
                continue;
            std::perror("poll");
            break;
        }
        for (std::size_t i = 1; i < sockets.size(); ++i)
        {
            const int fd = sockets[i].fd;
            if (sockets[i].revents & (POLLERR | POLLHUP | POLLNVAL))
                disconnectClient(fd, session);
            else if (sockets[i].revents & POLLIN)
            {
                // Consume readable bytes until command buffering is added.
                char buffer[4096];
                const ssize_t received = recv(fd, buffer, sizeof(buffer), 0);
                if (received == 0 || (received == -1 && errno != EAGAIN
                    && errno != EWOULDBLOCK && errno != EINTR))
                    disconnectClient(fd, session);
            }
        }
        if (sockets[0].revents & (POLLERR | POLLHUP | POLLNVAL))
        {
            std::cerr << "Error: listening socket is unavailable" << std::endl;
            break;
        }
        if (sockets[0].revents & POLLIN)
            running = acceptClient(session);
    }
    while (!_connections.empty())
        disconnectClient(_connections.begin()->first, session);
    return 1;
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
