# Browser demo

Run `make web` from the repository root. This builds the native ARM64
guest and the public Freedoom disk, checks the pinned QEMU Wasm files
and creates a self-contained static site in `build/site/`. The build
never reads a user's notes or custom WAD. The only game archive allowed
here is the verified public release.

For a local test, run `python3 web/serve.py` and open
[localhost:8126](http://localhost:8126/). Desktop Chrome, a physical
keyboard and a 64-bit machine with room for the emulator's 2.3 GiB
shared virtual memory are recommended. The browser profile runs one
virtual CPU without a guest network or audio. Fullscreen and Restart
are in the top bar. Select Console to see the real PL011 log.

## Mac video

`mac-demo.mp4` is a native `make run` session on an Apple M3 Pro with HVF and
two CPUs. QEMU exported its own display at 30 frames per second, so no other
part of the Mac screen is in the recording. The caption strip was added later.

## Deployment

[The deployed demo](https://ayan-goel.github.io/os-from-scratch/) runs on GitHub Pages
from the root of the `gh-pages` branch. It uses the verified public
Freedoom release. The hosted build splits the compressed volume into
three parts to fit the upload limit. Run `make pages` for the exact
layout in `build/pages/`. The local build serves the same bytes in one file.

Upload the **contents** of `build/site/` to a dedicated HTTPS origin or
subdirectory. Keep the JS files together and serve JavaScript as a module
with MIME type `text/javascript` or `application/javascript`. The .gz files
are opaque data. No application server or credentials are required.
When possible, return these headers on all responses.

```text
Cross-Origin-Opener-Policy: same-origin
Cross-Origin-Embedder-Policy: require-corp
```

The included `_headers` file handles static hosts that support it. On
GitHub Pages, `isolate.js` installs a service worker limited to the
project directory and reloads once to add the headers. Open the site
directly instead of embedding it in an unisolated frame.

For GitHub Pages with a prepared `gh-pages` branch, open Settings →
Pages in the repository, choose Deploy from a branch, select
`gh-pages` and `/ (root)`, and save. Open the URL GitHub reports when
the Pages deployment completes. To publish the first build yourself
from a checkout with permission to create the branch:

```sh
make web
git -C build/site init -b gh-pages
git -C build/site add .
git -C build/site commit -m "Deploy browser demo"
git -C build/site push https://github.com/ayan-goel/os-from-scratch.git HEAD:gh-pages
```

Use a fresh directory for subsequent builds and apply them on top of
the existing branch. A normal push protects intervening changes.

## How it works

[The packager](package.py) strips debug sections from the upstream
AArch64 emulator, exports Emscripten's in-memory filesystem, and records
the ELF entry signature and symbol offsets for scanout and the input ring.
The browser runs the ARM kernel and separate user ELFs in QEMU. The
host reads pixels from the guest framebuffer. Keyboard and tablet
events enter a bounded single-producer ring when virtio input devices
are absent. Both paths share the kernel's keyboard decoder, pointer
handling and window server. Application state lives inside the VM.

The page writes only its own 2 MiB data volume to IndexedDB. Wait for
Saved locally before closing the tab. Multiple tabs do not coordinate
writes. Browser storage may be cleared or evicted. No network emulation,
remote backend or host folder access is needed.

## Browser smoke test

Open the served URL in a fresh browser. Check Running, then type
`ps` in Terminal and inspect the two EL0 client PIDs. Click Editor,
enter a note, press Control-S, wait for Saved locally and click Restart.
Open the note in Files and check the text. Click Freedoom, wait for
the first level, hold Right, release it, then press Esc. Confirm the
menu opens over the changed view. Close the game and check that `ps`
still works. This is an experimental Wasm JIT. Expect slower animation
than native QEMU. See [the component notices](credits.html).
