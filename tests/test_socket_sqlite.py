import json
import os
import shutil
import socket
import sqlite3
import subprocess
import sys
import tempfile
import time


SOCKET_PATH = "/tmp/linux-evse-control.sock"


def wait_for_socket(process):
    deadline = time.time() + 3.0

    while time.time() < deadline:
        if process.poll() is not None:
            raise RuntimeError("server exited before socket was ready")

        if os.path.exists(SOCKET_PATH):
            return

        time.sleep(0.02)

    raise TimeoutError("socket was not created")


def send_command(client, command):
    client.sendall((json.dumps(command) + "\n").encode())

    socket_file = client.makefile("r", encoding="utf-8")
    line = socket_file.readline()

    if not line:
        raise RuntimeError("server closed connection before response")

    return json.loads(line)


def main():
    if len(sys.argv) != 2:
        raise RuntimeError("expected evse_socket_server executable path")

    temporary_directory = tempfile.mkdtemp(prefix="evse-sqlite-test-")
    server_process = None

    try:
        server_process = subprocess.Popen(
            [sys.argv[1]],
            cwd=temporary_directory,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
        )

        wait_for_socket(server_process)

        client = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        client.settimeout(2.0)
        client.connect(SOCKET_PATH)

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
        assert stop_response["completed_record"] is not None

        session_id = stop_response["completed_record"]["session_id"]

        client.close()

        database_path = os.path.join(
            temporary_directory,
            "charging.db",
        )

        connection = sqlite3.connect(database_path)

        row = connection.execute(
            """
            SELECT session_id, gun_id, energy_kwh, cost_cents
            FROM charging_records
            WHERE session_id = ?
            """,
            (session_id,),
        ).fetchone()

        connection.close()

        assert row is not None
        assert row[0] == session_id
        assert row[1] == 1

        print("socket sqlite integration test passed")

    finally:
        if server_process is not None and server_process.poll() is None:
            server_process.terminate()
            server_process.wait(timeout=2.0)

        if os.path.exists(SOCKET_PATH):
            os.unlink(SOCKET_PATH)

        shutil.rmtree(temporary_directory)


if __name__ == "__main__":
    main()