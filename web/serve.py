"""Serve the static demo on loopback with the headers required by pthreads."""
from http.server import SimpleHTTPRequestHandler,ThreadingHTTPServer
import os
class Handler(SimpleHTTPRequestHandler):
    def end_headers(self):
        self.send_header("Cross-Origin-Opener-Policy","same-origin")
        self.send_header("Cross-Origin-Embedder-Policy","require-corp")
        self.send_header("Cache-Control","no-store")
        super().end_headers()
os.chdir('build/browser')
ThreadingHTTPServer(("127.0.0.1",8126),Handler).serve_forever()
