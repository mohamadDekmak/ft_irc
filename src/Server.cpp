#include "Server.hpp"
#include <poll.h>
#include <cerrno>
#include <cstdio>
#include <iostream>
#include <vector>

int Server::run(IIrcSession& session)
{
    bool running = true;
    while (running)
    {
        std::vector<struct pollfd> sockets;
        struct pollfd listener = {_serverFd, POLLIN, 0};
        sockets.push_back(listener);
        for (std::map<int, Client>::iterator client = _connections.begin();
             client != _connections.end();)
        {
            const std::map<int, Client>::iterator current = client++;
            if (current->second.disconnectRequested)
            {
                disconnectClient(current->first, session);
                // The disconnect callback can schedule another client for closing.
                client = _connections.begin();
                sockets.resize(1);
                continue;
            }
            struct pollfd socket = {current->first, POLLIN, 0};
            if (!current->second.output.empty())
                socket.events |= POLLOUT;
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
            const short events = sockets[i].revents;
            Client& client = _connections.find(fd)->second;
            if (client.disconnectRequested || (events & (POLLERR | POLLNVAL))
                || ((events & POLLIN) && !readClient(fd, session))
                || ((events & POLLHUP) && !(events & POLLIN))
                || ((events & POLLOUT) && !writeClient(fd, client)))
                disconnectClient(fd, session);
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
