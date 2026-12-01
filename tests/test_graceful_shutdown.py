import json
import os
import socket
import subprocess
import sys
import time


SOCKET_PATH = "/tmp/linux-evse-control.sock"


def wait_for_socket(server_process):
    deadline = time.time() + 3.0

    while time.time() < deadline:
        if server_process.poll() is not None:
            stdout_text, stderr_text = server_process.communicate()
            raise RuntimeError(
                f"server exited before becoming ready\n"
                f"stdout: {stdout_text}\n"
                f"stderr: {stderr_text}"
            )

        if os.path.exists(SOCKET_PATH):
            return

        time.sleep(0.02)

    raise TimeoutError("Unix socket server did not become ready")


def verify_server_is_running():
    client = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    client.settimeout(2.0)

    try:
        client.connect(SOCKET_PATH)
        client.sendall(b'{"action":"plug_in"}\n')

        socket_file = client.makefile("r", encoding="utf-8")
        response_line = socket_file.readline()

        if not response_line:
            raise RuntimeError("server closed connection before response")

        response = json.loads(response_line)
        assert response["success"] is True
        assert response["snapshot"]["state"] == "connected"
    finally:
        client.close()


def main():
    if len(sys.argv) != 2:
        raise RuntimeError("expected evse_socket_server executable path")

    server_process = subprocess.Popen(
        [sys.argv[1]],
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )

    try:
        wait_for_socket(server_process)
        verify_server_is_running()

        server_process.terminate()

        try:
            return_code = server_process.wait(timeout=2.0)
        except subprocess.TimeoutExpired:
            server_process.kill()
            server_process.wait(timeout=2.0)
            raise RuntimeError("server did not exit after SIGTERM")

        stdout_text, stderr_text = server_process.communicate()

        assert return_code == 0, (
            f"expected graceful exit code 0, got {return_code}\n"
            f"stdout: {stdout_text}\n"
            f"stderr: {stderr_text}"
        )

        assert not os.path.exists(SOCKET_PATH), (
            "Unix socket path still exists after graceful shutdown"
        )

        print("graceful shutdown test passed")

    finally:
        if server_process.poll() is None:
            server_process.kill()
            server_process.wait(timeout=2.0)

        if os.path.exists(SOCKET_PATH):
            os.unlink(SOCKET_PATH)


if __name__ == "__main__":
    main()