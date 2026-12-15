from desktop import desktop, settle


def head(ui, col, row):
    return ui.pixel(303+18+col*16+6, 161+40+51+row*16+6) == 0xFFD16A


if __name__ == "__main__":
    with desktop() as ui:
        ui.click(730, 24)
        settle(ui)
        assert head(ui, 9, 8)
        ui.press("up")
        # A real timer advances Snake while a sleeping EL0 job runs.
        ui.expect("round=0x0000000000000003", "run io_bound")
        ui.press("spc")
        settle(ui)
        assert any(head(ui, 9, r) for r in range(8))
        ui.capture("snake")
        ui.press("r")
        settle(ui)
        assert head(ui, 9, 8)
    print("PASS Snake movement, pause and reset during user workload")
