from boot import machine
NIC=("-netdev","user,id=eth","-device","virtio-net-device,netdev=eth")
with machine(*NIC) as run:
    run("ARP 10.0.2.2 = 52550a000202","net")
    run("reply from 10.0.2.2 seq=1","ping 10.0.2.2")
    run("ping: address unavailable","ping 300.0.0.1")
    run("DNS example.com = ","dns example.com")
    run("DNS lookup failed","dns no-such-summit.invalid")
print("PASS virtio-net ARP gateway")

import subprocess
import threading
import tempfile
import secrets
from pathlib import Path
from http.server import BaseHTTPRequestHandler, HTTPServer
from disk import drive

body = ("<html>Summit " + secrets.token_hex(12) + " " + "ARM64 " * 600 + "</html>").encode()

class Page(BaseHTTPRequestHandler):
    def do_GET(self):
        assert self.path == "/index.html"
        self.send_response(200)
        self.send_header("Content-Length",str(len(body)))
        self.end_headers()
        self.wfile.write(body)

with HTTPServer(("127.0.0.1",0),Page) as server, tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp,"network.img")
    path.write_bytes(bytes(2<<20))
    thread=threading.Thread(target=server.serve_forever,daemon=True)
    thread.start()
    try:
        with machine(*NIC,*drive(path)) as run:
            url=f"http://10.0.2.2:{server.server_port}/index.html"
            run(f"HTTP 200, {len(body)} bytes", "wget "+url+" page")
            crc=subprocess.check_output(["cksum"],input=body).decode().strip()
            run(crc+" page","cksum page")
            run("wget: connection failed","wget http://10.0.2.2:1/")
    finally:
        server.shutdown()
        thread.join()
print("PASS ICMP, DNS, TCP, HTTP and downloaded page CRC")
