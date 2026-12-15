"""Preserve AArch64 carry on QEMU Wasm's 32-bit immediate comparisons."""
import re
import sys
from pathlib import Path

# The Wasm backend emits a 64-bit carry for add2_i32. For positive
# immediates, subtracting the negative operand produces the same NZCV.
# x18 is reserved by -ffixed-x18. Non-flag-setting ADD preserves NZCV.
def adjust(line):
    m = re.fullmatch(r"\s*(cmn|adds)\s+(?:(w\d+),\s*)?(w\d+),\s*#(\d+)\s*(?://.*)?", line)
    if not m or not 0 < int(m[4]) < 4096:
        return line
    op, result, reg, imm = m.groups()
    seq = f"\tmov\tw18, #-{imm}\n\tcmp\t{reg}, w18"
    if op == "adds":
        seq += f"\n\tadd\t{result}, {reg}, #{imm}"
    return seq

if __name__=="__main__":
    path = Path(sys.argv[1])
    path.write_text("\n".join(map(adjust,path.read_text().splitlines()))+"\n")
