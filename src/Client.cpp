#include "Client.hpp"

Client::Client(ClientId clientId)
    : id(clientId), outputOffset(0), queuedBytes(0), disconnectRequested(false)
{
}
