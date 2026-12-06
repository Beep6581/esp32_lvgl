#!/usr/bin/env python3
"""Host-only serial capture; does not implement any simulation behavior.

Run with the ESP-IDF Python environment (PySerial and esptool installed).
Redirect stdout into a repository-local log. Reset is explicit; no flash,
console configuration, or firmware writes are performed by this script.
"""

import argparse
import os
import select
import sys
import termios
import time


def capture(port, seconds, reset):
    if reset:
        # Use the installed esptool reset sequence rather than inventing an
        # RTS/DTR combination that might leave a board in download mode.
        import serial
        from esptool.reset import HardReset

        connection = serial.Serial(port=None, baudrate=115200, timeout=0.25)
        connection.port = port
        connection.dtr = False
        connection.rts = False
        with connection:
            HardReset(connection)()
            end = time.monotonic() + seconds
            while time.monotonic() < end:
                data = connection.read(65536)
                if data:
                    sys.stdout.buffer.write(data)
                    sys.stdout.buffer.flush()
    else:
        # Avoid issuing modem-control writes when observing an existing run.
        # Disable HUPCL so closing this reader does not deliberately reset it.
        fd = os.open(port, os.O_RDONLY | os.O_NOCTTY | os.O_NONBLOCK)
        try:
            attributes = termios.tcgetattr(fd)
            attributes[0] = 0
            attributes[1] = 0
            attributes[2] &= ~(termios.PARENB | termios.CSTOPB | termios.CSIZE | termios.HUPCL)
            attributes[2] |= termios.CS8 | termios.CLOCAL | termios.CREAD
            attributes[3] = 0
            attributes[4] = termios.B115200
            attributes[5] = termios.B115200
            termios.tcsetattr(fd, termios.TCSANOW, attributes)
            end = time.monotonic() + seconds
            while time.monotonic() < end:
                if select.select([fd], [], [], 0.25)[0]:
                    data = os.read(fd, 65536)
                    if not data:
                        raise OSError("Serial device disconnected")
                    sys.stdout.buffer.write(data)
                    sys.stdout.buffer.flush()
        finally:
            os.close(fd)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", default="/dev/ttyACM0")
    parser.add_argument("--seconds", type=int, default=100)
    parser.add_argument("--reset", action="store_true", help="Explicitly restart the connected board before capture")
    args = parser.parse_args()
    if not 1 <= args.seconds <= 7200:
        parser.error("--seconds must be 1..7200")
    capture(args.port, args.seconds, args.reset)


if __name__ == "__main__":
    main()
