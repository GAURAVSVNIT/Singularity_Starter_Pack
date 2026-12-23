"""Contract 2 server stub: answers every order and cancel with "not_implemented".

    python engine.py --port 9000

Replace `handle` with your own matching engine. One loop serves every
connection, so messages are answered one at a time in the order they arrive.
"""

import argparse
import json
import selectors
import socket

MAX_LINE_BYTES = 4096


def is_int(value) -> bool:
    return isinstance(value, int) and not isinstance(value, bool)


class Engine:
    def __init__(self) -> None:
        self.seq = 0

    def book_update(self) -> dict:
        return {"type": "book_update", "seq": self.seq, "bids": [], "asks": [], "last_trade": None}

    def handle(self, line: bytes) -> tuple[dict | None, dict]:
        """The answer to the sender (None for a reset) and the book_update for everyone."""
        answer = {"type": "error", "reason": "malformed"}
        try:
            message = json.loads(line.decode("utf-8")) if len(line) < MAX_LINE_BYTES else None
        except (ValueError, RecursionError):
            message = None
        if isinstance(message, dict):
            kind = message.get("type")
            if kind == "reset" and message.get("tick", 1) in (1, 5, 10):
                self.seq = 0
                return None, self.book_update()
            client_id, order_id = message.get("client_id"), message.get("order_id")
            if kind == "new_order" and isinstance(client_id, str) and 1 <= len(client_id) <= 32:
                answer = {"type": "ack", "for": "new_order", "client_id": client_id,
                          "status": "rejected", "reason": "not_implemented"}
            elif kind == "cancel" and is_int(order_id):
                answer = {"type": "ack", "for": "cancel", "order_id": order_id,
                          "status": "rejected", "reason": "not_implemented"}
        self.seq += 1
        return answer, self.book_update()


def send(connection: socket.socket, message: dict) -> None:
    try:
        connection.sendall(json.dumps(message, separators=(",", ":")).encode() + b"\n")
    except OSError:
        pass  # the client has gone; the read loop will notice


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", type=int, required=True)
    port = parser.parse_args().port

    engine = Engine()
    buffers: dict[socket.socket, bytes] = {}
    listener = socket.create_server(("127.0.0.1", port))
    selector = selectors.DefaultSelector()
    selector.register(listener, selectors.EVENT_READ)
    while True:
        for key, _ in selector.select(timeout=1):  # the timeout lets Ctrl+C work on Windows
            if key.fileobj is listener:
                connection, _ = listener.accept()
                connection.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
                buffers[connection] = b""
                selector.register(connection, selectors.EVENT_READ)
                continue
            connection = key.fileobj
            try:
                data = connection.recv(65536)
            except OSError:
                data = b""
            if not data:
                selector.unregister(connection)
                del buffers[connection]
                connection.close()
                continue
            *lines, buffers[connection] = (buffers[connection] + data).split(b"\n")
            for line in lines:
                answer, update = engine.handle(line)
                if answer is not None:
                    send(connection, answer)
                for client in buffers:
                    send(client, update)


if __name__ == "__main__":
    main()
