"""Capture a completed HMP screendump, optionally after typing a command."""
import socket
import sys
import time


def prompt(monitor):
    data = b""
    while not data.endswith(b"(qemu) "):
        chunk = monitor.recv(8192)
        if not chunk:
            raise SystemExit("QEMU monitor disconnected")
        data += chunk


with socket.socket(socket.AF_UNIX) as monitor:
    monitor.settimeout(10)
    monitor.connect(sys.argv[1])
    prompt(monitor)
    for key in sys.argv[3:]:
        monitor.sendall(f"sendkey {key}\n".encode())
        prompt(monitor)
        time.sleep(0.5)
    monitor.sendall(f'screendump "{sys.argv[2]}"\n'.encode())
    prompt(monitor)
