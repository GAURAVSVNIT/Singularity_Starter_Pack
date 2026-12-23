"""Contract 2 client stub: prints each message type and ends every step.

    python bot.py --host 127.0.0.1 --port 9100

Send your orders before `end_step`, at most 5 messages per step.
"""

import argparse
import json
import socket


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--host", required=True)
    parser.add_argument("--port", type=int, required=True)
    args = parser.parse_args()

    with socket.create_connection((args.host, args.port)) as connection:
        connection.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        for line in connection.makefile("rb"):
            message = json.loads(line)
            print(message["type"], flush=True)
            if message["type"] == "step":
                reply = {"type": "end_step", "n": message["n"]}
                connection.sendall(json.dumps(reply, separators=(",", ":")).encode() + b"\n")
            elif message["type"] == "session_end":
                break


if __name__ == "__main__":
    main()
