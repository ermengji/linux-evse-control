import json
import os
import socket
import subprocess
import sys
import time


SOCKET_PATH = "/tmp/linux-evse-control.sock"


def wait_for_socket(timeout_seconds):
    deadline = time.monotonic() + timeout_seconds

    while time.monotonic() < deadline:
        if os.path.exists(SOCKET_PATH):
            return

        time.sleep(0.01)

    raise RuntimeError("unix socket server did not start")


def read_json_line(socket_file):
    line = socket_file.readline()

    if not line:
        raise RuntimeError("server closed connection unexpectedly")

    return json.loads(line.decode())


def main():
    if len(sys.argv) != 2:
        raise RuntimeError(
            "expected evse_socket_server executable path"
        )

    executable = sys.argv[1]

    try:
        os.unlink(SOCKET_PATH)
    except FileNotFoundError:
        pass

    server = subprocess.Popen(
        [executable],
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )

    client = None
    socket_file = None

    try:
        wait_for_socket(3.0)

        client = socket.socket(
            socket.AF_UNIX,
            socket.SOCK_STREAM,
        )

        client.settimeout(3.0)
        client.connect(SOCKET_PATH)

        socket_file = client.makefile("rwb")

        client.sendall(
            b'{"action":"plug_'
        )

        client.sendall(
            b'in"}\n'
        )

        plug_response = read_json_line(socket_file)

        assert plug_response["success"] is True
        assert (
            plug_response["snapshot"]["state"]
            == "connected"
        )

        client.sendall(
            b'{"action":"set_vehicle_ready","ready":true}\n'
            b'{"action":"start_charging"}\n'
        )

        ready_response = read_json_line(socket_file)
        start_response = read_json_line(socket_file)

        assert ready_response["success"] is True
        assert (
            ready_response["snapshot"]["vehicle_ready"]
            is True
        )

        assert start_response["success"] is True
        assert (
            start_response["snapshot"]["state"]
            == "charging"
        )

        assert start_response["snapshot"]["session_id"]

    finally:
        if socket_file is not None:
            socket_file.close()

        if client is not None:
            client.close()

        server.terminate()

        try:
            server.wait(timeout=3.0)
        except subprocess.TimeoutExpired:
            server.kill()
            server.wait(timeout=3.0)

        try:
            os.unlink(SOCKET_PATH)
        except FileNotFoundError:
            pass


if __name__ == "__main__":
    main()