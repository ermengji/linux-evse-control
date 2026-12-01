import json
import os
import socket
import subprocess
import sys
import time


SOCKET_PATH = "/tmp/linux-evse-control.sock"


def read_json_line(client):
    socket_file = client.makefile("r", encoding="utf-8")
    line = socket_file.readline()

    if not line:
        raise RuntimeError("server closed connection before response")

    return json.loads(line)


def wait_for_server(server_process):
    deadline = time.time() + 3.0

    while time.time() < deadline:
        if server_process.poll() is not None:
            stderr_text = server_process.stderr.read()
            raise RuntimeError(f"server exited early: {stderr_text}")

        if os.path.exists(SOCKET_PATH):
            return

        time.sleep(0.02)

    raise TimeoutError("Unix socket server did not become ready")


def main():
    if len(sys.argv) != 2:
        raise RuntimeError("expected evse_socket_server executable path")

    server_path = sys.argv[1]

    server_process = subprocess.Popen(
        [server_path],
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )

    client_a = None
    client_b = None

    try:
        wait_for_server(server_process)

        client_a = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        client_b = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)

        client_a.settimeout(2.0)
        client_b.settimeout(2.0)

        client_a.connect(SOCKET_PATH)
        client_b.connect(SOCKET_PATH)

        client_a.sendall(b'{"action":"plug')

        time.sleep(0.05)

        client_b.sendall(b'{"action":"plug_in"}\n')
        response_b = read_json_line(client_b)

        assert response_b["success"] is True
        assert response_b["snapshot"]["state"] == "connected"

        client_a.sendall(b'_in"}\n')
        response_a = read_json_line(client_a)

        assert response_a["success"] is False
        assert response_a["snapshot"]["state"] == "connected"

        print("multi-client epoll test passed")

    finally:
        if client_a is not None:
            client_a.close()

        if client_b is not None:
            client_b.close()

        server_process.terminate()

        try:
            server_process.wait(timeout=2.0)
        except subprocess.TimeoutExpired:
            server_process.kill()
            server_process.wait(timeout=2.0)


if __name__ == "__main__":
    main()