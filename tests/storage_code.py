# Storage check for /saves and microcontroller.nvm
#
# Run it, reset the board, copy it over and run it again. The two run
# counts go up by one each time. The first run formats /saves.

import os

import baochip
import microcontroller

print("STORAGE CHECK")

if not baochip.saves_mounted():
    print("/saves has no file system, formatting it")
    baochip.format_saves()
print("/saves mounted:", baochip.saves_mounted())

path = "/saves/runs.txt"
try:
    with open(path) as f:
        runs = int(f.read())
except OSError:
    runs = 0
runs += 1
with open(path, "w") as f:
    f.write(str(runs))
print("/saves run count:", runs)

stats = os.statvfs("/saves")
print("/saves size:", stats[0] * stats[2], "bytes")
print("/saves free:", stats[0] * stats[3], "bytes")
print("/saves files:", sorted(os.listdir("/saves")))

nvm = microcontroller.nvm
print("nvm size:", len(nvm), "bytes")
if bytes(nvm[0:4]) != b"RUNS":
    nvm[0:4] = b"RUNS"
    nvm[4] = 0
nvm[4] = (nvm[4] + 1) & 0xFF
print("nvm run count:", nvm[4])

print("STORAGE CHECK DONE")
