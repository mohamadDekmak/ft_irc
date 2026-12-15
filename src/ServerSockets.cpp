#include "Server.hpp"
#include <sys/socket.h>
#include <netinet/in.h>
#include <fcntl.h>
#include <unistd.h>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <utility>
#include <new>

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
    const int reuse = 1;
    if (setsockopt(_serverFd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) == -1)
    {
        std::perror("setsockopt: SO_REUSEADDR");
        close(_serverFd);
        _serverFd = -1;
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

Server::AcceptResult Server::acceptClient(IIrcSession& session)
{
    const int fd = accept(_serverFd, NULL, NULL);
    if (fd == -1)
    {
        if (errno == EBADF || errno == EINVAL || errno == ENOTSOCK)
        {
            std::perror("accept");
            return ACCEPT_FATAL;
        }
        if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR
            || errno == ECONNABORTED || errno == ECONNRESET)
            return ACCEPT_OK;
        // Resource exhaustion can leave the listener continuously readable.
        return ACCEPT_PAUSE;
    }
    if (fcntl(fd, F_SETFL, O_NONBLOCK) == -1)
    {
        close(fd);
        return ACCEPT_OK;
    }
    const ClientId id = _nextClientId++;
    try
    {
        _connections.insert(std::make_pair(fd, Client(id)));
    }
    catch (const std::bad_alloc&)
    {
        close(fd);
        return ACCEPT_PAUSE;
    }
    try
    {
        session.onClientConnected(id);
    }
    catch (const std::bad_alloc&)
    {
        disconnectClient(fd, session);
        return ACCEPT_PAUSE;
    }
    return ACCEPT_OK;
}

void Server::disconnectClient(int fd, IIrcSession& session)
{
    const std::map<int, Client>::iterator client = _connections.find(fd);
    const ClientId id = client->second.id;
    _connections.erase(client);
    close(fd);
    try
    {
        session.onClientDisconnected(id);
    }
    catch (const std::bad_alloc&)
    {
        // The fd is closed. Continue releasing the remaining clients.
        std::cerr << "Error: session cleanup ran out of memory" << std::endl;
    }
}
