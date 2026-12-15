"""Crash a running GUI process, save from another and relaunch the first."""
from desktop import desktop, settle
from disk import drive
from tempfile import TemporaryDirectory
from pathlib import Path

with TemporaryDirectory() as tmp:
    path = Path(tmp,"apps.img")
    path.write_bytes(bytes(2<<20))
    with desktop(*drive(path),faults=True) as ui:
        ui.click(450,22)
        settle(ui)
        ui.type("before")
        settle(ui)
        ui.click(722,22)
        ui.expect("Window snake pid 4")
        settle(ui)
        ui.press("right")
        ui.press("k",ctrl=True)
        log = ui.expect("Window exited snake pid 4")
        assert log.count(b"EL0 fault")==1
        settle(ui)
        ui.capture("survived")
        ui.type(" after")
        ui.press("s",ctrl=True)
        ui.expect("Saved document notes.txt")
        ui.expect("before after","cat notes.txt")
        ui.click(722,22)
        ui.expect("Window snake pid 5")
        settle(ui)
        assert ui.pixel(471,386)==0xD4FF86
        ui.capture("restarted")
print("PASS EL0 Snake fault, live Editor, save and relaunch with a new PID")
