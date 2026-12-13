#ifndef SERVER_HPP
#define SERVER_HPP

#include "IrcContract.hpp"
#include <map>
#include <string>

class Server : public ITransport
{
private:
    int _port;
    std::string _password;
    int _serverFd;
    ClientId _nextClientId;
    std::map<int, ClientId> _connections;

    bool acceptClient(IIrcSession& session);
    void disconnectClient(int fd, IIrcSession& session);

public:
    Server(int port, const std::string& password);
    virtual ~Server();

    bool createSocket();
    bool bindSocket();
    bool listenSocket();
    int run(IIrcSession& session);

    virtual bool queueReply(ClientId id, const std::string& line);
    virtual void requestDisconnect(ClientId id);
};

#endif
