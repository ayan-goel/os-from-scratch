"""Record guest frames from a scripted demo. The user's disk stays offline."""
import subprocess
import tempfile
from pathlib import Path
from desktop import desktop, settle
from disk import drive


def frame(ui):
    settle(ui)
    ui.capture(f"demo/{len(list(folder.glob('*.png'))):02}")


folder = Path("build/demo")
folder.mkdir(exist_ok=True)
for old in folder.glob("[0-9][0-9].png"):
    old.unlink()
with tempfile.TemporaryDirectory() as tmp:
    disk = Path(tmp, "demo.img")
    disk.write_bytes(bytes(2 << 20))
    with desktop(*drive(disk)) as ui:
        frame(ui)
        ui.type("run spin 2\n")
        ui.expect("spawned pid 4")
        frame(ui)
        ui.click(849, 496)
        ui.expect("sched: switched to v2")
        frame(ui)
        ui.click(190, 24)
        settle(ui)
        ui.type("ps\n")
        ui.expect("STATE")
        ui.point(629, 328)
        frame(ui)
        ui.click(450, 24)
        frame(ui)
        for part in ["hello from ", "summit.\n", "two processes ", "are running."]:
            ui.type(part)
            settle(ui)
        ui.click(701, 278)
        ui.expect("Saved document notes.txt")
        frame(ui)
        ui.click(753, 235)
        ui.click(340, 24)
        frame(ui)
    with desktop(*drive(disk)) as ui:
        ui.type("cat notes.txt\n")
        ui.expect("hello from summit.")
        frame(ui)
        ui.click(735, 23)
        frame(ui)
        ui.press("right")
        ui.expect("round=0x0000000000000005", "run io_bound")
        frame(ui)
        ui.press("down")
        ui.expect("round=0x000000000000000a")
        frame(ui)
        ui.press("spc")
        frame(ui)

subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-framerate", "1",
                "-i", "build/demo/%02d.png", "-filter_complex",
                "split[a][b];[a]palettegen[p];[b][p]paletteuse=dither=bayer",
                "-loop", "0", "build/summit.gif"], check=True)
print("Demo saved to build/summit.gif")
