"""Real requests through the game's own network code (mvr_http_tests --fetch), for the platforms that use the system's TLS.

Run: python3 -I tests/https_check.py <mvr_http_tests> [--offline]
Local servers: plain http, https with a certificate nobody trusts (must be refused), a redirect, a silent server, an oversized reply.
Then, unless --offline, our own servers (levels / themes): only the public health and list pages are read.
"""
import http.server, os, socket, ssl, subprocess, sys, tempfile, threading, time

exe = os.path.abspath(sys.argv[1])
failed = 0


def fetch(method, url, body=None):
    t = time.time()
    out = subprocess.run([exe, "--fetch", method, url] + ([body] if body is not None else []), capture_output=True, timeout=40)
    line = out.stdout.decode("utf-8", "replace").strip()
    parts = (line.split("|", 3) + ["", "", "", ""])[:4]
    return int(parts[0] or -1), int(parts[1] or -1), parts[2], parts[3], time.time() - t


def check(ok, what, got):
    global failed
    print(("ok   " if ok else "FAIL ") + what + ("" if ok else "   got " + repr(got)), flush=True)
    failed += not ok


class Handler(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def reply(self, status, body, extra=()):
        self.send_response(status)
        self.send_header("Content-Length", str(len(body)))
        for k, v in extra:
            self.send_header(k, v)
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        if self.path == "/big":
            try:
                self.reply(200, b"x" * (9 << 20))
            except OSError:
                pass
        elif self.path == "/move":
            self.reply(302, b"", [("Location", "/ok")])
        elif self.path == "/none":
            self.reply(404, b"nothing here")
        else:
            self.reply(200, ("hello " + self.headers.get("X-Test", "-") + " " + self.headers.get("User-Agent", "-")).encode())

    def do_POST(self):
        body = self.rfile.read(int(self.headers.get("Content-Length", 0)))
        self.reply(201, body + b" " + str(self.headers.get("Content-Type")).encode())

    def do_DELETE(self):
        self.reply(200, b"deleted")

    def log_message(self, *a):
        pass


def serve(tls=None):
    s = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    if tls:
        s.socket = tls.wrap_socket(s.socket, server_side=True)
    s.handle_error = lambda *a: None  # the refused handshake is expected
    threading.Thread(target=s.serve_forever, daemon=True).start()
    return s.server_address[1]


base = "http://127.0.0.1:%d" % serve()
r = fetch("GET", base + "/ok")
check(r[0] == 200 and r[3] == "hello 1 MultiverseRevival/1.0", "GET with our header and name", r)
r = fetch("GET", base + "/none")
check(r[0] == 404 and r[1] == 12, "a 404 keeps its status and text", r)
r = fetch("GET", base + "/move")
check(r[0] == 200 and r[3].startswith("hello"), "a redirect is followed", r)
r = fetch("POST", base + "/p", '{"a":1}')
check(r[0] == 201 and r[3] == '{"a":1} None', "POST sends the body, without a made-up type", r)
r = fetch("DELETE", base + "/p")
check(r[0] == 200 and r[3] == "deleted", "DELETE", r)
r = fetch("GET", base + "/big")
check(r[0] == 0 and "too big" in r[2], "a reply over 8 MB is refused", r)

quiet = socket.socket()
quiet.bind(("127.0.0.1", 0))
quiet.listen(5)
r = fetch("GET", "http://127.0.0.1:%d/" % quiet.getsockname()[1])
check(r[0] == 0 and "timeout" in r[2] and r[4] < 12, "a silent server gives up in time", r)
r = fetch("GET", "http://127.0.0.1:1/")
check(r[0] == 0 and r[2] == "cannot connect" and r[4] < 8, "nothing listening", r)
r = fetch("GET", "https://no-such-host.invalid/")
check(r[0] == 0 and "cannot find the server" in r[2], "unknown name", r)

with tempfile.TemporaryDirectory() as d:
    key, crt = os.path.join(d, "k.pem"), os.path.join(d, "c.pem")
    subprocess.run(["openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes", "-keyout", key, "-out", crt, "-days", "2",
                    "-subj", "/CN=127.0.0.1", "-addext", "subjectAltName=IP:127.0.0.1"], check=True, capture_output=True)
    ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    ctx.load_cert_chain(crt, key)
    r = fetch("GET", "https://127.0.0.1:%d/ok" % serve(ctx))
    check(r[0] == 0 and "certificate" in r[2].lower(), "an untrusted certificate is refused", r)

if "--offline" not in sys.argv:
    for name, url in (("level server", "https://levels.antonretro.com/api/health"), ("theme list", "https://themes.antonretro.com/packs.json")):
        for attempt in range(3):
            r = fetch("GET", url)
            if r[0] == 200:
                break
            time.sleep(3)
        check(r[0] == 200 and r[1] > 0, "real https: " + name, r)

print("https check:", "all passed" if not failed else "%d failed" % failed)
sys.exit(1 if failed else 0)
