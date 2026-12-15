import tempfile
from pathlib import Path
from desktop import desktop, settle
from disk import drive


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp, "disk.img")
        path.write_bytes(bytes(2 << 20))
        with desktop(*drive(path)) as ui:
            ui.click(447, 21)
            settle(ui)
            ui.type("hello arm")
            ui.press("left")
            ui.press("backspace")
            ui.type("r")
            ui.press("s", ctrl=True)
            ui.expect("Saved document notes.txt")
            ui.expect("hello arm", "cat notes.txt")
            ui.capture("editor")
        with desktop(*drive(path)) as ui:
            ui.click(335, 24)
            settle(ui)
            ui.capture("files")
            ui.click(690, 275)
            settle(ui)
            ui.type("64")
            settle(ui)
            ui.click(705, 280)
            ui.expect("Saved document notes.txt")
            ui.expect("hello arm64", "cat notes.txt")
            ui.expect("Saved", "write notes.txt newer")
            ui.press("s", ctrl=True)
            settle(ui)
            ui.expect("newer", "cat notes.txt")
    print("PASS editor, Ctrl+S, Files after reboot and shell readback")
