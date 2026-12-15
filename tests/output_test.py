import signal
import socket
import subprocess
import tempfile
from pathlib import Path

def receive(sock, expected):
    data = bytearray()
    while len(data) < len(expected):
        part = sock.recv(len(expected) - len(data))
        assert part, "unexpected EOF"
        data.extend(part)
    assert data == expected

def timeout(signum, frame):
    raise TimeoutError('server did not report a partial send')

def run(binary):
    proc = subprocess.Popen([binary], stdout=subprocess.PIPE, text=True)
    try:
        signal.signal(signal.SIGALRM, timeout)
        signal.alarm(10)
        address = ("127.0.0.1", int(proc.stdout.readline()))
        with socket.socket() as slow:
            slow.settimeout(5)
            slow.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 4096)
            slow.connect(address)
            slow.sendall(b"bulk\r\n")
            event = proc.stdout.readline().strip()
            assert event.startswith("partial "), event
            signal.alarm(0)
            print(event)
            with socket.create_connection(address, timeout=2) as fast:
                for i in range(20):
                    msg = b"ping%d\r\n" % i
                    fast.sendall(msg)
                    receive(fast, msg)
                print("20 fast replies while slow reader paused")
                payload = bytes(97 + i % 23 for i in range(65528))
                receive(slow, payload + b"\r\ntail\r\n")
                slow.sendall(b"again\r\n")
                receive(slow, b"again\r\n")
                print("65536 bytes verified, overflow rejected, queue reusable")
    finally:
        signal.alarm(0)
        proc.terminate()
        assert proc.wait(timeout=5) == 0

def build(binary):
    subprocess.run(["c++", "-Wall", "-Wextra", "-Werror", "-std=c++98",
                    "-Iinclude", str(Path(__file__).with_suffix(".cpp")),
                    "src/Server.cpp", "src/ServerSockets.cpp", "src/ServerIO.cpp",
                    "src/Client.cpp", "-Wl,--wrap=send,--wrap=bind", "-o", binary],
                   check=True)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        binary = tmp + "/server"
        build(binary)
        run(binary)
