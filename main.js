const $ = id => document.getElementById(id);
const canvas = document.querySelector("canvas");
const status = text => { $("state").textContent=text; $("detail").textContent=text; };
function fail(err) {
  $("cover").hidden=false;
  document.querySelector("h1").textContent="Summit could not start";
  status(err.message || String(err));
}
const dialog = document.querySelector("dialog");
function help(show) {
  $("how").hidden=!show;
  $("uart").hidden=show;
  dialog.showModal();
}
$("guide").onclick=()=>help(true);
$("logs").onclick=()=>help(false);
$("close").onclick=()=>dialog.close();
dialog.onclose=()=>canvas.focus();
$("expand").onclick=async()=>{
  if (document.fullscreenElement) await document.exitFullscreen();
  else await document.documentElement.requestFullscreen();
  canvas.focus();
};
document.onfullscreenchange=()=>{$("expand").textContent=document.fullscreenElement?"Exit fullscreen":"Fullscreen";};
let vm;
$("restart").onclick=async()=>{if(vm)await vm.sync();location.reload();};
async function start() {
  if (!crossOriginIsolated) {
    if (!navigator.serviceWorker || sessionStorage.isolationAttempt) {
      throw Error("Open this page directly in Chrome with site storage enabled.");
    }
    sessionStorage.isolationAttempt="1";
    await navigator.serviceWorker.register("./isolate.js");
    await navigator.serviceWorker.ready;
    location.reload();
    return;
  }
  sessionStorage.removeItem("isolationAttempt");
  const {launch}=await import("./guest.js");
  vm=await launch(canvas,status,text=>$("disk").textContent=text,log=>{
    if($("uart").textContent!==log){
      $("uart").textContent=log.slice(-10000);
      $("uart").scrollTop=$("uart").scrollHeight;
    }
  });
  status("Running");
  $("cover").hidden=true;
  document.body.classList.add("ready");
  canvas.focus();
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
  canvas.onkeydown=canvas.onkeyup=e=>{
    if(e.metaKey||e.altKey)return;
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
start().catch(fail);
