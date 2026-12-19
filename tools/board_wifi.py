#!/usr/bin/env python3
"""Tells the watch on the ESP32-S3 board which Wi-Fi network to join.

    python3 tools/board_wifi.py /dev/cu.usbmodem1101

It asks for the network's name and its password (not shown while typed), sends them over the board's
console once, and prints what the board says about the network for a while. The board keeps them in
its own storage, not encrypted; nothing is written to a file here. Run it in a terminal of your own:
whoever runs it sees the name.
"""

import getpass
import sys
import time

import serial

LISTEN_SECONDS = 20
BAUD = 115200
LONGEST_NAME = 32
LONGEST_PASSWORD = 63


def main() -> int:
    if len(sys.argv) != 2:
        print(__doc__)
        return 2
    name = input("Network name: ").strip()
    password = getpass.getpass("Password: ")
    if not name or len(name.encode()) > LONGEST_NAME or len(password.encode()) > LONGEST_PASSWORD:
        print("The name must be 1 to 32 bytes and the password at most 63.")
        return 1
    if "\t" in name or "\t" in password:
        print("A tab cannot be sent.")
        return 1
    with serial.Serial(sys.argv[1], BAUD, timeout=0.2) as port:
        time.sleep(1)
        port.write(f"n {name}\t{password}\n".encode())
        end = time.time() + LISTEN_SECONDS
        while time.time() < end:
            line = port.readline().decode("utf-8", "replace").rstrip()
            if " net: " in line:
                print(line)
    return 0


if __name__ == "__main__":
    sys.exit(main())
