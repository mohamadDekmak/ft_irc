"""Run from the repo root on Linux: python3 -B tests/network_test.py [--valgrind]."""
from contextlib import contextmanager, ExitStack
import resource
import signal
import socket
import struct
import subprocess
import sys
import tempfile
import time

from output_test import build, receive


def limit_fds():
    resource.setrlimit(resource.RLIMIT_NOFILE, (12, 12))


@contextmanager
def server(binary, valgrind=False, limited=False):
    cmd = [binary]
    if valgrind:
        cmd = ["valgrind", "--leak-check=full", "--track-fds=yes",
               "--error-exitcode=42"] + cmd
    proc = subprocess.Popen(cmd, stdout=subprocess.PIPE, text=True,
                            preexec_fn=limit_fds if limited else None)
    try:
        address = ("127.0.0.1", int(proc.stdout.readline()))
        yield lambda: socket.create_connection(address, timeout=5)
        proc.send_signal(signal.SIGINT)
        assert proc.wait(timeout=10) == 0
    finally:
        if proc.poll() is None:
            proc.kill()
            proc.wait()
        proc.stdout.close()


def echo(client, msg):
    client.sendall(msg)
    receive(client, msg)


def exercise(connect):
    with connect() as client:
        client.sendall(b"com")
        client.settimeout(0.1)
        try:
            client.recv(1)
        except socket.timeout:
            pass
        else:
            raise AssertionError("premature reply or EOF")
        client.settimeout(5)
        client.sendall(b"mand\r\n\r\nnext\r\n")
        receive(client, b"command\r\n\r\nnext\r\n")
        client.sendall(b"bad\nline\r\nvalid\r\n")
        receive(client, b"valid\r\n")
        client.sendall(b"x" * 510 + b"\r")
        time.sleep(0.05)
        client.sendall(b"\n")
        receive(client, b"x" * 510 + b"\r\n")
    for msg in (b"oom\r\n", b"x" * 511, b"x" * 511 + b"\r\n", b"close\r\nforbidden\r\n"):
        with connect() as client:
            client.sendall(msg)
            assert client.recv(1) == b""
    print("split, batched, empty, length boundary and deferred close passed")
    with connect() as survivor:
        with ExitStack() as stack:
            peers = [stack.enter_context(connect()) for _ in range(100)]
            for i, peer in enumerate(peers):
                peer.sendall(b"client%d\r\n" % i)
            for i, peer in enumerate(peers):
                receive(peer, b"client%d\r\n" % i)
                peer.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("ii", 1, 0))
        echo(survivor, b"alive\r\n")
        for i in range(500):
            with connect() as peer:
                echo(peer, b"cycle%d\r\n" % i)
        echo(survivor, b"still here\r\n")
    print("100 simultaneous peers, TCP resets and 500 reconnects passed")


def pressure(connect):
    with ExitStack() as stack:
        peers = [stack.enter_context(connect()) for _ in range(8)]
        for peer in peers:
            echo(peer, b"ready\r\n")
        with connect() as pending:
            pending.sendall(b"pending\r\n")
            time.sleep(0.35)
            echo(peers[0], b"alive\r\n")
            peers[-1].close()
            receive(pending, b"pending\r\n")
    print("FD exhaustion and recovery passed")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        binary = tmp + "/server"
        build(binary)
        with server(binary, limited=True) as connect:
            pressure(connect)
        with ExitStack() as stack:
            with server(binary, valgrind="--valgrind" in sys.argv) as connect:
                exercise(connect)
                client = stack.enter_context(connect())
                echo(client, b"shutdown\r\n")
            assert client.recv(1) == b""
        print("shutdown with live peer passed")
