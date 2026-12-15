# Freedoom on Summit

The stock game volume contains **Freedoom Phase 1** from the
[official v0.13.0 release](https://github.com/freedoom/freedoom/releases/tag/v0.13.0).
The project provides the levels, textures and sprites under the
[Freedoom license](FREEDOOM-LICENSE). No commercial IWAD is included.

[prepare.py](prepare.py) verifies the archive against the published SHA-256
and checks every lump range before writing a dedicated read-only disk.
`make run` looks for `game-data/doom1.wad`, then `game-data/doom.wad`,
then uses the public release. The first two paths are intended for the
user's own compatible IWADs. Maximum size is 32 MiB. Only the Freedoom
release has been played in this test environment. Tests and web builds
use `make free-volume` so they cannot publish local files.

The [EL0 adapter](guest.c) builds the GPL-2.0
[DoomGeneric engine](https://github.com/ozkl/doomgeneric/tree/e257a09527062bfb986b6e5e0780839b6cbd5b71)
from pinned C sources. It links Ubuntu's
[Picolibc 1.8.6-2](https://launchpad.net/ubuntu/+source/picolibc/1.8.6-2)
for stdio, math and allocation. The build keeps the upstream notices
in `build/game/src/LICENSE` and
`build/game/pico/usr/share/doc/picolibc-aarch64-linux-gnu/copyright`.
The downloaded archives are cached in `~/.cache/summit-game` by digest.

One process at a time gets a read-only WAD mapping and an independent,
zeroed 32 MiB writable arena. Neither mapping is executable. The kernel
saves the floating-point, vector and TLS context on each trap.
The client submits 320 × 200 pixels and the compositor doubles both axes.
Focus changes release held keys. The filesystem adapter is read-only.
The upstream menu includes save and load entries, which require writable
storage and are unsupported here. Audio is disabled.

Run `make test` for the volume checks, protected mapping checks, real
level, keyboard hold and release, [menu](../docs/freedoom-menu.png) and
return to Terminal. A Linux build requires curl, tar, ar and zstd in
addition to Summit's toolchain. Homebrew zstd and the Command Line Tools
provide the extra tools on macOS.
