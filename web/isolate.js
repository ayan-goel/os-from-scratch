// A project-scoped worker supplies isolation on static hosts without
// configurable response headers. Never proxy a cross-origin request.
self.addEventListener("install",()=>self.skipWaiting());
self.addEventListener("activate",e=>e.waitUntil(self.clients.claim()));
self.addEventListener("fetch",event=>{
  const req=event.request;
  if(!req.url.startsWith(self.registration.scope))return;
  event.respondWith(fetch(req).then(res=>{
    const headers=new Headers(res.headers);
    headers.set("Cross-Origin-Opener-Policy","same-origin");
    headers.set("Cross-Origin-Embedder-Policy","require-corp");
    return new Response(res.body,{status:res.status,statusText:res.statusText,headers});
  }));
});
