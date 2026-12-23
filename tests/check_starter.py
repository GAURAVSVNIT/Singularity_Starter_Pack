"""Checks that a starter speaks both contracts.

    python tests/check_starter.py starters/python/horizon.yaml [--image IMAGE]

Run from the repo root with `horizon` installed and the starter built. With
--image the programs run inside that Docker image (Linux only).
"""

import argparse
import json
import os
import shlex
import shutil
import socket
import subprocess
import tempfile
import time
from contextlib import contextmanager
from pathlib import Path

from horizon.contracts.contract1 import read_weights
from horizon.contracts.contract2 import validate
from horizon.manifest import load_manifest

TIMEOUT = 30  # generous: R is slow to start on a CI machine
PRICES = "date,ticker,open,high,low,close,volume\n2024-01-01,A,10,11,9,10,100\n2024-01-01,NA,5,5,5,5,0\n2024-01-02,A,10,11,9,10,100\n"


def program(template: str, folder: str, image: str | None, **values) -> list[str]:
    argv = [token.format(**values) for token in shlex.split(template)]
    if image:
        return ["docker", "run", "--rm", "--init", "--network", "host", "-v", f"{folder}:{folder}", image, *argv]
    found = shutil.which(argv[0]) or shutil.which(argv[0] + ".exe")
    assert found, f"{argv[0]} not found: build the starter first"
    return [os.path.abspath(found), *argv[1:]]


@contextmanager
def running(argv: list[str]):
    process = subprocess.Popen(argv, stdout=subprocess.PIPE, text=True)
    try:
        yield process
    finally:
        process.terminate()
        process.wait(TIMEOUT)


def free_port() -> int:
    with socket.socket() as probe:
        probe.bind(("127.0.0.1", 0))
        return probe.getsockname()[1]


class Peer:
    """One end of a Contract 2 connection. Every line it reads must be valid."""

    def __init__(self, connection: socket.socket) -> None:
        connection.settimeout(TIMEOUT)
        self.connection, self.lines = connection, connection.makefile("rb")

    def send(self, line: dict | bytes) -> None:
        self.connection.sendall(line if isinstance(line, bytes) else json.dumps(line).encode() + b"\n")

    def read(self) -> dict:
        line = self.lines.readline()
        assert validate(line) == [], (line, validate(line))
        return json.loads(line)

    def close(self) -> None:
        self.lines.close()
        self.connection.close()


def check_strategy(command: str, folder: str, image: str | None) -> None:
    prices, weights = Path(folder, "prices.csv"), Path(folder, "weights.csv")
    prices.write_bytes(b"\xef\xbb\xbf" + PRICES.replace("\n", "\r\n").encode())  # as Excel saves it
    subprocess.run(program(command, folder, image, prices=prices, weights=weights), check=True, timeout=TIMEOUT)
    assert b"\r" not in weights.read_bytes(), "weights.csv has CRLF line endings"
    rows = read_weights(weights)
    assert rows.values.tolist() == [["2024-01-01", "A", 0], ["2024-01-01", "NA", 0], ["2024-01-02", "A", 0]], rows


def connect(port: int, process: subprocess.Popen) -> Peer:
    deadline = time.monotonic() + TIMEOUT
    while True:
        try:
            return Peer(socket.create_connection(("127.0.0.1", port), timeout=1))
        except OSError:
            assert process.poll() is None, "the engine stopped"
            assert time.monotonic() < deadline, "the engine is not listening"
            time.sleep(0.1)


def check_engine(command: str, folder: str, image: str | None) -> None:
    port = free_port()
    with running(program(command, folder, image, port=port)) as process:
        peers: list[Peer] = []

        def expect(seq: int, answer: dict | None, sender: int = 0) -> None:
            if answer is not None:
                assert (got := peers[sender].read()) == answer, got
            for peer in peers:
                update = peer.read()
                assert update == {"type": "book_update", "seq": seq, "bids": [], "asks": [], "last_trade": None}, update

        def rejected(**fields) -> dict:
            return {"type": "ack", "status": "rejected", "reason": "not_implemented", **fields}

        malformed = {"type": "error", "reason": "malformed"}
        # A connection can look open before the engine has accepted it. Its answered
        # reset proves that it has, so later messages reach every connection.
        for _ in range(4):
            peers.append(connect(port, process))
            peers[-1].send({"type": "reset"})
            expect(0, None)
        peers[0].send({"type": "new_order", "client_id": "b-1", "side": "buy", "price": 10025, "qty": 10})
        expect(1, rejected(**{"for": "new_order"}, client_id="b-1"))
        peers[1].send({"type": "cancel", "order_id": 5000000000})
        expect(2, rejected(**{"for": "cancel"}, order_id=5000000000), sender=1)
        seq = 2
        for bad in (b"hello\n", b"\xff\n", b"[1]\n", b'"reset"\n', b'{"type":"nope"}\n', b'{"type":"new_order"}\n',
                    b'{"type":"cancel","order_id":"1"}\n', b'{"type":"reset","tick":2}\n',
                    b'{"type":"reset"' + b" " * 5000 + b"}\n"):
            seq += 1
            peers[0].send(bad)
            expect(seq, malformed)
        # Two messages in one packet, the second one cut in half.
        peers[0].send(b'{"type":"cancel","order_id":1}\n{"type":"can')
        expect(seq + 1, rejected(**{"for": "cancel"}, order_id=1))
        peers[0].send(b'cel","order_id":2}\n')
        expect(seq + 2, rejected(**{"for": "cancel"}, order_id=2))
        # A client leaving must not stop the engine or cause a message.
        peers.pop().close()
        peers[0].send({"type": "reset", "tick": 5})
        expect(0, None)
        for peer in peers:
            peer.close()


def check_bot(command: str, folder: str, image: str | None) -> None:
    messages = [{"type": "session_start", "session": "seed-1", "tick": 5, "steps": 3, "step_ms": 100,
                 "max_inventory": 100, "max_msgs_per_step": 5}]
    for n in range(3):
        messages += [{"type": "book_update", "seq": n, "bids": [[100, 1]], "asks": [], "last_trade": None},
                     {"type": "step", "n": n, "t_ms": n * 100, "inventory": 0, "cash": 0}]
    messages += [{"type": "frozen", "reason": "inventory_breach", "step": 2},
                 {"type": "session_end", "pnl": 0, "inventory": 0, "penalty": 0}]
    with socket.create_server(("127.0.0.1", 0)) as server:
        server.settimeout(TIMEOUT)
        with running(program(command, folder, image, host="127.0.0.1", port=server.getsockname()[1])) as process:
            simulator = Peer(server.accept()[0])
            for message in messages:
                simulator.send(message)
                if message["type"] == "step":
                    assert (got := simulator.read()) == {"type": "end_step", "n": message["n"]}, got
            printed, _ = process.communicate(timeout=TIMEOUT)
            simulator.close()
            assert process.returncode == 0, f"the bot exited with {process.returncode}"
            assert printed.split() == [message["type"] for message in messages], printed


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("manifest")
    parser.add_argument("--image")
    args = parser.parse_args()
    manifest = load_manifest(args.manifest)
    with tempfile.TemporaryDirectory() as folder:
        os.chmod(folder, 0o777)  # the image may run as another user
        for name, check in (("strategy", check_strategy), ("engine", check_engine), ("bot", check_bot)):
            check(manifest[name], folder, args.image)
            print(f"{name}: OK", flush=True)


if __name__ == "__main__":
    main()
