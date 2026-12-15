# Part A handoff

Reviewed against the local ft_irc subject v9.1, chapters II, IV and VI.

## Read the code in this order

1. src/main.cpp validates arguments and installs signal handlers. SIGPIPE is ignored. SIGINT and SIGTERM set the stop flag.
2. src/ServerSockets.cpp creates the IPv4 TCP listener, sets SO_REUSEADDR before bind, and uses F_SETFL with O_NONBLOCK on every socket. ClientId survives independently of fd reuse.
3. src/Server.cpp uses one poll loop for accept, read and write. Temporary resource pressure skips the listener for one poll cycle while existing peers continue. The 250 ms timeout bounds idle shutdown latency if a signal arrives just before poll.
4. src/ServerIO.cpp accumulates CRLF lines, calls the session, and sends queued replies on POLLOUT. A short write advances outputOffset. Each connection has a 510-byte input payload limit and a 64 KiB unsent output budget including CRLF.
5. disconnectClient removes the map entry, closes the fd and notifies the session. A requested close discards pending replies. Shutdown releases all clients before the server destructor closes the listener.

## Reproduce on Linux or WSL

Run from the project root.

    make re
    make
    python3 tests/output_test.py
    python3 -B tests/network_test.py --valgrind

The second make should do no work. The test binaries use a fake session, loopback TCP and GNU linker wrappers. They are excluded from ircserv. The large synthetic reply exercises partial sends. The lifecycle suite checks framing, malformed reply rejection, callback order, simulated allocation failure, resets, reconnects, FD pressure and shutdown. Valgrind covers the main stress run. The separate low-FD test runs outside Valgrind.

## Remaining joint work

- Main still has the one-argument CommandHandler stub. A temporary build with IRC_Logic at ebde800 used CommandHandler session(server, argv[2]) and verified wrong-password 464 and successful registration 001. Apply that constructor change together with the matching handler during integration.
- Agree on reply overflow and graceful QUIT semantics. The transport returns false on overflow. The session owns formatting, IRC length policy for outgoing messages and command validation.
- Choose a reference client (Irssi is a candidate). Verify registration, private and channel messaging, channel cleanup, operators, KICK, INVITE, TOPIC and MODE i/t/k/o/l. Run Valgrind again on the integrated binary before submission.
