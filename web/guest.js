import boot from "./out.js";

const files = ["kernel", "system", "freedoom"];
const diskSize = 2 * 1024 * 1024;


async function unpack(name, files = [name + ".gz"]) {
  const payload = await Promise.all(files.map(async path => {
    const response = await fetch(path);
    if (!response.ok) throw Error("Could not load " + name + ". Check your connection and retry.");
    return response.arrayBuffer();
  }));
  const bytes = new Uint8Array(await new Blob(payload).arrayBuffer());
  if (bytes[0] !== 31 || bytes[1] !== 139) return bytes;
  const stream = new Blob([bytes]).stream().pipeThrough(new DecompressionStream("gzip"));
  return new Uint8Array(await new Response(stream).arrayBuffer());
}

function storage() {
  return new Promise((resolve, reject) => {
    const request = indexedDB.open("summit-guest-v1", 1);
    request.onupgradeneeded = () => request.result.createObjectStore("volumes");
    request.onsuccess = () => resolve(request.result);
    request.onerror = () => reject(request.error);
  });
}

function transaction(db, bytes) {
  return new Promise((resolve, reject) => {
    const tx = db.transaction("volumes", bytes ? "readwrite" : "readonly");
    const store = tx.objectStore("volumes");
    const request = bytes ? store.put(bytes, "notes") : store.get("notes");
    tx.oncomplete = () => resolve(request.result);
    tx.onabort = () => reject(tx.error);
  });
}

function locate(memory, layout) {
  // QEMU allocates guest RAM at a different address each boot. Match the
  // loaded kernel entry and the display address published by the running
  // guest to distinguish mapped RAM from the original ELF in MEMFS.
  for (let i=0; i<memory.length; i+=1024) {
    if (memory[i] !== layout.entry[0]) continue;
    const pixel = i + layout.offset/4;
    if (memory[i+layout.display/4] === layout.address && layout.entry.every((v,k) => memory[i+k] === v))
      return pixel;
  }
  return 0;
}

export async function launch(canvas, status, disk, serial, fail) {
  const db = await storage().catch(() => null);
  const saved = db && await transaction(db);
  if (saved && saved.length !== diskSize) throw Error("Local volume has an unexpected size");
  const notes = saved || new Uint8Array(diskSize);
  const layout = await fetch("layout.json").then(r => r.json());
  const [binary, ...images] = await Promise.all([
    unpack("emulator"), ...files.map(name => unpack(name, name === "freedoom" ? layout.parts : undefined))
  ]);
  status("Booting ARM64");

  const config = {
    mainScriptUrlOrBlob: new URL("./out.js", import.meta.url).href,
    wasmBinary: binary,
    arguments: [
      "-M","virt,gic-version=3","-cpu","cortex-a57","-m","256M","-smp","1",
      "-nic","none","-display","none","-serial","file:/uart","-monitor","none",
      "-kernel","/kernel","-global","virtio-mmio.force-legacy=false",
      "-device","ramfb",
      ...["system","notes","freedoom"].flatMap(name => [
        "-drive","file=/"+name+",format=raw,if=none,id="+name+(name==="notes"?"":",readonly=on"),
        "-device","virtio-blk-device,drive="+name
      ]),"-accel","tcg,tb-size=500"
    ],
    pty: {
      onSignal: () => ({dispose(){}}), read: () => [], readable:false, writable:true,
      write: bytes => console.info(String.fromCharCode(...bytes)),
      ioctl: () => ({iflag:0,oflag:0,cflag:0,lflag:0,cc:Array(32).fill(0)})
    },
    preRun: [m => {
      images.forEach((bytes,i) => m.FS_createDataFile("/",files[i],bytes,true,false,true));
      m.FS_createDataFile("/","notes",notes,true,true,true);
    }],
    onRuntimeInitialized() {
      config.TTY.stream_ops.poll = () => 4;
    },
    onAbort() { fail("QEMU stopped. Try restarting in a 64-bit desktop browser."); }
  };
  const instance = await boot(config);
  const fs = instance.summitFS;
  const ctx = canvas.getContext("2d", {alpha:false});
  const frame = ctx.createImageData(1024,768);
  const dest = new Uint32Array(frame.data.buffer);
  let offset = 0, last = 0, shown = 0;
  function paint(now) {
    requestAnimationFrame(paint);
    if (now-last < 40 || !offset) return;
    last = now;
    const src = instance.HEAPU32;
    const seq = offset + (layout.display-layout.offset)/4 + 1;
    const frameId = Atomics.load(src,seq);
    if (frameId === shown || (frameId & 1)) return;
    for (let i=0;i<dest.length;i++) {
      const c=src[offset+i];
      dest[i] = 0xff000000 | ((c&255)<<16) | (c&0xff00) | ((c>>16)&255);
    }
    if (Atomics.load(src,seq) !== frameId) return;
    shown = frameId;
    ctx.putImageData(frame,0,0);
  }
  let stamp = fs.stat("/notes").mtime.getTime();
  disk(db ? "Local disk" : "Temporary disk");
  async function sync() {
    if (!db) return;
    const mtime = fs.stat("/notes").mtime.getTime();
    if (mtime === stamp) return;
    const bytes = fs.readFile("/notes");
    await transaction(db, bytes);
    stamp = mtime;
    disk("Saved locally");
  }
  const start = performance.now();
  const ready = await new Promise((resolve,reject) => {
    const monitor = setInterval(() => {
      let log;
      try { log = fs.readFile("/uart", {encoding:"utf8"}); } catch { log = ""; }
      serial(log);
      if (!offset && log.includes("Shell ready.")) {
        offset = locate(instance.HEAPU32, layout);
        if (offset) {
          paint(performance.now());
          // Publish through the guest input ring. QEMU's monitor stdio can
          // stall under sustained rendering and is unnecessary for this VM.
          const words = instance.HEAPU32;
          const ring = offset + layout.input / 4;
          function input(type,a,b,c=0) {
            const head=Atomics.load(words,ring);
            const tail=Atomics.load(words,ring+1);
            if (((head-tail)>>>0)>=256) return;
            words.set([type,a,b,c],ring+2+(head&255)*4);
            Atomics.store(words,ring,head+1);
          }
          resolve({input,sync});
        }
      }
      if (log.includes("PANIC") || (!offset && performance.now()-start>60000)) {
        clearInterval(monitor);
        const reason = log.includes("PANIC") ? "Kernel stopped" : "Boot timed out";
        fail(reason + ". Open Console for the kernel log.");
        reject(Error(reason));
      }
      sync().catch(() => disk("Save failed"));
    }, 400);
  });
  return ready;
}
