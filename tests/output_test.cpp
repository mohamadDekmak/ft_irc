#include "Server.hpp"
#include <cassert>
#include <iostream>
#include <netinet/in.h>
#include <sys/socket.h>

extern "C" int __real_bind(int, const sockaddr*, socklen_t);
extern "C" ssize_t __real_send(int, const void*, size_t, int);

// Keep the test local and let Linux pick an unused port.
extern "C" int __wrap_bind(int fd, const sockaddr*, socklen_t)
{
    sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    sockaddr* p = reinterpret_cast<sockaddr*>(&addr);
    socklen_t len = sizeof(addr);
    int size = 4096;
    assert(setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &size, sizeof(size)) == 0);
    assert(__real_bind(fd, p, len) == 0);
    assert(getsockname(fd, p, &len) == 0);
    std::cout << ntohs(addr.sin_port) << std::endl;
    return 0;
}

extern "C" ssize_t __wrap_send(int fd, const void* data, size_t len, int flags)
{
    ssize_t n = __real_send(fd, data, len, flags);
    if (n > 0 && static_cast<size_t>(n) < len)
        std::cout << "partial " << n << "/" << len << std::endl;
    return n;
}

struct FakeSession : IIrcSession
{
    ITransport& net;
    explicit FakeSession(ITransport& transport) : net(transport) {}
    void onClientConnected(ClientId) {}
    void onClientDisconnected(ClientId) {}
    void onCommand(ClientId id, const std::string& line)
    {
        if (line == "bulk")
        {
            // Synthetic transport payload, fills 64 KiB including both CRLFs.
            std::string payload;
            for (int i = 0; i < 65528; ++i)
                payload += 'a' + i % 23;
            assert(net.queueReply(id, payload));
            assert(net.queueReply(id, "tail"));
            assert(!net.queueReply(id, "overflow"));
        }
        else
            assert(net.queueReply(id, line));
    }
};

int main()
{
    Server server(0, "test");
    FakeSession session(server);
    assert(server.createSocket() && server.bindSocket() && server.listenSocket());
    return server.run(session);
}
