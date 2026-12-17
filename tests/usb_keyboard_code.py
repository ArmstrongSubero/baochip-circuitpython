# USB keyboard test
#
# A low speed USB keyboard on PB11 (D+) and PB12 (D-). Type on it and
# each line shows what arrived.

import sys
import time

import board
import baousb
import supervisor

print("USB KEYBOARD TEST")
kbd = baousb.Keyboard(board.PB11, board.PB12)

print("waiting for a keyboard")
while not baousb.connected():
    time.sleep(0.1)
print("keyboard connected")
print("stats", baousb.stats())
print("Type on the USB keyboard")

typed = ""
shown = time.monotonic()
while True:
    count = supervisor.runtime.serial_bytes_available
    if count:
        typed += sys.stdin.read(count)
        print("typed %r report %s" % (typed, baousb.report().hex()))
    if not baousb.connected():
        print("keyboard gone, stats", baousb.stats())
        while not baousb.connected():
            time.sleep(0.1)
        print("keyboard back")
    if time.monotonic() - shown > 5:
        shown = time.monotonic()
        print("stats", baousb.stats())
    time.sleep(0.02)
