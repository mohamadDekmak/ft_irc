#ifndef SERVER_HPP
#define SERVER_HPP

#include "IrcContract.hpp"
#include "Client.hpp"
#include <map>
#include <string>

class Server : public ITransport
{
private:
    int _port;
    std::string _password;
    int _serverFd;
    ClientId _nextClientId;
    std::map<int, Client> _connections;

    bool acceptClient(IIrcSession& session);
    bool readClient(int fd, IIrcSession& session);
    bool writeClient(int fd, Client& client);
    Client* findClient(ClientId id);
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
