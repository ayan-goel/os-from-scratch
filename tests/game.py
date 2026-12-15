from boot import machine
DISK=("-drive","file=build/game/freedoom.img,format=raw,readonly=on,if=none,id=game",
      "-device","virtio-blk-device,drive=game")
with machine(*DISK,cpus=2,faults=True) as run:
    for _ in range(2):
        run("PASS Freedoom volume and arena","run wadtest")
        run("Process fault in wadtest")
    run("hello from pid","run hello")
print("PASS immutable game mapping and heap reset")

from desktop import desktop,settle
from pathlib import Path


def region(ui):
    path = Path("build/view.ppm").absolute()
    ui.command("screendump",filename=str(path))
    rgb = path.read_bytes().split(b"\n",3)[3]
    return b"".join(rgb[(y*1024+220)*3:(y*1024+810)*3] for y in range(190,390,4))


def hold(ui, key, down):
    ui.input(dict(type="key",data=dict(down=down,key=dict(type="qcode",data=key))))


with desktop(*DISK,timeout=30) as ui:
    ui.click(850,23)
    ui.expect("Window doom pid 3")
    ui.expect("Game: Freedoom: Phase 1")
    ui.expect("Game presented 48 frames")
    settle(ui)
    ui.capture("freedoom")
    initial=region(ui)
    assert len(set(initial))>24
    hold(ui,"right",True)
    ui.expect("round=0x0000000000000004","run io_bound")
    hold(ui,"right",False)
    settle(ui)
    ui.capture("turn")
    turned=region(ui)
    assert sum(a!=b for a,b in zip(initial,turned))>len(initial)//3
    ui.expect("round=0x0000000000000008")
    stopped=region(ui)
    ui.expect("round=0x000000000000000c")
    assert sum(a!=b for a,b in zip(stopped,region(ui)))<len(initial)//4
    ui.press("esc")
    ui.expect("round=0x000000000000000f")
    settle(ui)
    ui.capture("menu")
    assert region(ui)!=stopped
    ui.click(812,144)
    settle(ui)
    ui.click(185,23)
    settle(ui)
    ui.type("ps\n")
    ui.expect("STATE")
    ui.type("run hello\n")
    ui.expect("hello from pid")
print("PASS actual level, turn, key release, menu and desktop after close")
