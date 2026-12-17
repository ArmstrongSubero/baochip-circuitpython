# baobio checks. Jumper PB1 to PB4. Save as code.py.

import array, board, digitalio, baobio

BLINK = array.array("I", [0x00400293, 0x00028D13, 0x00028C13, 0x00028B13,
                          0x00000A13, 0x00000B93, 0x00000A13, 0xFF1FF06F])
DOUBLER = array.array("I", [0x929682C2, 0xF06F8896, 0x0000FFBF])
PINSET = [0x8D164289, 0x83428C16, 0x889A8A9A, 0xFFBFF06F]
TRAP = bytes([0x85, 0x42, 0x85, 0x02, 0, 0, 0, 0])


def t_doubler():
    with baobio.Core(1, DOUBLER) as c:
        c.start()
        got = []
        for v in (10, 20, 30, 0x40000001):
            c.write(0, v)
            got.append(c.read(1))
        return got == [20, 40, 60, 0x80000002] or got


def t_many():
    with baobio.Core(1, DOUBLER) as c:
        c.start()
        for v in range(1, 201):
            c.write(0, v)
            if c.read(1) != 2 * v:
                return "word %d wrong" % v
        return True


def t_pin():
    probe = digitalio.DigitalInOut(board.PB4)
    try:
        with baobio.Core(0, PINSET, pins=(board.PB1,)) as c:
            c.start()
            seen = []
            for v in (2, 0, 2, 0):
                c.write(0, v)
                c.read(1)
                seen.append(probe.value)
            return seen == [True, False, True, False] or seen
    finally:
        probe.deinit()


def t_blink():
    probe = digitalio.DigitalInOut(board.PB4)
    try:
        with baobio.Core(0, BLINK, frequency=20000, pins=(board.PB2,)) as c:
            if c.frequency < 19900 or c.frequency > 20100:
                return "frequency %d" % c.frequency
            c.start()
            ok = c.running and not c.trapped
            c.stop()
            return (ok and not c.running) or "running flags wrong"
    finally:
        probe.deinit()


def t_claim():
    with baobio.Core(0, PINSET, pins=(board.PB1,)):
        try:
            digitalio.DigitalInOut(board.PB1)
            return "PB1 was not claimed"
        except ValueError:
            pass
    d = digitalio.DigitalInOut(board.PB1)
    d.deinit()
    return True


def t_in_use():
    with baobio.Core(2, DOUBLER):
        try:
            baobio.Core(2, DOUBLER)
            return "second Core on core 2 was allowed"
        except ValueError:
            return True


def t_trap():
    with baobio.Core(3, TRAP) as c:
        c.start()
        for _ in range(100):
            if c.trapped:
                break
        return (c.trapped and c.pc == 4) or "trapped %r pc %d" % (c.trapped, c.pc)


def t_together():
    with baobio.Core(1, DOUBLER) as a, baobio.Core(2, [0x0000006F]) as b:
        baobio.start(a, b)
        both = a.running and b.running
        a.write(0, 7)
        ok = a.read(1) == 14
        b.start()
        return (both and ok and b.running and not a.running) or "start rules wrong"


def t_args():
    bad = 0
    for make in (lambda: baobio.Core(4, DOUBLER),
                 lambda: baobio.Core(0, b"\x01\x02\x03"),
                 lambda: baobio.Core(0, DOUBLER, frequency=100),
                 lambda: baobio.Core(0, DOUBLER, pins=(board.PB1, board.PB1))):
        try:
            make()
        except ValueError:
            bad += 1
    return bad == 4 or "only %d of 4 refused" % bad


def t_deinit():
    c = baobio.Core(1, DOUBLER)
    c.deinit()
    try:
        c.start()
        return "start after deinit was allowed"
    except ValueError:
        return True


TESTS = [("doubler through the FIFOs", t_doubler), ("200 words", t_many),
         ("pin follows the FIFO", t_pin), ("blink frequency and flags", t_blink),
         ("pin claim and release", t_claim), ("core in use", t_in_use),
         ("trap and pc", t_trap), ("start together", t_together),
         ("bad arguments", t_args), ("deinit", t_deinit)]

failed = 0
for name, fn in TESTS:
    try:
        got = fn()
    except Exception as e:
        got = "error " + repr(e)
    if got is not True:
        failed += 1
        print("FAIL", name, got)
print("baobio: %d of %d passed" % (len(TESTS) - failed, len(TESTS)))
print("BIO_DONE")
