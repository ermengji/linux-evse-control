import json
import socket
import subprocess
import sys
import time


HOST = "127.0.0.1"
PORT = 19090


def connect_with_retry():
    deadline = time.time() + 3.0

    while time.time() < deadline:
        client = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        client.settimeout(2.0)

        try:
            client.connect((HOST, PORT))
            return client
        except ConnectionRefusedError:
            client.close()
            time.sleep(0.02)

    raise TimeoutError("TCP server did not accept connections")


def send_command(client, command):
    client.sendall((json.dumps(command) + "\n").encode())

    buffer = bytearray()

    while b"\n" not in buffer:
        buffer.extend(client.recv(4096))

    line, _, _ = buffer.partition(b"\n")
    return json.loads(line.decode())

def test_multiple_clients():
    first_client = connect_with_retry()
    second_client = connect_with_retry()

    try:
        first_client.sendall(
            (json.dumps({"action": "plug_in"}) + "\n").encode()
        )

        second_client.sendall(
            (json.dumps({"action": "plug_in"}) + "\n").encode()
        )

        first_response = json.loads(
            first_client.recv(4096).split(b"\n", 1)[0].decode()
        )

        second_response = json.loads(
            second_client.recv(4096).split(b"\n", 1)[0].decode()
        )

        assert first_response["success"] != second_response["success"]

        first_client.sendall(
            (json.dumps({"action": "unplug"}) + "\n").encode()
        )

        first_client.recv(4096)

    finally:
        first_client.close()
        second_client.close()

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
        client = connect_with_retry()

        test_multiple_clients()
        plug_response = send_command(
            client,
            {"action": "plug_in"},
        )
        assert plug_response["success"] is True

        ready_response = send_command(
            client,
            {
                "action": "set_vehicle_ready",
                "ready": True,
            },
        )
        assert ready_response["success"] is True

        start_response = send_command(
            client,
            {"action": "start_charging"},
        )
        assert start_response["success"] is True

        stop_response = send_command(
            client,
            {"action": "stop_charging"},
        )
        assert stop_response["success"] is True
        assert stop_response["snapshot"]["state"] == "finished"
        assert stop_response["completed_record"] is not None

        print("TCP socket integration test passed")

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