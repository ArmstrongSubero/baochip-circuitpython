# Dabao console with a VGA screen and a USB keyboard
#
# VGA on the usual pins and the keyboard on PB11 (D+) and PB12 (D-).

import board
import displayio
import framebufferio
import supervisor

import baovga

displayio.release_displays()
fb = baovga.Framebuffer(640, 480, usb_keyboard=(board.PB11, board.PB12))
display = framebufferio.FramebufferDisplay(fb)
supervisor.runtime.display = display

print("Dabao console")
print("VGA 640x480, USB keyboard on PB11 and PB12")
