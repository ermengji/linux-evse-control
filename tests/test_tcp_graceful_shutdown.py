import signal
import subprocess
import sys
import time


def main():
    if len(sys.argv) != 2:
        raise RuntimeError("expected evse_tcp_server executable path")

    server_process = subprocess.Popen(
        [sys.argv[1]],
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )

    try:
        time.sleep(0.2)

        server_process.send_signal(signal.SIGINT)

        return_code = server_process.wait(timeout=2.0)

        assert return_code == 0

        print("TCP graceful shutdown test passed")

    finally:
        if server_process.poll() is None:
            server_process.terminate()

            try:
                server_process.wait(timeout=2.0)
            except subprocess.TimeoutExpired:
                server_process.kill()
                server_process.wait(timeout=2.0)


if __name__ == "__main__":
    main()