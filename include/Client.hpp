#ifndef CLIENT_HPP
#define CLIENT_HPP

#include "IrcContract.hpp"
#include <cstddef>
#include <deque>
#include <string>

struct Client
{
    ClientId id;
    std::string input;
    std::deque<std::string> output;
    std::size_t outputOffset;
    std::size_t queuedBytes;
    bool disconnectRequested;

    explicit Client(ClientId clientId);
};

#endif
