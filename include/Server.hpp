#ifndef SERVER_HPP
#define SERVER_HPP

#include "IrcContract.hpp"
#include "Client.hpp"
#include <csignal>
#include <map>
#include <string>

class Server : public ITransport
{
private:
    static volatile std::sig_atomic_t _stopRequested;
    int _port;
    std::string _password;
    int _serverFd;
    ClientId _nextClientId;
    std::map<int, Client> _connections;

    enum AcceptResult { ACCEPT_OK, ACCEPT_PAUSE, ACCEPT_FATAL };
    AcceptResult acceptClient(IIrcSession& session);
    int eventLoop(IIrcSession& session);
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
    static void handleStop(int);
    int run(IIrcSession& session);

    virtual bool queueReply(ClientId id, const std::string& line);
    virtual void requestDisconnect(ClientId id);
};

#endif
