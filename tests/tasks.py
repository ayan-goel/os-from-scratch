from desktop import desktop, settle


if __name__ == "__main__":
    with desktop() as ui:
        settle(ui)
        ui.capture("welcome")
        ui.type("run spin 2\n")
        ui.expect("spawned pid 2")
        ui.click(823, 495)
        ui.expect("sched: switched to v2")
        settle(ui)
        assert ui.pixel(817, 496) == 0x4C4BD1
        ui.type("ps\n")
        settle(ui)
        ui.click(171, 20)
        settle(ui)
        ui.type("ps\n")
        ui.expect("spin")
        ui.click(730, 455)
        ui.point(645, 340)
        settle(ui)
        ui.capture("desktop")
        ui.expect("killed pid 1", "kill 1")
        ui.expect("killed pid 2", "kill 2")
    print("PASS live task manager switch and keyboard focus")
