"""Opt-in lab check. Start the listener before resetting the provisioned ESP32."""
import argparse
import ipaddress
import json
from pathlib import Path
import secrets
import socket
import statistics
import struct
import threading
import time


def receive_exact(sock, size):
    buf = bytearray()
    while len(buf) < size:
        chunk = sock.recv(size - len(buf))
        if not chunk:
            raise RuntimeError("Peer closed before the complete reply")
        buf.extend(chunk)
    return buf


def run(address, port, traced):
    session = ("TE1_" if traced else "OFF_") + secrets.token_hex(16)
    records = []
    stop = threading.Event()
    config = json.loads((Path(__file__).resolve().parents[1] /
                         "examples/task11-peer-validation.json").read_text())
    elapsed = []
    with socket.socket(type=socket.SOCK_DGRAM) as udp, socket.socket() as listener:
        udp.bind((address, port))
        udp.settimeout(0.2)
        listener.bind((address, port))
        listener.listen(1)
        listener.settimeout(60)
        print("Listening. Start the physical peer now.", flush=True)
        conn, peer = listener.accept()

        def collect():
            while not stop.is_set() and len(records) < 8192:
                try:
                    data, sender = udp.recvfrom(1401)
                    if sender[0] == peer[0] and len(data) <= 1400:
                        row = json.loads(data)
                        if isinstance(row, dict) and row.get("session") == session:
                            records.append(row)
                except (TimeoutError, UnicodeError, ValueError):
                    continue

        collector = threading.Thread(target=collect)
        collector.start()
        try:
            with conn:
                conn.settimeout(5)
                sequence = replies = 0

                def send(kind, payload, expected=None):
                    nonlocal sequence, replies
                    sequence += 1
                    wire = json.dumps(dict(version=1, type=kind, session=session,
                                           sequence=str(sequence), reply_to="0",
                                           payload_json=json.dumps(payload))).encode()
                    frame = struct.pack(">I", len(wire)) + wire
                    start = time.perf_counter_ns()
                    conn.sendall(frame)
                    if expected is None:
                        return
                    length, = struct.unpack(">I", receive_exact(conn, 4))
                    assert 0 < length <= 8192
                    raw_reply = receive_exact(conn, length)
                    duration = (time.perf_counter_ns() - start) / 1e6
                    reply = json.loads(raw_reply)
                    replies += 1
                    assert (reply["session"], reply["type"], reply["sequence"], reply["reply_to"]) == (
                        session, expected, str(replies), str(sequence))
                    if kind == "REQUEST" and expected == "RESPONSE":
                        elapsed.append(duration)
                    return json.loads(reply["payload_json"])

                send("HELLO", {}, "HELLO_ACK")
                send("CONFIG", config, "CONFIG_READY")
                first = dict(request_id="R0", time_s=0, src=0, dst=2)
                for i in range(8):
                    send("OBS_BEGIN", {})
                    for car in ("Z", "B", "A"):
                        distant = car == ("Z" if i % 2 == 0 else "B")
                        send("OBS", dict(elevator_id=car, time_s=i, floor=5 if distant else 0,
                                         queue=[], persons=0, load_kg=0))
                    send("OBS_END", {}, "OBS_APPLIED")
                    if i == 1:
                        assert send("REQUEST", first, "RESPONSE") == dict(request_id="R0", elevator_id="A")
                    request = dict(first, request_id=f"R{i}", time_s=i)
                    choice = "A" if i % 2 == 0 else "Z"
                    assert send("REQUEST", request, "RESPONSE") == dict(request_id=f"R{i}", elevator_id=choice)
                # Reusing an ID with a different destination must terminate the session.
                send("REQUEST", dict(first, dst=3), "ERROR")
            until = time.monotonic() + 1.5
            while time.monotonic() < until and not any(r.get("kind") == "close" for r in records):
                time.sleep(0.03)
        finally:
            stop.set()
            collector.join()

    print("Eight analytical choices, a retained replay and a rejection verified.",
          "Median successful PC RTT (ms):", round(statistics.median(elapsed), 3))
    if not traced:
        assert not records
        return
    rows = sorted(records, key=lambda r: r["seq"])
    if rows:
        footer = next((r for r in rows if r["kind"] == "close"), {})
        print("Received records:", len(rows), "last sequence:", rows[-1]["seq"],
              "footer:", bool(footer), "device drops:", footer.get("dropped"),
              "main stack min:", min((r["stack_free_min_bytes"] for r in rows if r["kind"] == "end"), default=None))
    assert rows and rows[0]["kind"] == "hello", "No device identification received"
    assert rows[-1]["kind"] == "close" and rows[-1]["dropped"] == 0, "Incomplete device trace"
    assert [r["seq"] for r in rows] == list(range(1, len(rows) + 1))
    decisions = [r for r in rows if r["kind"] == "decision"]
    assert [r["elevator_id"] for r in decisions] == list("AAZAZAZAZ")
    assert [r["retained"] for r in decisions] == [False, True] + [False] * 7
    candidates = [r for r in rows if r["kind"] == "candidate"]
    assert len(candidates) == 24
    for candidate in candidates:
        i = int(candidate["request_id"][1:])
        car = candidate["elevator_id"]
        # The fixture costs 7 s for a car at 0, plus 6 s for travel from 5.
        expected = 7 + (6 if car == ("Z" if i % 2 == 0 else "B") else 0)
        if car == "Z":
            expected -= 2e-9
        assert abs(candidate["score_s"] - expected) < 1e-12
    assert sum(r["kind"] == "rejected" for r in rows) == 1
    ends = [r for r in rows if r["kind"] == "end"]
    assert len(ends) == 10
    print("Complete device records:", len(rows), "Median traced allocator duration (us):",
          statistics.median(r["duration_us"] for r in ends if r["duration_us"] is not None),
          "minimum main stack headroom (bytes):", min(r["stack_free_min_bytes"] for r in ends),
          "minimum internal heap (bytes):", min(r["heap_min_bytes"] for r in ends),
          "sender stack headroom at close (bytes):", rows[-1]["sender_stack_free_min_bytes"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("address", type=ipaddress.IPv4Address)
    parser.add_argument("port", type=int)
    parser.add_argument("mode", choices=["off", "trace"])
    args = parser.parse_args()
    if not any(args.address in ipaddress.IPv4Network(network)
               for network in ("10.0.0.0/8", "172.16.0.0/12", "192.168.0.0/16")):
        parser.error("Select an assigned private IPv4 address")
    if not 1 <= args.port <= 65535:
        parser.error("Select the provisioned TCP port")
    run(str(args.address), args.port, args.mode == "trace")
