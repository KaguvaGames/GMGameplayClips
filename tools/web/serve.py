"""Serves an HTML5 export on 127.0.0.1 for the tests.   python tools/web/serve.py <folder> <port> [threads] [--save <folder>]
With --save, PUT /save/<name> writes a file there: so the saved clips get out of the browser.
With "threads" it sends the two headers that allow WebAssembly threads (the page is then "cross-origin isolated")."""
import functools, http.server, os, re, sys

H = http.server.SimpleHTTPRequestHandler
H.extensions_map.update({".js": "text/javascript", ".wasm": "application/wasm", ".json": "application/json", ".ogg": "audio/ogg"})


SAVE = sys.argv[sys.argv.index("--save") + 1] if "--save" in sys.argv else ""


class Handler(H):
    def do_PUT(self):
        name = self.path.rsplit("/", 1)[-1]
        if not SAVE or not re.fullmatch(r"[\w.-]{1,80}", name):
            self.send_error(403)
            return
        with open(os.path.join(SAVE, name), "wb") as f:
            f.write(self.rfile.read(int(self.headers["Content-Length"])))
        self.send_response(200)
        self.send_header("Content-Length", "0")
        self.end_headers()

    def end_headers(self):
        self.send_header("Cache-Control", "no-store")
        if "threads" in sys.argv[3:]:
            self.send_header("Cross-Origin-Opener-Policy", "same-origin")
            self.send_header("Cross-Origin-Embedder-Policy", "require-corp")
        super().end_headers()


http.server.ThreadingHTTPServer.request_queue_size = 128
http.server.ThreadingHTTPServer(("127.0.0.1", int(sys.argv[2])), functools.partial(Handler, directory=sys.argv[1])).serve_forever()
