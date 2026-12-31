const $ = id => document.getElementById(id);
const canvas = document.querySelector("canvas");
const dialog = document.querySelector("dialog");
let vm;
let failed = false;

function status(text) {
  $("state").textContent = text;
  $("detail").textContent = text;
}

function fail(error, unsupported = false) {
  failed = true;
  document.body.className = "failed";
  $("cover").hidden = false;
  $("state").textContent = "Stopped";
  $("phase").textContent = unsupported ? "Browser requirements" : "Virtual machine";
  $("heading").textContent = unsupported ? "This browser can’t run the demo" : "The system couldn’t start";
  $("detail").textContent = error.message || String(error);
  document.querySelector("progress").hidden = true;
  $("retry").hidden = unsupported;
  canvas.tabIndex = -1;
}

function help(show) {
  $("dialog-name").textContent = show ? "Controls" : "Serial console";
  $("how").hidden = !show;
  $("uart").hidden = show;
  dialog.showModal();
  if (!show) $("uart").scrollTop = $("uart").scrollHeight;
}

$("guide").onclick = () => help(true);
$("watch").onclick = () => {
  // Focus follows the scroll so the keyboard reaches the player, not the VM.
  const video = document.querySelector("video");
  $("mac").scrollIntoView();
  video.focus({preventScroll:true});
  video.play().catch(() => { /* The player's own controls still work. */ });
};
$("logs").onclick = () => help(false);
$("close").onclick = () => dialog.close();
$("retry").onclick = () => location.reload();
$("expand").hidden = !document.fullscreenEnabled;
$("expand").onclick = async () => {
  try {
    await document.documentElement.requestFullscreen();
    canvas.focus();
  } catch {
    $("expand").hidden = true;
  }
};
$("restart").onclick = async () => {
  try {
    if (vm) await vm.sync();
    location.reload();
  } catch {
    $("disk").textContent = "Could not save. Restart cancelled.";
  }
};

async function start() {
  if (!window.isSecureContext || !window.WebAssembly || !window.Worker ||
      !window.DecompressionStream || !window.Atomics) {
    fail("Open the HTTPS demo in a current desktop version of Chrome or Edge. This virtual machine needs WebAssembly and shared memory.", true);
    return;
  }
  if (!window.crossOriginIsolated) {
    // Pages cannot set COOP/COEP directly. Reload only once when its
    // project-scoped service worker is ready to supply the headers.
    try {
      if (!navigator.serviceWorker || sessionStorage.isolationAttempt) throw Error();
      sessionStorage.isolationAttempt = "1";
      await navigator.serviceWorker.register("./isolate.js");
      await navigator.serviceWorker.ready;
      location.reload();
    } catch {
      fail("Open the demo in its own tab and allow site storage. The emulator needs cross-origin isolation to share memory.", true);
    }
    return;
  }
  if (!window.SharedArrayBuffer) {
    fail("Enable shared memory in a 64-bit desktop browser, then reload this page.", true);
    return;
  }
  try { sessionStorage.removeItem("isolationAttempt"); } catch { /* Headers already provide isolation. */ }
  const {launch} = await import("./guest.js");
  vm = await launch(canvas, status, text => $("disk").textContent = text, log => {
    const tail = log.slice(-10000);
    if ($("uart").textContent !== tail) {
      $("uart").textContent = tail;
      $("uart").scrollTop = $("uart").scrollHeight;
    }
  }, fail);
  if (failed) return;
  status("Running");
  $("cover").hidden = true;
  document.body.classList.add("ready");
  // Let a keyboard user stay in the controls if they navigated during boot.
  if (document.activeElement === document.body) canvas.focus({preventScroll:true});
  const held=new Set();
  const codes={
    Escape:1,Minus:12,Equal:13,Backspace:14,Tab:15,BracketLeft:26,BracketRight:27,
    Enter:28,ControlLeft:29,Semicolon:39,Quote:40,Backquote:41,ShiftLeft:42,
    Backslash:43,Comma:51,Period:52,Slash:53,ShiftRight:54,Space:57,ControlRight:97,
    Home:102,ArrowUp:103,ArrowLeft:105,ArrowRight:106,End:107,ArrowDown:108,Delete:111
  };
  for (const [first,row] of [[2,"1234567890"],[16,"QWERTYUIOP"],[30,"ASDFGHJKL"],[44,"ZXCVBNM"]])
    [...row].forEach((letter,i)=>codes[(first===2?"Digit":"Key")+letter]=first+i);
  function key(code,down){
    vm.input(1,code,+down);
    if(down)held.add(code);else held.delete(code);
  }
  canvas.onkeydown=canvas.onkeyup=async e=>{
    if (e.metaKey || e.altKey) return;
    if (e.shiftKey && e.code === "Tab") {
      e.preventDefault();
      if (e.type === "keydown") {
        if (document.fullscreenElement) await document.exitFullscreen();
        $("guide").focus();
      }
      return;
    }
    const code=codes[e.code];
    if(!code)return;
    e.preventDefault();
    if(!e.repeat)key(code,e.type==="keydown");
  };
  const up=()=>{for(const code of held)key(code,false)};
  canvas.onblur=up;
  window.addEventListener("blur",up);
  let move=0;
  function point(e,button){
    const box=canvas.getBoundingClientRect();
    const x=Math.max(0,Math.min(1023,Math.floor((e.clientX-box.left)*1024/box.width)));
    const y=Math.max(0,Math.min(767,Math.floor((e.clientY-box.top)*768/box.height)));
    vm.input(2,x,y,button===undefined ? e.buttons&1 : +button);
  }
  canvas.onpointerdown=e=>{
    if(e.button!==0)return;
    e.preventDefault();canvas.focus();canvas.setPointerCapture(e.pointerId);point(e,true);
  };
  canvas.onpointerup=canvas.onpointercancel=e=>point(e,false);
  canvas.onpointermove=e=>{
    if(e.timeStamp-move<45)return;
    move=e.timeStamp;point(e);
  };
}
start().catch(error => {
  if (failed) return;
  const reason = error instanceof RangeError
    ? "The emulator needs about 2.3 GiB of address space. Close other tabs and retry."
    : error.message === "Failed to fetch" ? "The download was interrupted. Check your connection and retry." : error;
  fail(reason);
});
