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
    nic = ("-netdev", "user,id=eth", "-device", "virtio-net-device,netdev=eth")
    with desktop(*drive(disk), *nic) as ui:
        frame(ui)
        ui.type("clear\n")
        settle(ui)
        for piece in ["write main.c ", "int main()", "{return 6"]:
            ui.type(piece)
            settle(ui)
        ui.type("*7;}\n")
        ui.expect("Saved")
        frame(ui)
        ui.type("c4 main.c\n")
        ui.expect("exit(42) cycle =")
        frame(ui)
        ui.type("ping 10.0.2.2\n")
        ui.expect("reply from 10.0.2.2")
        frame(ui)
        ui.click(337, 24)
        frame(ui)
        ui.click(696, 275)
        frame(ui)
        ui.press("end")
        for _ in range(2):
            ui.press("left")
        ui.press("backspace")
        ui.type("8")
        ui.press("s", ctrl=True)
        ui.expect("Saved document /main.c")
        frame(ui)
    with desktop(*drive(disk), *nic, faults=True) as ui:
        ui.type("clear\n")
        settle(ui)
        ui.type("cat main.c\n")
        ui.expect("return 6*8;")
        ui.type("c4 main.c\n")
        ui.expect("exit(48) cycle =")
        frame(ui)
        ui.type("ping 10.0.2.2\n")
        ui.expect("reply from 10.0.2.2")
        ui.type("run spin 2\n")
        ui.expect("spawned pid 6")
        ui.click(846, 495)
        ui.expect("sched: switched to v2")
        frame(ui)
        ui.click(169, 22)
        settle(ui)
        ui.type("ps\n")
        ui.expect("STATE")
        ui.click(663, 455)
        ui.point(635, 350)
        frame(ui)
        ui.capture("release")
        ui.click(735, 23)
        frame(ui)
        ui.press("right")
        ui.expect("round=0x0000000000000005", "run io_bound")
        frame(ui)
        ui.press("k", ctrl=True)
        ui.expect("Window exited snake")
        frame(ui)
        ui.click(735, 23)
        ui.expect("Window snake pid")
        frame(ui)

# Record the public release on a fresh VM, never a user-supplied IWAD.
with desktop("-drive", "file=build/game/freedoom.img,format=raw,readonly=on,if=none,id=game",
             "-device", "virtio-blk-device,drive=game", timeout=30) as ui:
    ui.click(858, 24)
    ui.expect("Game presented 48 frames")
    ui.point(926, 385)
    frame(ui)
    ui.press("esc")
    ui.expect("round=0x0000000000000003", "run io_bound")
    frame(ui)

subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-framerate", "1",
                "-i", "build/demo/%02d.png", "-filter_complex",
                "split[a][b];[a]palettegen[p];[b][p]paletteuse=dither=bayer",
                "-loop", "0", "build/summit.gif"], check=True)
print("Demo saved to build/summit.gif")
