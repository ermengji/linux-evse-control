import json
import subprocess
import sys


def main():
    if len(sys.argv) != 2:
        raise RuntimeError("expected evse_controller executable path")

    executable = sys.argv[1]

    commands = [
        {"action": "plug_in"},
        {"action": "set_vehicle_ready", "ready": True},
        {"action": "start_charging"},
        {"action": "stop_charging"},
    ]

    request_text = "\n".join(
        json.dumps(command) for command in commands
    ) + "\n"

    completed = subprocess.run(
        [executable],
        input=request_text,
        text=True,
        capture_output=True,
        timeout=5,
        check=False,
    )

    if completed.returncode != 0:
        raise RuntimeError(
            f"controller exited with {completed.returncode}: "
            f"{completed.stderr}"
        )

    output_lines = [
        line
        for line in completed.stdout.splitlines()
        if line.strip()
    ]

    assert len(output_lines) == 4

    responses = [
        json.loads(line)
        for line in output_lines
    ]

    assert responses[0]["success"] is True
    assert responses[0]["snapshot"]["state"] == "connected"

    assert responses[1]["success"] is True
    assert responses[1]["snapshot"]["vehicle_ready"] is True

    assert responses[2]["success"] is True
    assert responses[2]["snapshot"]["state"] == "charging"
    assert responses[2]["snapshot"]["session_id"]

    session_id = responses[2]["snapshot"]["session_id"]

    assert responses[3]["success"] is True
    assert responses[3]["snapshot"]["state"] == "finished"
    assert responses[3]["completed_record"] is not None
    assert (
        responses[3]["completed_record"]["session_id"]
        == session_id
    )


if __name__ == "__main__":
    main()