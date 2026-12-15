# c4 for Summit

Robert Swierczek's [C in four functions](https://github.com/rswier/c4/tree/2feb8c0a142b2e513be69442c24af82dbaf41a25)
is a small compiler and stack machine, distributed here with its upstream
[GPL version 2 license](LICENSE). The Summit port uses string.h for memory
functions and preserves the startup ABI by using signed for main and argc
outside c4's word-size macro. Whitespace at line endings was normalized.
The application links against the guest libc via arm/build.mk.

Run `c4 main.c` inside Terminal. The compiler reads a file, generates
bytecode in its own EL0 address space and interprets it immediately.
The printed cycle count counts bytecode operations. It is unrelated to
scheduler PMU measurements. Use trusted inputs. This educational compiler
has fixed pools and limited syntax and error checking.
