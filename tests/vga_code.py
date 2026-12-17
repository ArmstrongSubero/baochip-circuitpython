# ---------------------------------------------------------------
# File:    code.py
# Author:  Armstrong Subero
# Board:   Dabao (Baochip-1x), CircuitPython
# Purpose: Put the REPL on a VGA monitor with a PS/2 keyboard
# ---------------------------------------------------------------

import displayio
import framebufferio
import supervisor
import baovga

displayio.release_displays()

fb = baovga.Framebuffer(640, 480)
display = framebufferio.FramebufferDisplay(fb)
supervisor.runtime.display = display

print("VGA_UP", fb.width, fb.height)
