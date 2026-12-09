import socket
import subprocess
import sys
import time


HOST = "127.0.0.1"
PORT = 19090


def main():
    if len(sys.argv) != 2:
        raise RuntimeError("expected evse_tcp_server executable path")

    server_process = subprocess.Popen(
        [sys.argv[1]],
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )

    client = None

    try:
        time.sleep(0.2)

        client = socket.socket(
            socket.AF_INET,
            socket.SOCK_STREAM,
        )

        client.settimeout(2.0)
        client.connect((HOST, PORT))

        oversized_request = b"x" * (64 * 1024 + 1)
        client.sendall(oversized_request)

        try:
            data = client.recv(4096)
            assert data == b""
        except ConnectionResetError:
            pass

        print("TCP request limit test passed")

    finally:
        if client is not None:
            client.close()

        if server_process.poll() is None:
            server_process.terminate()

            try:
                server_process.wait(timeout=2.0)
            except subprocess.TimeoutExpired:
                server_process.kill()
                server_process.wait(timeout=2.0)


if __name__ == "__main__":
    main()