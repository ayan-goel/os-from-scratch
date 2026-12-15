from desktop import desktop, settle


if __name__ == "__main__":
    with desktop() as ui:
        settle(ui)
        ui.capture("welcome")
        ui.type("run spin 2\n")
        ui.expect("spawned pid 4")
        ui.click(823, 495)
        ui.expect("sched: switched to v2")
        settle(ui)
        assert ui.pixel(817, 496) == 0x0C6353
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
        for i, name in enumerate(("round-robin", "mlfq", "v1", "v2", "bandit")):
            ui.click(580 + 86*i, 495)
            ui.expect("sched: switched to " + name)
            settle(ui)
        ui.expect("killed pid 3", "kill 3")
        ui.expect("killed pid 4", "kill 4")
    print("PASS live task manager switch and keyboard focus")
