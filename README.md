# CircuitPython for the Dabao

Armstrong Subero

A CircuitPython port for the Dabao board and its Baochip 1x. The REPL runs on the board's own USB port, CIRCUITPY shows up as a USB drive, and the header pins work through the usual digitalio, busio, pwmio and analogio modules. 

SHA, HMAC and AES run on the chip's crypto hardware, and the BIO cores can be programmed in Python straight from code.py.

This folder is ports/baochip of a CircuitPython tree, and nothing outside it is changed. It is built on CircuitPython 11.0.0 and is in beta.



Use the installer from the readme for a quick install on Dabao board and the port works best with Rovari Circuit Studio which has been tailored to take advantage of the feaures of the Dabao:

[RV Systems Studio - The Complete RISC-V IDE](https://rvembedded.com/products/rovari-studio/)



In order to help people new to Dabao with CircuitPython, there is a free to read online book CircuitPYthon labs, which was also written against Dabao, Rovari Studio and CircuitPython 11: 

[CircuitPython Labs](https://rvembedded.com/products/circuitpython-labs/)



If you prefer an offline copy or you want to support my work, pick up a copy of the expanded edition which includes several bonus items and is the recommended guide if you're new to CircuitPython on the Dabao: 

[CircuitPython Labs (Expanded Edition) - Payhip](https://payhip.com/b/MIPcG)



## What works

* digitalio on every header pin, with pull ups only since the chip has no pull downs
* busio.I2C on SCL PB11 and SDA PB12, from 1 kHz to 1 MHz
* busio.SPI on SCK PC0, MOSI PC1 and MISO PC2, 8 bit, with any GPIO as chip select
* busio.UART on TX PB14 and RX PB13, 8N1
* pwmio on PB1, PB2, PB3 and PC0 to PC3, where pins in the same group share a frequency
* analogio on PC9 (board.A0), 10 bit, good from about 0.3 V to 1.0 V
* hashlib with SHA256 and SHA512, and aesio with ECB, CBC and CTR, on the crypto engines
* baosec with hmac_sha256, hmac_sha512 and a constant time compare
* os.urandom from the true random number generator
* biorun and baobio for the BIO cores
* baovga for a VGA monitor and a PS/2 keyboard, with displayio, framebufferio and terminalio
* baousb for a USB keyboard on a BIO core
* microcontroller.nvm and a /saves drive in RRAM
* ulab, bitmaptools, jpegio, qrio, bitops and msgpack

Also built in are microcontroller, storage, supervisor, usb_cdc, time, random, math, struct, json, re, binascii, collections, array, io, errno, zlib and traceback, with asyncio, adafruit_ticks, adafruit_register, adafruit_bus_device, simpleio and adafruit_motor frozen in.

PC13 (PROG) is kept away from programs, since it shorts the USB data lines when it is low.

## Saving files

The Baochip's RRAM is rated for about 10,000 writes, so CIRCUITPY lives in RAM. Copying a file to the drive costs nothing, but it is gone after a reset unless you save it to the chip.

```python
import baochip

baochip.pending()
baochip.save()
```

pending gives the number of pages that differ from the saved copy, and save writes only those pages. If a save is cut short by a reset or a power loss, the files that were being changed can be left part written, while the rest are untouched.

The spare RRAM above the saved drive is open to programs as microcontroller.nvm and as a /saves drive that code can read and write. The PC does not see /saves.

## The BIO cores from Python

The functions for the cores are written in Python in code.py and started with biorun.run. The firmware compiles each one for its core on the board the first time it runs, so code.py is the only file on the drive.

```python
import time
import biorun


def blink(pin):
    while True:
        toggle(pin)
        pause(500)


biorun.run(blink, 0, 2)

while True:
    time.sleep(1)
```

The cores stop when code.py ends, so the main program keeps running for as long as they should. examples/bio has a serial port, SPI, I2C, 1-Wire, WS2812 LEDs, NEC infrared, a quadrature encoder, a servo, I2S, CAN, a PS/2 keyboard and a VGA picture, each as one code.py. Every keyword and rule is in the biorun repository, github.com/ArmstrongSubero/biorun, which also has the C path for the Dabao SDK.

baobio is the module underneath. It loads a program into a core, starts and stops the cores, passes words through the four FIFOs and sets aside memory the cores can reach. The BIO clock is set to 700 MHz the first time a core is used, so a program that never uses the BIO never touches it.

## VGA monitor and PS/2 keyboard

baovga puts the REPL on a VGA monitor and takes typing from a PS/2 keyboard. It uses all four BIO cores, three for the 640x480 picture at 60 Hz and one for the keyboard.

```python
import displayio
import framebufferio
import supervisor
import baovga

displayio.release_displays()

fb = baovga.Framebuffer(640, 480)
display = framebufferio.FramebufferDisplay(fb)
supervisor.runtime.display = display
```

After that the console is on the monitor and the keyboard types into the REPL. The last line is what puts the console there, since from CircuitPython 11 a display only shows the console and stays up after the program ends when it is supervisor.runtime.display.

The pins are:

* HSYNC on PB4 and VSYNC on PB5
* Red on PC12 and PC11, green on PC10 and PC9, blue on PC8 and PC7, high bit first
* At 8 bit colour, the lowest red bit on PC3 and the lowest green bit on PC2
* Keyboard clock on PB2 and data on PB3, through a BSS138 type level converter, since the keyboard runs at 5 V

Framebuffer takes 640x480 or 320x240, where 320x240 is doubled up to 640x480 on the monitor. keyboard=False leaves core 3, PB2 and PB3 free. color_depth=6 gives 64 colours on six pins and color_depth=8 gives 256, but takes PC2 and PC3 as well, so SPI is not free while the display is up.

Things to know:

* Colours are rounded down to the nearest one the pins can show.
* At 6 bit the picture takes 304 KB of RAM, plus 300 KB more at 640x480 or 75 KB at 320x240. At 8 bit the first figure is 604 KB.
* With the PS/2 keyboard on, baovga takes all four cores. With keyboard=False it takes three, and baousb can have the fourth. biorun and baobio cannot run while the display is up.
* The keyboard layout is US, and Shift, Caps Lock, Ctrl, Esc, the arrows, Home, End and Delete work.

Build with BAOCHIP_VGA=0 to leave out baovga and displayio.

## USB keyboard

baousb reads a low speed USB keyboard on one BIO core, with D+ on PB11 and D minus on PB12, a 10 k resistor from each line to ground, and 5 V and ground to the socket.

```python
import board
import baousb

kbd = baousb.Keyboard(board.PB11, board.PB12)
```

## Security

```python
import hashlib
import aesio
import baosec

digest = hashlib.new("sha256", b"hello").digest()
mac = baosec.hmac_sha256(b"key", b"message")

out = bytearray(16)
aesio.AES(bytes(16), aesio.MODE_ECB).encrypt_into(b"sixteen byte msg", out)
```

hashlib and aesio are the standard CircuitPython modules, so code written for other boards runs unchanged. None of this is hardened against side channels.

## Building

You need riscv-none-elf-gcc 15.2.0 from xPack on the PATH, GNU Make, a host C compiler, Python 3 with huffman, semver and pure25519 installed, and the Dabao SDK from github.com/ArmstrongSubero/Dabao-SDK.

Get CircuitPython 11.0.0 and the submodules the port uses.

```
git clone https://github.com/adafruit/circuitpython.git
cd circuitpython
git checkout 11.0.0
git submodule update --init --depth 1 lib/tinyusb lib/tlsf lib/micropython-lib lib/quirc extmod/ulab frozen/Adafruit_CircuitPython_asyncio frozen/Adafruit_CircuitPython_Ticks frozen/Adafruit_CircuitPython_Register frozen/Adafruit_CircuitPython_SimpleIO frozen/Adafruit_CircuitPython_Motor frozen/Adafruit_CircuitPython_BusDevice tools/bitmap_font tools/Tecate-bitmap-fonts
```

Put this folder at ports/baochip, then build.

```
make -C mpy-cross
cd ports/baochip
make BOARD=dabao DABAO_SDK=/path/to/Dabao-SDK
```

The firmware is build-dabao/firmware.uf2, already signed. If a build stops part way, delete build-dabao before trying again.

Build options:

* BAOCHIP_UART_CONSOLE=1 adds a REPL on UART2 at 115200 for bring up
* BAOCHIP_BIO=0 leaves out the BIO modules
* BAOCHIP_VGA=0 leaves out baovga and displayio

## Flashing

From the SDK folder:

```
python tools\serial_flash.py COM27 firmware.uf2
```

The REPL then appears on the board's USB serial port.

## Testing

tests/full_test_code.py runs 200 checks over the pins, the software modules and the crypto. It needs four jumpers and nothing else:

* PB1 to PB4 for digitalio and pwmio
* PB14 to PB13 for busio.UART
* PC1 to PC2 for busio.SPI
* PC8 to PC9 for analogio

Leave PB11 and PB12 empty, copy the file to CIRCUITPY as code.py, and it prints a result for each section and RESULT: PASS at the end.

On a Dabao board the full test gave 200 of 200 on CircuitPython 11.0.0, the BIO serial example gave 28 of 28, and VGA at 6 and 8 bit colour, the PS/2 keyboard, the added modules and the storage all ran.

## Limits

* One I2C, one SPI and one UART, on the pins above.
* time.sleep is a busy wait.
* No AnalogOut, neopixel_write, rtc or usb_hid.
* The PS/2 keyboard can still lose a key now and then.
* If the firmware crashes it prints a trap report on PB14 at 115200 and halts.

## Credits

USB runs on CircuitPython's TinyUSB with the Corigine UDC driver by Andrew Leech and the MicroPython contributors (usb/corigine). 

The interrupt dispatch in peripherals/irq.c is adapted from the same MicroPython port, and usb/msc_device_nostall.c is TinyUSB's mass storage class with the endpoint stalls removed. 

The BIO and the Baochip 1x are bunnie Huang's designs.

## License

MIT for most files and Apache 2.0 for the BIO files (baobio, biocomp and biorun). See the header of each file.
