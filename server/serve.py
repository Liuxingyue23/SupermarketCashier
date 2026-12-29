"""Run beside the Qt programs. No third-party Python packages required."""
import argparse
import ipaddress
import json
import secrets
import ssl
import subprocess
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

ROOT = Path(__file__).resolve().parent


def worker(executable, request):
    result = subprocess.run([str(executable), "--terminal-worker"],
                            input=json.dumps(request).encode() + b"\n",
                            capture_output=True, timeout=25, check=True)
    return json.loads(result.stdout)


class Gateway(ThreadingHTTPServer):
    daemon_threads = True

    def __init__(self, address, executable):
        super().__init__(address, Terminal)
        self.executable = executable
        self.sessions = {}
        self.lock = threading.Lock()
        self.pool = threading.BoundedSemaphore(6)

    def session(self, token, remove=False):
        with self.lock:
            now = time.monotonic()
            for key in list(self.sessions):
                if self.sessions[key][0] <= now:
                    del self.sessions[key]
            entry = self.sessions.pop(token, None) if remove else self.sessions.get(token)
            return entry[1] if entry else None


class Terminal(BaseHTTPRequestHandler):
    timeout = 12

    def reply(self, status, data, mime="application/json"):
        if not isinstance(data, bytes):
            data = json.dumps(data, ensure_ascii=False).encode()
        self.send_response(status)
        self.send_header("Content-Type", mime + "; charset=utf-8")
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Content-Security-Policy",
                         "default-src 'self'; frame-ancestors 'none'; base-uri 'none'")
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        if self.path == "/favicon.ico":
            return self.reply(204,b"")
        assets = {"/": ("index.html", "text/html"), "/pos.js": ("pos.js", "text/javascript"),
                  "/pos.css": ("pos.css", "text/css")}
        if self.path not in assets:
            return self.reply(404, {})
        name, mime = assets[self.path]
        self.reply(200, (ROOT / name).read_bytes(), mime)

    def do_POST(self):
        if not self.server.pool.acquire(blocking=False):
            return self.reply(503, {"error": "服务繁忙，请稍后重试"})
        try:
            self.handle_request()
        except (ValueError, TypeError):
            self.reply(400, {"error": "请求格式错误"})
        except (OSError, subprocess.SubprocessError):
            self.reply(503, {"error": "连接异常，请原单重试"})
        finally:
            self.server.pool.release()

    def handle_request(self):
        length = int(self.headers.get("Content-Length", "0"))
        if not 0 < length <= 65536 or self.headers.get_content_type() != "application/json":
            return self.reply(400, {"error": "请求过大或格式错误"})
        body = json.loads(self.rfile.read(length))
        if not isinstance(body, dict):
            raise ValueError()
        token = self.headers.get("Authorization", "").removeprefix("Bearer ")
        user = self.server.session(token, self.path == "/logout")
        if self.path == "/login":
            account = worker(self.server.executable, {"op": "login",
                             "username": body.get("username"), "password": body.get("password")})
            if "id" not in account:
                return self.reply(401, account)
            key = secrets.token_urlsafe(32)
            with self.server.lock:
                self.server.sessions[key] = (time.monotonic() + 8 * 3600, account)
            return self.reply(200, {"token": key, "username": account["username"]})
        if not user:
            return self.reply(401, {"error": "请重新登录"})
        if self.path == "/logout":
            return self.reply(200, {})
        if self.path not in ("/products", "/checkout"):
            return self.reply(404, {})
        request = {**user, "op": self.path[1:],
                   "items": body.get("items"), "paid": body.get("paid"), "key": body.get("key")}
        result = worker(self.server.executable, request)
        if result.get("expired"):
            self.server.session(token, True)
            return self.reply(401, result)
        self.reply(409 if "error" in result else 200, result)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=8765)
    parser.add_argument("--bin", type=Path, default=ROOT.parent)
    parser.add_argument("--cert")
    parser.add_argument("--key")
    args = parser.parse_args()
    exe = (args.bin / "SupermarketAdminConsole").resolve()
    if not exe.exists():
        exe = exe.with_suffix(".exe")
    if not exe.is_file() or not (exe.parent / "goods.db").is_file():
        parser.error("请先在同目录启动桌面收银台并初始化账号")
    tls = bool(args.cert and args.key)
    if not tls and not ipaddress.ip_address(args.host).is_loopback:
        parser.error("局域网监听需要 --cert 和 --key")
    server = Gateway((args.host, args.port), exe)
    if tls:
        context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        context.load_cert_chain(args.cert, args.key)
        server.socket = context.wrap_socket(server.socket, server_side=True)
    print(f"{'https' if tls else 'http'}://{args.host}:{args.port}", flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()
