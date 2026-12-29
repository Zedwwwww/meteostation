"""Minimal serial monitor for the ESP8266 course project.

Usage:
    python serial_monitor.py --list
    python serial_monitor.py --port COM5 --baud 74880
    python serial_monitor.py --port COM5 --baud 115200 --seconds 10

Requires pyserial installed under D:\\ESP8266\\python (already prepared).
"""
import argparse
import sys
import time

sys.path.insert(0, r"D:\ESP8266\python")

import serial  # noqa: E402
from serial.tools import list_ports  # noqa: E402


def show_ports():
    ports = list(list_ports.comports())
    if not ports:
        print("No serial ports found. Check USB cable/driver (CH340 or CP210x).")
        return
    for p in ports:
        print(f"{p.device}\t{p.description}\t{p.hwid}")


def main():
    ap = argparse.ArgumentParser(description="ESP8266 serial monitor")
    ap.add_argument("--port", help="serial port, e.g. COM5")
    ap.add_argument("--baud", type=int, default=115200, help="baud rate (ROM log: 74880, app: 115200)")
    ap.add_argument("--seconds", type=float, default=0, help="exit after N seconds (0 = run until Ctrl+C)")
    ap.add_argument("--list", action="store_true", help="list serial ports and exit")
    args = ap.parse_args()

    if args.list or not args.port:
        show_ports()
        if not args.port:
            return

    ser = serial.Serial(args.port, args.baud, timeout=0.5)
    # Keep DTR/RTS de-asserted like SDK's miniterm (--rts 0 --dtr 0),
    # otherwise the NodeMCU auto-reset circuit can hold the chip in reset.
    ser.dtr = False
    ser.rts = False
    print(f"[monitor] {args.port} @ {args.baud} baud, Ctrl+C to stop")
    start = time.time()
    try:
        while True:
            if args.seconds and time.time() - start >= args.seconds:
                break
            data = ser.read(512)
            if data:
                sys.stdout.write(data.decode("utf-8", errors="replace"))
                sys.stdout.flush()
    except KeyboardInterrupt:
        pass
    finally:
        ser.close()
        print("\n[monitor] closed")


if __name__ == "__main__":
    main()
