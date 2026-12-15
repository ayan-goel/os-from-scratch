from boot import machine
DISK=("-drive","file=build/game/freedoom.img,format=raw,readonly=on,if=none,id=game",
      "-device","virtio-blk-device,drive=game")
with machine(*DISK,cpus=2,faults=True) as run:
    for _ in range(2):
        run("PASS Freedoom volume and arena","run wadtest")
        run("Process fault in wadtest")
    run("hello from pid","run hello")
print("PASS immutable game mapping and heap reset")
