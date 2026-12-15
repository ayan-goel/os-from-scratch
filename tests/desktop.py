"""Black-box desktop input over QMP with serial acknowledgments."""
import json
import socket
import tempfile
from contextlib import contextmanager
from pathlib import Path
from boot import machine


class Screen:
    def __init__(self, client, expect):
        self.stream = client.makefile("rwb", buffering=0)
        self.expect = expect
        assert "QMP" in json.loads(self.stream.readline())
        self.command("qmp_capabilities")

    def command(self, name, **params):
        self.stream.write(json.dumps(dict(execute=name, arguments=params)).encode() + b"\n")
        while True:
            msg = json.loads(self.stream.readline())
            if "event" not in msg:
                assert "return" in msg, msg
                return msg["return"]

    def input(self, *events):
        self.command("input-send-event", events=events)

    def point(self, x, y, down=None):
        self.input(*[dict(type="abs", data=dict(axis=a, value=round(v * 32767 / m)))
                     for a, v, m in (("x", x, 1023), ("y", y, 767))])
        if down is not None:
            self.input(dict(type="btn", data=dict(button="left", down=down)))

    def click(self, x, y):
        self.point(x, y, True)
        self.point(x, y, False)

    def press(self, key, ctrl=False, shift=False):
        def event(code, down):
            return dict(type="key", data=dict(down=down, key=dict(type="qcode", data=code)))
        keys = (["ctrl"] if ctrl else []) + (["shift"] if shift else []) + [key]
        self.input(*(event(k, True) for k in keys), *(event(k, False) for k in reversed(keys)))

    def type(self, line):
        for c in line:
            shifted = {"(": "9", ")": "0", "{": "bracket_left", "}": "bracket_right",
                       "*": "8", "_": "minus", ":": "semicolon"}
            plain = {" ": "spc", "\n": "ret", ".": "dot", "-": "minus",
                     ";": "semicolon", "/": "slash", "=": "equal"}
            self.press(shifted.get(c, plain.get(c, c)), shift=c in shifted)

    def pixel(self, x, y):
        path = Path("build/probe.ppm").absolute()
        self.command("screendump", filename=str(path))
        pixels = path.read_bytes().split(b"\n", 3)[3]
        i = 3 * (y * 1024 + x)
        return int.from_bytes(pixels[i:i+3], "big")

    def capture(self, name):
        path = Path("build", name + ".png").absolute()
        self.command("screendump", filename=str(path), format="png")
        return path.read_bytes()


@contextmanager
def desktop(*extra, faults=False, timeout=10):
    with tempfile.TemporaryDirectory(dir="build") as tmp, socket.socket(socket.AF_UNIX) as listener:
        path = str(Path("build", Path(tmp).name, "qmp"))
        listener.bind(path)
        listener.listen()
        listener.settimeout(5)
        with machine("-qmp", "unix:" + path, "-device", "ramfb",
                     "-global", "virtio-mmio.force-legacy=false",
                     "-device", "virtio-keyboard-device", "-device", "virtio-tablet-device",
                     *extra, cpus=2, faults=faults, timeout=timeout) as run:
            with listener.accept()[0] as client:
                client.settimeout(5)
                screen = Screen(client, run)
                try:
                    yield screen
                finally:
                    screen.stream.close()


def settle(ui):
    ui.expect("Scanout ready", b"\f")


def windows(ui):
    ui.type("ps\n")
    ui.expect("STATE")
    settle(ui)
    original = ui.capture("terminal")
    ui.point(100, 93, True)
    ui.point(250, 240, True)
    ui.point(250, 240, False)
    settle(ui)
    moved = ui.capture("moved")
    assert moved != original and ui.pixel(680, 400) == 0x151B2D
    ui.click(720, 237)
    settle(ui)
    closed = ui.capture("closed")
    assert ui.pixel(680, 400) != 0x151B2D
    ui.click(200, 20)
    settle(ui)
    assert ui.capture("opened") != closed and ui.pixel(680, 400) == 0x151B2D
    ui.type("ls\n")
    ui.expect("README")
    for pid in range(4,7):
        ui.click(720,237)
        settle(ui)
        ui.click(200,20)
        ui.expect(f"Window terminal pid {pid}")
        settle(ui)
        assert ui.pixel(680,400)==0x151B2D


if __name__ == "__main__":
    with desktop() as ui:
        windows(ui)
    print("PASS keyboard, pointer, drag, close and reopen")
