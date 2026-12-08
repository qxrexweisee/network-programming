"""Integration test for the local TFTP WRQ server. Start hw6_server first."""
import socket
import struct
import uuid
from pathlib import Path

ROOT = Path(__file__).resolve().parent / "files"
SERVER = ("127.0.0.1", 6969)

def packet(opcode, number):
    return struct.pack("!HH", opcode, number)

def upload(name, payload):
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
        sock.settimeout(4)
        sock.sendto(b"\x00\x02" + name.encode() + b"\x00octet\x00", SERVER)
        ack, peer = sock.recvfrom(1024)
        assert ack == packet(4, 0), ack
        blocks = [payload[i:i + 512] for i in range(0, len(payload), 512)]
        if not blocks or len(payload) % 512 == 0:
            blocks.append(b"")
        for number, block in enumerate(blocks, 1):
            sock.sendto(packet(3, number) + block, peer)
            reply, _ = sock.recvfrom(1024)
            assert reply == packet(4, number), reply

def main():
    ROOT.mkdir(parents=True, exist_ok=True)
    prefix = "test_" + uuid.uuid4().hex
    try:
        for size in (0, 1, 511, 512, 513, 1024, 1500):
            name = f"{prefix}_{size}.bin"
            payload = bytes(i % 256 for i in range(size))
            upload(name, payload)
            assert (ROOT / name).read_bytes() == payload
            upload(name, b"second")
            assert (ROOT / f"{prefix}_{size}_1.bin").read_bytes() == b"second"
            print(f"PASS: {size} bytes and duplicate filename")
    finally:
        for path in ROOT.glob(prefix + "*"):
            path.unlink()

if __name__ == "__main__":
    main()
