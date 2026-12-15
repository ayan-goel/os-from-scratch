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

    def press(self, key, ctrl=False):
        def event(code, down):
            return dict(type="key", data=dict(down=down, key=dict(type="qcode", data=code)))
        keys = ["ctrl", key] if ctrl else [key]
        self.input(*(event(k, True) for k in keys), *(event(k, False) for k in reversed(keys)))

    def type(self, line):
        for c in line:
            self.press({" ": "spc", "\n": "ret", ".": "dot", "-": "minus"}.get(c, c))

    def capture(self, name):
        path = Path("build", name + ".png").absolute()
        self.command("screendump", filename=str(path), format="png")
        return path.read_bytes()


@contextmanager
def desktop(*extra):
    with tempfile.TemporaryDirectory() as tmp, socket.socket(socket.AF_UNIX) as listener:
        path = tmp + "/qmp"
        listener.bind(path)
        listener.listen()
        listener.settimeout(5)
        with machine("-qmp", "unix:" + path, "-device", "ramfb",
                     "-global", "virtio-mmio.force-legacy=false",
                     "-device", "virtio-keyboard-device", "-device", "virtio-tablet-device",
                     *extra) as run:
            with listener.accept()[0] as client:
                client.settimeout(5)
                screen = Screen(client, run)
                try:
                    yield screen
                finally:
                    screen.stream.close()


if __name__ == "__main__":
    with desktop() as ui:
        ui.click(200, 200)
        ui.expect("pointer")
        ui.type("ps\n")
        ui.expect("STATE")
        ui.capture("display")
