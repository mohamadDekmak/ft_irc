#include "Server.hpp"
#include <poll.h>
#include <cerrno>
#include <cstdio>
#include <iostream>
#include <vector>
#include <new>

volatile std::sig_atomic_t Server::_stopRequested = 0;

void Server::handleStop(int)
{
    _stopRequested = 1;
}

int Server::run(IIrcSession& session)
{
    int status = 1;
    try
    {
        status = eventLoop(session);
    }
    catch (const std::bad_alloc&)
    {
        std::cerr << "Error: insufficient memory" << std::endl;
    }
    while (!_connections.empty())
        disconnectClient(_connections.begin()->first, session);
    return status;
}

int Server::eventLoop(IIrcSession& session)
{
    // Bound the wait if a stop signal arrives just before poll().
    const int pollTimeoutMs = 250;
    bool pauseAccept = false;
    std::vector<struct pollfd> sockets;
    while (!_stopRequested)
    {
        sockets.clear();
        struct pollfd listener = {pauseAccept ? -1 : _serverFd, POLLIN, 0};
        pauseAccept = false;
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
        const int ready = poll(&sockets[0], sockets.size(), pollTimeoutMs);
        if (ready == -1)
        {
            if (errno == EINTR)
                continue;
            std::perror("poll");
            return 1;
        }
        if (ready == 0)
            continue;
        for (std::size_t i = 1; !_stopRequested && i < sockets.size(); ++i)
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
            return 1;
        }
        if (!_stopRequested && (sockets[0].revents & POLLIN))
        {
            // Ensure room to poll a new connection before accepting it.
            try
            {
                if (sockets.capacity() == sockets.size())
                    sockets.reserve(sockets.size() * 2);
            }
            catch (const std::bad_alloc&)
            {
                pauseAccept = true;
                continue;
            }
            const AcceptResult result = acceptClient(session);
            if (result == ACCEPT_FATAL)
                return 1;
            pauseAccept = result == ACCEPT_PAUSE;
        }
    }
    return 0;
}
