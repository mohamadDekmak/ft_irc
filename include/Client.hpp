#ifndef CLIENT_HPP
#define CLIENT_HPP

#include "IrcContract.hpp"
#include <string>

struct Client
{
    ClientId id;
    std::string input;

    explicit Client(ClientId clientId);
};

#endif
