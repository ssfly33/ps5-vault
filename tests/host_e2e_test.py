#!/usr/bin/env python3
"""End-to-end test for VaultServer on Linux.

Starts the real server threads (compiled with VAULT_HOST_TEST), two loopback mock
services (WebDAV + Telegram Bot API), and drives the same HTTP API the web page uses.
"""
import base64
import hashlib
import io
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import time
import urllib.error
import urllib.parse
import urllib.request
import zipfile
from email import policy
from email.parser import BytesParser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from xml.sax.saxutils import escape

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
SERVER_BIN = ROOT / "build" / "vault_host_server"
VAULT = "http://127.0.0.1:8090"

WD_PORT = 18080
WD_URL = f"http://127.0.0.1:{WD_PORT}/dav"
WD_USER = "vault"
WD_PASS = "s3cret-dav"

TG_PORT = 18081
TG_API = f"http://127.0.0.1:{TG_PORT}"
TG_TOKEN = "123456:TESTTOKEN"
TG_CHAT = "-1001234567890"

ADMIN_USER = "admin"
ADMIN_PASS = "adminpw"
ADMIN = (ADMIN_USER, ADMIN_PASS)
BASE_REMOTE = "PS5Vault"
CH_BASE = f"http://127.0.0.1:{WD_PORT}/dav/测试 基"

WD_LOCK = threading.Lock()
WD_DIRS = {""}
WD_FILES = {}
WD_LOG = []

TG_LOCK = threading.Lock()
TG_LOG = []
TG_UPLOADS = []

OPENER = urllib.request.build_opener(urllib.request.ProxyHandler({}))


def check(cond, msg):
    if not cond:
        raise AssertionError(msg)


def eq(actual, expected, msg):
    if actual != expected:
        raise AssertionError(f"{msg}: expected {expected!r}, got {actual!r}")


def hash16(data):
    return hashlib.sha256(data).hexdigest()[:16]


def named_image(folder, original, data, jxr=False):
    stem, _, ext = original.rpartition(".")
    return BASE_REMOTE + "/" + folder + "/" + stem + "_" + hash16(data) + "." + ("jpg" if jxr else ext)


def href_for(rel, is_dir):
    href = "/dav"
    for part in (rel.split("/") if rel else []):
        href += "/" + urllib.parse.quote(part, safe="")
    return href + ("/" if is_dir else "")


def xml_response(rel, children_dirs, children_files):
    parts = ['<?xml version="1.0" encoding="utf-8"?>', '<D:multistatus xmlns:D="DAV:">']

    def add(name, is_dir, size=None):
        props = "<D:resourcetype>" + ("<D:collection/>" if is_dir else "") + "</D:resourcetype>"
        if not is_dir:
            props += f"<D:getcontentlength>{size}</D:getcontentlength>"
        parts.append(
            f"<D:response><D:href>{escape(href_for(name, is_dir))}</D:href>"
            f"<D:propstat><D:prop>{props}</D:prop>"
            "<D:status>HTTP/1.1 200 OK</D:status></D:propstat></D:response>"
        )

    add(rel, True)
    for d in sorted(children_dirs):
        add(d, True)
    for f in sorted(children_files):
        add(f, False, len(WD_FILES[f]))
    parts.append("</D:multistatus>")
    return "".join(parts).encode("utf-8")


class WebDavHandler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, *args):
        pass

    def _send(self, code, body=b"", ctype=None, extra=None):
        self.send_response(code)
        if ctype:
            self.send_header("Content-Type", ctype)
        if extra:
            self.send_header("WWW-Authenticate", extra)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Connection", "close")
        self.end_headers()
        self.close_connection = True
        if self.command != "HEAD":
            self.wfile.write(body)

    def _body(self):
        n = int(self.headers.get("Content-Length", "0") or "0")
        if n:
            return self.rfile.read(n)
        return b""

    def _auth(self):
        expected = "Basic " + base64.b64encode(f"{WD_USER}:{WD_PASS}".encode()).decode()
        if self.headers.get("Authorization", "") != expected:
            self._send(401, b"auth required", "text/plain", 'Basic realm="MockDAV"')
            return False
        return True

    def _rel(self):
        path = urllib.parse.unquote(urllib.parse.urlsplit(self.path).path)
        raw = None
        for base in ("/dav/测试 基", "/dav"):
            if path == base:
                raw = ""
                break
            if path.startswith(base + "/"):
                raw = path[len(base) + 1:]
                break
        if raw is None:
            return None
        return urllib.parse.unquote(raw.rstrip("/"))

    def do_PROPFIND(self):
        self._body()
        if not self._auth():
            return
        rel = self._rel()
        if rel is None:
            self._send(404)
            return
        with WD_LOCK:
            if rel not in WD_DIRS:
                self._send(404, b"not found", "text/plain")
                return
            prefix = rel + "/" if rel else ""
            dirs = {d for d in WD_DIRS if d and d.startswith(prefix) and "/" not in d[len(prefix):]}
            files = set()
            for f in WD_FILES:
                if f.startswith(prefix) and "/" not in f[len(prefix):]:
                    files.add(f)
            body = xml_response(rel, dirs, files)
        self._send(207, body, "application/xml; charset=utf-8")

    def do_MKCOL(self):
        self._body()
        if not self._auth():
            return
        rel = self._rel()
        if not rel:
            self._send(405)
            return
        parent = rel.rsplit("/", 1)[0] if "/" in rel else ""
        with WD_LOCK:
            WD_LOG.append(("MKCOL", rel, 0))
            if rel in WD_DIRS or rel in WD_FILES:
                self._send(405, b"exists", "text/plain")
                return
            if parent not in WD_DIRS:
                self._send(409, b"parent missing", "text/plain")
                return
            WD_DIRS.add(rel)
        self._send(201)

    def do_PUT(self):
        body = self._body()
        if not self._auth():
            return
        rel = self._rel()
        if not rel:
            self._send(405)
            return
        parent = rel.rsplit("/", 1)[0] if "/" in rel else ""
        with WD_LOCK:
            if parent not in WD_DIRS:
                self._send(409, b"parent missing", "text/plain")
                return
            if rel in WD_DIRS:
                self._send(405, b"is a directory", "text/plain")
                return
            WD_FILES[rel] = body
            WD_LOG.append(("PUT", rel, len(body)))
        self._send(201)

    def do_DELETE(self):
        self._body()
        if not self._auth():
            return
        rel = self._rel()
        with WD_LOCK:
            WD_LOG.append(("DELETE", rel, 0))
            if rel in WD_FILES:
                del WD_FILES[rel]
            elif rel in WD_DIRS and rel:
                for d in list(WD_DIRS):
                    if d == rel or d.startswith(rel + "/"):
                        WD_DIRS.discard(d)
                for f in list(WD_FILES):
                    if f.startswith(rel + "/"):
                        del WD_FILES[f]
            else:
                self._send(404, b"not found", "text/plain")
                return
        self._send(204)

    def do_GET(self):
        self._body()
        if not self._auth():
            return
        rel = self._rel()
        with WD_LOCK:
            data = WD_FILES.get(rel)
            isdir = rel in WD_DIRS
        if data is None:
            self._send(200, b"dir", "text/plain") if isdir else self._send(404, b"not found", "text/plain")
        else:
            self._send(200, data, "application/octet-stream")


class TelegramHandler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, *args):
        pass

    def _send(self, code, obj):
        body = json.dumps(obj, ensure_ascii=False).encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Connection", "close")
        self.end_headers()
        self.close_connection = True
        self.wfile.write(body)

    def _method(self):
        path = urllib.parse.urlsplit(self.path).path
        prefix = "/bot" + TG_TOKEN + "/"
        if not path.startswith(prefix):
            return None
        return path[len(prefix):]

    def do_GET(self):
        method = self._method()
        if method not in ("getMe", "getChat"):
            self._send(404, {"ok": False, "description": "not found"})
            return
        query = urllib.parse.parse_qs(urllib.parse.urlsplit(self.path).query)
        with TG_LOCK:
            TG_LOG.append({"method": method, "query": query})
        if method == "getMe":
            self._send(200, {"ok": True, "result": {
                "id": 1, "is_bot": True, "first_name": "Vault Test", "username": "vault_test_bot"}})
        else:
            self._send(200, {"ok": True, "result": {
                "id": int(query.get("chat_id", ["0"])[0]), "type": "supergroup", "title": "Vault Test Chat"}})

    def do_POST(self):
        method = self._method()
        n = int(self.headers.get("Content-Length", "0") or "0")
        body = self.rfile.read(n) if n else b""
        if method not in ("sendPhoto", "sendVideo", "sendDocument"):
            self._send(404, {"ok": False, "description": "not found"})
            return
        ctype = self.headers.get("Content-Type", "")
        raw = b"Content-Type: " + ctype.encode("utf-8") + b"\r\nMIME-Version: 1.0\r\n\r\n" + body
        msg = BytesParser(policy=policy.default).parsebytes(raw)
        fields = {}
        file_info = None
        for part in msg.iter_parts():
            name = part.get_param("name", header="content-disposition")
            filename = part.get_filename()
            payload = part.get_payload(decode=True) or b""
            if filename is not None:
                file_info = {"field": name, "filename": filename, "data": payload, "size": len(payload)}
            else:
                fields[name] = payload.decode("utf-8", "replace")
        rec = {"method": method, "fields": fields, "file": file_info}
        with TG_LOCK:
            TG_UPLOADS.append(rec)
            TG_LOG.append(rec)
            msg_id = len(TG_UPLOADS)
        self._send(200, {"ok": True, "result": {"message_id": msg_id}})


def raw_request(method, path, form=None, auth=ADMIN, action=True, timeout=30):
    headers = {}
    data = None
    if form is not None:
        data = urllib.parse.urlencode(form, doseq=True).encode("utf-8")
        headers["Content-Type"] = "application/x-www-form-urlencoded"
        method = "POST"
    if auth is not None:
        token = base64.b64encode(f"{auth[0]}:{auth[1]}".encode()).decode()
        headers["Authorization"] = "Basic " + token
    if method == "POST" and action:
        headers["X-Vault-Action"] = "1"
    req = urllib.request.Request(VAULT + path, data=data, headers=headers, method=method)
    try:
        with OPENER.open(req, timeout=timeout) as r:
            return r.status, dict(r.headers), r.read()
    except urllib.error.HTTPError as e:
        return e.code, dict(e.headers), e.read()


def api(path, form=None, auth=ADMIN, action=True):
    status, _, body = raw_request("GET" if form is None else "POST", path, form, auth, action)
    check(status == 200, f"{path}: HTTP {status}: {body[:300]!r}")
    return json.loads(body.decode("utf-8"))


def wait_until(desc, fn, timeout=15, interval=0.1):
    deadline = time.time() + timeout
    last = None
    while time.time() < deadline:
        try:
            last = fn()
            if last:
                return last
        except Exception as e:  # server may still be starting
            last = e
        time.sleep(interval)
    raise AssertionError(f"timeout waiting for {desc}; last={last!r}")


def wait_job(kind, timeout=40):
    def poll():
        j = api("/api/job")
        if j["running"]:
            return None
        if j["kind"] == kind and j["state"] != "idle":
            return j
        return None
    return wait_until(f"job {kind}", poll, timeout=timeout)


def wait_job_state(kind, state, timeout=40):
    def poll():
        j = api("/api/job")
        if j["kind"] == kind and j["state"] == state:
            return j
        if not j["running"] and j["state"] in ("done", "partial", "error"):
            raise AssertionError(f"job {kind} ended as {j['state']} while waiting for {state}: {j}")
        return None
    return wait_until(f"job {kind} state {state}", poll, timeout=timeout)


def main():
    global HTTP_SERVERS, SERVER_LOG, SERVER_PROC, ROOT_DIR
    if not SERVER_BIN.is_file():
        raise SystemExit(f"missing {SERVER_BIN}; build it first")
    ROOT_DIR = Path(tempfile.mkdtemp(prefix="ps5vault-e2e-"))
    ok = False
    try:
        rc = run(ROOT_DIR)
        ok = True
        return rc
    finally:
        for name in ("SERVER_PROC",):
            proc = globals().get(name)
            if proc is not None and proc.poll() is None:
                proc.terminate()
                try:
                    proc.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    proc.kill()
        for srv in globals().get("HTTP_SERVERS", []):
            srv.shutdown()
            srv.server_close()
        if globals().get("SERVER_LOG"):
            try:
                globals()["SERVER_LOG"].close()
            except Exception:
                pass
        if os.environ.get("VAULT_KEEP_TMP") or not ok:
            print("kept temp dir:", ROOT_DIR)
        else:
            shutil.rmtree(ROOT_DIR, ignore_errors=True)


def run(root):
    global HTTP_SERVERS, SERVER_LOG, SERVER_PROC
    av = root / "user" / "av_contents"
    home = root / "user" / "home"
    appmeta = root / "user" / "appmeta"
    confdir = root / "config"

    def write(path, data):
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)

    # ---- fixtures ----------------------------------------------------------------------------------------
    data_a = b"\xff\xd8\xff\xe0photo-alpha-" + b"A" * 3000
    data_b = b"\x89PNG\r\n\x1a\n" + b"B" * 2000
    data_c = b"\xff\xd8\xff\xe0neon-" + b"C" * 1500
    data_d = b"\xff\xd8\xff\xe0system-" + b"D" * 400
    data_e = b"\x00\x00\x00\x18ftypmp42" + b"V" * 5000
    data_f = b"\x00\x00\x00\x18ftypmp42" + b"W" * 900
    jxr_data = (HERE / "fixtures" / "gradient.jxr").read_bytes()
    id_a = "photo/_PS5Vault/PPSA10001/alpha one.jpg"
    id_b = "photo/_PS5Vault/PPSA10001/sub dir/中文 图.png"
    id_c = "photo/_PS5Vault/PPSA10002/neon.jpg"
    id_d = "photo/PPSA02530/system.jpg"
    id_e = "video/_PS5Vault/PPSA10001/clip one.mp4"
    id_f = "video/_PS5Vault/PPSA10002/deep/level/clip2.mp4"
    id_g = "photo/_PS5Vault/PPSA10001/sub dir/中文 截图.jxr"
    id_h = "photo/PPSA10002/hdr only.jxr"
    write(av / "photo/_PS5Vault/PPSA10001/alpha one.jpg", data_a)
    write(av / "photo/_PS5Vault/PPSA10001/sub dir/中文 图.png", data_b)
    write(av / "photo/_PS5Vault/PPSA10002/neon.jpg", data_c)
    write(av / "photo/NPXS40087/PPSA02530/system.jpg", data_d)
    write(av / "video/_PS5Vault/PPSA10001/clip one.mp4", data_e)
    write(av / "video/_PS5Vault/PPSA10002/deep/level/clip2.mp4", data_f)
    write(av / "photo/_PS5Vault/PPSA10001/sub dir/中文 截图.jxr", jxr_data)
    write(av / "photo/NPXS40087/PPSA10002/hdr only.jxr", jxr_data)
    write(av / "photo/_PS5Vault/PPSA10001/ignore.txt", b"not a capture")
    write(av / "thumbnails/photo/_PS5Vault/PPSA10001/alpha one.jpg.jpg", b"thumb-a")
    write(av / "thumbnails/photo/_PS5Vault/PPSA10001/sub dir/中文 截图.jxr.jxr", jxr_data)

    write(appmeta / "PPSA10001/param.json", b'{"titleId":"PPSA10001","titleName":"Starlight Odyssey"}')
    write(appmeta / "PPSA10001/icon0.png", b"\x89PNG\r\n\x1a\nicon-star")
    write(appmeta / "PPSA10002/param.json", b'{"titleId":"PPSA10002","titleName":"Neon Drift"}')
    write(appmeta / "CUSA20001/param.json", b'{"titleId":"CUSA20001","titleName":"Pixel Racer"}')
    # Manual title override for one game; also exercises SafeFolderName on a remote folder name.
    confdir.mkdir(parents=True, exist_ok=True)
    (confdir / "games.tsv").write_text("# TID<TAB>name overrides\nPPSA10002\tNeon: Drift?\n", encoding="utf-8")

    save_p1 = home / "10000001/savedata_prospero/PPSA10001"
    save_p2 = home / "10000001/savedata_prospero/PPSA10002"
    save_p4 = home / "10000001/savedata/CUSA20001"
    save_data = {
        "saves/10000001/savedata_prospero/PPSA10001/sce_sdmemory/data.bin": (save_p1 / "sce_sdmemory/data.bin", b"S" * 256),
        "saves/10000001/savedata_prospero/PPSA10001/sce_sdmemory/nested/info.txt": (save_p1 / "sce_sdmemory/nested/info.txt", b"save-info-" + b"i" * 22),
        "saves/10000001/savedata_prospero/PPSA10002/sce_sdmemory/data.bin": (save_p2 / "sce_sdmemory/data.bin", b"p2-" + b"2" * 97),
        "saves/10000001/savedata/CUSA20001/sce_sdmemory/data.bin": (save_p4 / "sce_sdmemory/data.bin", b"p4-" + b"4" * 61),
    }
    for rel, (path, data) in save_data.items():
        write(path, data)
    (home / "10000001/savedata_prospero/PPSA99999").mkdir(parents=True, exist_ok=True)
    (home / "10000001/savedata_prospero/BAD").mkdir(parents=True, exist_ok=True)

    def enc(s):
        safe = "-_.~"
        return "".join(c if (c.isalnum() and ord(c) < 128) or c in safe else
                       "".join(f"%{b:02X}" for b in c.encode("utf-8")) for c in s)

    conf = confdir / "vault.conf"
    conf.parent.mkdir(parents=True, exist_ok=True)
    conf.write_text(
        "webdav_url=" + enc(WD_URL) + "\nwebdav_dir=" + BASE_REMOTE + "\nwebdav_user=" + WD_USER +
        "\nwebdav_pass=" + enc(WD_PASS) + "\ntg_token=" + enc(TG_TOKEN) + "\ntg_chat=" + enc(TG_CHAT) +
        "\ntg_api=" + enc(TG_API) + "\ntg_proxy=\nauth_user=" + ADMIN_USER + "\nauth_pass=" + enc(ADMIN_PASS) +
        "\ninsecure_tls=0\n", encoding="utf-8")

    # ---- mocks -------------------------------------------------------------------------------------------
    wd_srv = ThreadingHTTPServer(("127.0.0.1", WD_PORT), WebDavHandler)
    tg_srv = ThreadingHTTPServer(("127.0.0.1", TG_PORT), TelegramHandler)
    for srv in (wd_srv, tg_srv):
        srv.daemon_threads = True
        threading.Thread(target=srv.serve_forever, daemon=True).start()
    HTTP_SERVERS = [wd_srv, tg_srv]

    env = os.environ.copy()
    for k in ("HTTP_PROXY", "HTTPS_PROXY", "ALL_PROXY", "http_proxy", "https_proxy", "all_proxy"):
        env.pop(k, None)
    env.update({
        "VAULT_HOST_ROOT": str(confdir),
        "VAULT_AV_ROOT": str(av),
        "VAULT_HOME_ROOT": str(home),
        "VAULT_APPMETA_ROOT": str(appmeta),
        "VAULT_CA_FILE": "/etc/ssl/certs/ca-certificates.crt",
        "NO_PROXY": "127.0.0.1,localhost",
        "no_proxy": "127.0.0.1,localhost",
    })
    SERVER_LOG = open(root / "server.log", "wb")
    SERVER_PROC = subprocess.Popen([str(SERVER_BIN)], cwd=str(root), env=env,
                                   stdout=SERVER_LOG, stderr=subprocess.STDOUT)

    def server_ready():
        if SERVER_PROC.poll() is not None:
            raise RuntimeError("server exited early:\n" + (root / "server.log").read_text(errors="replace")[-4000:])
        code, _, body = raw_request("GET", "/api/status", auth=ADMIN, timeout=2)
        if code == 200:
            j = json.loads(body)
            if j.get("photos") == 6 and j.get("videos") == 2 and j.get("saves") == 3:
                return True
        return False

    wait_until("server HTTP + initial scans", server_ready, timeout=45, interval=0.2)
    print("[ok] server up, initial scan complete")

    # ---- auth, CSRF, page --------------------------------------------------------------------------------
    code, _, body = raw_request("GET", "/", auth=("admin", "wrong"))
    eq(code, 401, "wrong password must be rejected")
    code, _, body = raw_request("GET", "/", auth=None)
    eq(code, 401, "missing login must be rejected")
    code, _, body = raw_request("GET", "/", auth=ADMIN)
    eq(code, 200, "page without auth configured correctly")
    check(b"PS5 Vault" in body and b"/api/captures" in body, "page should be the Vault manager HTML")
    check("媒体库".encode("utf-8") in body, "page should contain the Chinese UI")
    for needle in ("saveKeep", "savePrompt", "/api/job/confirm", "等待确认", "速度", "ZIP"):
        check(needle.encode("utf-8") in body, f"page should contain new save archive UI element: {needle}")
    code, _, _ = raw_request("POST", "/api/backup/captures", form=[("ids", id_a)], auth=ADMIN, action=False)
    eq(code, 403, "POST without X-Vault-Action must be rejected")
    code, _, _ = raw_request("POST", "/api/backup/captures", form=[("ids", id_a)], auth=("admin", "x"), action=True)
    eq(code, 401, "POST with wrong password must be rejected")
    print("[ok] authentication + CSRF + page")

    # ---- captures API + static files ---------------------------------------------------------------------
    status = api("/api/status")
    eq(status["version"], "1.4.0", "version")
    eq(status["photos"], 6, "photo count")
    eq(status["videos"], 2, "video count")
    eq(status["saves"], 3, "save count")
    eq(status["web"], True, "web status")
    eq(status["webdav"]["url"], WD_URL, "webdav url in status")
    eq(status["webdav"]["pass_set"], True, "webdav password set flag")
    eq(status["telegram"]["token_set"], True, "telegram token set flag")
    eq(status["telegram"]["api"], TG_API, "telegram api in status")
    eq(status["auth"]["pass_set"], True, "auth password set flag")
    eq(status["save_settings"], {"keep": 5, "prompt": True}, "default save retention settings")

    caps = api("/api/captures")
    items = {it["id"]: it for it in caps["items"]}
    eq(set(items), {id_a, id_b, id_c, id_d, id_e, id_f, id_g, id_h}, "capture ids")
    eq(items[id_a]["t"], "p", "photo type")
    eq(items[id_a]["th"], True, "thumbnail flag present")
    eq(items[id_b]["th"], False, "no thumbnail flag for B")
    eq(items[id_g]["th"], True, "13.x .jxr.jxr thumbnail flag for G")
    eq(items[id_h]["th"], False, "no thumbnail flag for H")
    eq(items[id_e]["t"], "v", "video type")
    eq(items[id_e]["g"], "PPSA10001", "video game id")
    eq(items[id_a]["s"], len(data_a), "size A")
    eq(items[id_f]["g"], "PPSA10002", "game id for nested video")
    games = {g["id"]: g for g in caps["games"]}
    eq(set(games), {"PPSA10001", "PPSA10002", "PPSA02530"}, "game ids")
    eq(games["PPSA10001"]["name"], "Starlight Odyssey", "game title")
    eq((games["PPSA10001"]["p"], games["PPSA10001"]["v"], games["PPSA10001"]["n"]), (3, 1, 4), "game counts")
    eq(games["PPSA10001"]["icon"], True, "icon flag")
    eq(games["PPSA10002"]["icon"], False, "icon flag B")
    eq(games["PPSA10002"]["name"], "Neon: Drift?", "games.tsv title override beats appmeta")
    eq(games["PPSA02530"]["name"], "PRAGMATA", "title name from the embedded PS5 title database")
    eq((games["PPSA02530"]["p"], games["PPSA02530"]["v"], games["PPSA02530"]["n"]), (1, 0, 1),
       "legacy NPXS40087 capture counts")
    eq((games["PPSA10002"]["p"], games["PPSA10002"]["v"], games["PPSA10002"]["n"]), (2, 1, 3), "game counts 2")

    def get_bytes(path):
        code, headers, body = raw_request("GET", path, auth=ADMIN)
        return code, headers, body

    q_a = urllib.parse.quote(id_a, safe="/")
    q_b = urllib.parse.quote(id_b, safe="/")
    q_e = urllib.parse.quote(id_e, safe="/")
    q_g = urllib.parse.quote(id_g, safe="/")
    q_h = urllib.parse.quote(id_h, safe="/")
    code, headers, body = get_bytes("/f/" + q_a)
    eq(code, 200, "file A status")
    eq(body, data_a, "file A body")
    check(headers.get("Content-Type", "").startswith("image/jpeg"), "file A content type")
    code, _, body = get_bytes("/f/" + q_e)
    eq(code, 200, "file E status")
    eq(body, data_e, "file E body")
    code, headers, body = get_bytes("/f/" + q_g)
    eq((code, body), (200, jxr_data), "JXR original is untouched for download/backup")
    check(headers.get("Content-Type", "").startswith("image/jxr"), "JXR content type")
    code, _, body = get_bytes("/t/" + q_a)
    eq((code, body), (200, b"thumb-a"), "thumbnail A")
    code, headers, body = get_bytes("/t/" + q_g)
    eq(code, 200, "13.x .jxr.jxr thumbnail status")
    check(headers.get("Content-Type", "").startswith("image/jpeg"), "JXR thumbnail is served as JPEG")
    check(body.startswith(b"\xff\xd8") and body.endswith(b"\xff\xd9") and len(body) > 200,
          "JXR thumbnail should decode to a complete JPEG")
    code, headers, body = get_bytes("/t/" + q_h)
    eq(code, 200, "JXR without thumbnail falls back to the original")
    check(headers.get("Content-Type", "").startswith("image/jpeg") and body.startswith(b"\xff\xd8"),
          "fallback JXR thumbnail is JPEG")
    code, headers, body = get_bytes("/v/" + q_g)
    eq(code, 200, "JXR lightbox preview status")
    check(headers.get("Content-Type", "").startswith("image/jpeg"), "JXR lightbox is served as JPEG")
    check(body.startswith(b"\xff\xd8") and body.endswith(b"\xff\xd9") and body != jxr_data,
          "JXR lightbox decodes and tone-maps to JPEG")
    code, _, body = get_bytes("/t/" + q_e)
    eq(code, 404, "thumbnail missing for video")
    code, _, body = get_bytes("/icon/PPSA10001")
    eq(code, 200, "icon status")
    eq(body, b"\x89PNG\r\n\x1a\nicon-star", "icon body")
    code, _, _ = get_bytes("/icon/PPSA10002")
    eq(code, 404, "missing icon")
    code, _, _ = get_bytes("/f/photo/_PS5Vault/PPSA10001/ignore.txt")
    eq(code, 404, "non media file must not be served")
    print("[ok] captures API + files + icons + JXR thumbnails/lightbox")

    # ---- saves API ----------------------------------------------------------------------------------------
    saves = api("/api/saves")
    sm = {s["id"]: s for s in saves["items"]}
    eq(set(sm), {
        "save/savedata_prospero/10000001/PPSA10001",
        "save/savedata_prospero/10000001/PPSA10002",
        "save/savedata/10000001/CUSA20001",
    }, "save ids")
    s1 = sm["save/savedata_prospero/10000001/PPSA10001"]
    eq((s1["kind"], s1["uid"], s1["tid"], s1["name"], s1["n"], s1["s"]),
       ("savedata_prospero", "10000001", "PPSA10001", "Starlight Odyssey", 2, 288), "save 1 entry")
    s4 = sm["save/savedata/10000001/CUSA20001"]
    eq((s4["kind"], s4["name"], s4["n"], s4["s"]), ("savedata", "Pixel Racer", 1, 64), "PS4 save entry")
    print("[ok] saves API")

    # ---- connection tests + settings round trip ------------------------------------------------------------
    r = api("/api/test/webdav", form=[])
    eq((r["ok"], "读写权限正常" in r["message"]), (True, True), f"webdav test: {r}")
    with WD_LOCK:
        check(any(d == BASE_REMOTE for d in WD_DIRS), "webdav test should create base directory")
        check(not any("_ps5vault_test_" in d for d in WD_DIRS), "webdav test dir should be deleted")
    r = api("/api/test/telegram", form=[])
    eq(r["ok"], True, f"telegram test: {r}")
    check("@vault_test_bot" in r["message"] and "Vault Test Chat" in r["message"], "telegram test message")

    r = api("/api/settings", form=[
        ("webdav_url", WD_URL), ("webdav_dir", BASE_REMOTE), ("webdav_user", WD_USER), ("webdav_pass", ""),
        ("tg_token", ""), ("tg_chat", TG_CHAT), ("tg_api", TG_API), ("tg_proxy", ""),
        ("auth_user", ADMIN_USER), ("auth_pass", ""),
    ])
    eq(r["ok"], True, f"save settings: {r}")
    st = api("/api/status")
    eq(st["webdav"]["pass_set"], True, "blank password must preserve webdav password")
    eq(st["telegram"]["token_set"], True, "blank token must preserve telegram token")
    eq(st["telegram"]["api"], TG_API, "telegram api preserved")
    eq(st["auth"]["pass_set"], True, "blank auth password must preserve it")
    text = conf.read_text(encoding="utf-8")
    check("tg_token=123456%3ATESTTOKEN" in text, "telegram token should be stored percent-encoded")
    check("123456:TESTTOKEN" not in text, "telegram token must not be stored in clear text")
    check("webdav_pass=" + enc(WD_PASS) in text, "webdav password persisted")
    check("auth_pass=" + ADMIN_PASS in text, "auth password preserved")
    print("[ok] WebDAV + Telegram connection tests, settings preserve secrets")

    # A raw UTF-8/space path in the base WebDAV URL must be percent-encoded (not double-encoded).
    r = api("/api/settings", form=[("webdav_url", CH_BASE)])
    eq(r["ok"], True, f"save raw Chinese WebDAV base: {r}")
    r = api("/api/test/webdav", form=[])
    eq(r["ok"], True, f"WebDAV base URL with raw Chinese/space: {r}")
    st = api("/api/status")
    eq(st["webdav"]["url"], CH_BASE, "raw WebDAV URL is preserved for display")
    print("[ok] WebDAV base URL with raw Chinese + space is normalized")

    # ---- WebDAV capture backup + content-hash dedup ---------------------------------------------------------
    r = api("/api/backup/captures", form=[("ids", id_a), ("ids", id_e)])
    eq(r["ok"], True, f"start capture backup: {r}")
    j = wait_job("backup-captures")
    eq((j["state"], j["total"], j["uploaded"], j["skipped"], j["failed"]), ("done", 2, 2, 0, 0), f"job 1: {j}")
    check("speed" in j and isinstance(j["speed"], int), f"job JSON should expose upload speed: {j}")
    eq(j["bytes"], len(data_a) + len(data_e), "job 1 bytes")
    ra = named_image("Starlight Odyssey", "alpha one.jpg", data_a)
    re_ = BASE_REMOTE + "/Starlight Odyssey/clip one.mp4"
    with WD_LOCK:
        eq(WD_FILES.get(ra), data_a, "remote A")
        eq(WD_FILES.get(re_), data_e, "remote E")
        check(BASE_REMOTE + "/Starlight Odyssey" in WD_DIRS, "remote game-name dir created")
        puts = sum(1 for m, _, _ in WD_LOG if m == "PUT")
        eq(puts, 2, "PUT count after first job")
    check(any("上传完成" in line for line in j["logs"]), "job logs should report uploads")

    r = api("/api/backup/captures", form=[("ids", id_a), ("ids", id_e)])
    eq(r["ok"], True, "start repeat backup")
    j = wait_job("backup-captures")
    eq((j["state"], j["total"], j["uploaded"], j["skipped"], j["failed"]), ("done", 2, 0, 2, 0), f"job 2: {j}")
    check(any("网盘已存在相同内容" in line for line in j["logs"]), "image dedup should use its content hash")
    with WD_LOCK:
        eq(sum(1 for m, _, _ in WD_LOG if m == "PUT"), 2, "no PUT for files already on WebDAV")

    # A changed image is never mistaken for an old one just because the name and size match. It is uploaded under
    # a new hash-suffixed name, while the previous version stays in place.
    modified_same = b"\xff\xd8\xff\xe0photo-alpha-" + b"X" * 3000
    write(av / "photo/_PS5Vault/PPSA10001/alpha one.jpg", modified_same)
    r = api("/api/backup/captures", form=[("ids", id_a)])
    j = wait_job("backup-captures")
    eq((j["state"], j["total"], j["uploaded"], j["skipped"], j["failed"]), ("done", 1, 1, 0, 0),
       f"job same size but different content: {j}")
    ra_same = named_image("Starlight Odyssey", "alpha one.jpg", modified_same)
    with WD_LOCK:
        eq(WD_FILES.get(ra_same), modified_same, "changed content gets a new hash-named copy")
        eq(WD_FILES.get(ra), data_a, "old version is preserved")
        eq(sum(1 for m, _, _ in WD_LOG if m == "PUT"), 3, "PUT count after same-size changed image")

    modified_bigger = modified_same + b"Z" * 10
    write(av / "photo/_PS5Vault/PPSA10001/alpha one.jpg", modified_bigger)
    r = api("/api/backup/captures", form=[("ids", id_a)])
    j = wait_job("backup-captures")
    eq((j["state"], j["total"], j["uploaded"], j["skipped"], j["failed"]), ("done", 1, 1, 0, 0), f"job bigger: {j}")
    ra_big = named_image("Starlight Odyssey", "alpha one.jpg", modified_bigger)
    with WD_LOCK:
        eq(WD_FILES.get(ra_big), modified_bigger, "second changed image gets its own hash name")
        eq(WD_FILES.get(ra_same), modified_same, "previous version stays")
        eq(WD_FILES.get(ra), data_a, "first version stays")
        eq(sum(1 for m, _, _ in WD_LOG if m == "PUT"), 4, "PUT count after second changed image")

    # one-click "back all": all current captures
    all_ids = [it["id"] for it in api("/api/captures")["items"]]
    r = api("/api/backup/captures", form=[("ids", x) for x in all_ids])
    eq(r["ok"], True, f"start backup all: {r}")
    j = wait_job("backup-captures")
    eq((j["state"], j["total"], j["uploaded"], j["skipped"], j["failed"]), ("done", 8, 6, 2, 0), f"job all: {j}")
    expected_remote = {
        ra_big: modified_bigger,
        re_: data_e,
        named_image("Starlight Odyssey", "中文 图.png", data_b): data_b,
        named_image("Neon_ Drift_", "neon.jpg", data_c): data_c,
        BASE_REMOTE + "/Neon_ Drift_/clip2.mp4": data_f,
        named_image("PRAGMATA", "system.jpg", data_d): data_d,
        named_image("Starlight Odyssey", "中文 截图.jxr", jxr_data, True): None,
        named_image("Neon_ Drift_", "hdr only.jxr", jxr_data, True): None,
    }
    with WD_LOCK:
        jxr_g = WD_FILES.get(named_image("Starlight Odyssey", "中文 截图.jxr", jxr_data, True))
        jxr_h = WD_FILES.get(named_image("Neon_ Drift_", "hdr only.jxr", jxr_data, True))
        for path, want in expected_remote.items():
            if want is None:
                got = WD_FILES.get(path)
                check(got is not None and got.startswith(b"\xff\xd8") and got.endswith(b"\xff\xd9") and got != jxr_data,
                      f"remote JXR converted to a JPEG at {path}")
                want = got
            else:
                eq(WD_FILES.get(path), want, f"remote file {path}")
        eq(j["bytes"], len(data_b) + len(data_c) + len(data_d) + len(data_f) + len(jxr_g) + len(jxr_h),
           "backup-all bytes after JXR conversion")
        check(BASE_REMOTE + "/captures" not in WD_DIRS, "no captures/ wrapper folder")
        check(BASE_REMOTE + "/Starlight Odyssey/sub dir" not in WD_DIRS, "source subfolders are flattened")
        eq(sum(1 for m, _, _ in WD_LOG if m == "PUT"), 10, "total PUT count")
        check(WD_FILES.get(ra) == data_a and WD_FILES.get(ra_same) == modified_same,
              "hash backups keep every version instead of overwriting")

    # Same bytes under a different local name (and with a different original filename) are detected from the hash
    # suffix in the remote filename before any upload or JXR conversion.
    dup_rel = "photo/_PS5Vault/PPSA10001/duplicate of beta.jpg"
    write(av / dup_rel, data_b)
    with WD_LOCK:
        puts_before_dup = sum(1 for m, _, _ in WD_LOG if m == "PUT")
    r = api("/api/backup/captures", form=[("ids", dup_rel)])
    eq(r["ok"], True, f"start duplicate-content capture backup: {r}")
    j = wait_job("backup-captures")
    eq((j["state"], j["total"], j["uploaded"], j["skipped"], j["failed"]), ("done", 1, 0, 1, 0),
       f"same bytes under another name skipped: {j}")
    check(any("网盘已存在相同内容" in line for line in j["logs"]), "cross-name duplicate should be skipped by hash")
    with WD_LOCK:
        eq(sum(1 for m, _, _ in WD_LOG if m == "PUT"), puts_before_dup, "no PUT for cross-name duplicate")
    (av / dup_rel).unlink()

    # Backups created by 1.1-1.3 without the hash suffix are still recognized: non-JXR by the old name + size
    # rule, and JXR by its old converted name. Neither is re-uploaded under a new name.
    d_hash = named_image("PRAGMATA", "system.jpg", data_d)
    d_legacy = BASE_REMOTE + "/PRAGMATA/system.jpg"
    with WD_LOCK:
        WD_FILES.pop(d_hash)
        WD_FILES[d_legacy] = data_d
        puts_before_legacy = sum(1 for m, _, _ in WD_LOG if m == "PUT")
    r = api("/api/backup/captures", form=[("ids", id_d)])
    eq(r["ok"], True, "start legacy-named image backup")
    j = wait_job("backup-captures")
    eq((j["state"], j["total"], j["uploaded"], j["skipped"], j["failed"]), ("done", 1, 0, 1, 0),
       f"legacy name+size image skipped: {j}")
    check(any("旧备份" in line for line in j["logs"]), "legacy backup skip should be logged")
    with WD_LOCK:
        eq(WD_FILES.get(d_legacy), data_d, "legacy file is left untouched")
        check(d_hash not in WD_FILES, "no renamed copy is uploaded for a legacy match")
        eq(sum(1 for m, _, _ in WD_LOG if m == "PUT"), puts_before_legacy, "no PUT for legacy match")

    g_hash = named_image("Starlight Odyssey", "中文 截图.jxr", jxr_data, True)
    g_legacy = BASE_REMOTE + "/Starlight Odyssey/中文 截图.jpg"
    legacy_jpeg = b"\xff\xd8old-backup\xff\xd9"
    with WD_LOCK:
        WD_FILES.pop(g_hash)
        WD_FILES[g_legacy] = legacy_jpeg
        puts_before_legacy = sum(1 for m, _, _ in WD_LOG if m == "PUT")
    r = api("/api/backup/captures", form=[("ids", id_g)])
    eq(r["ok"], True, "start legacy-named JXR backup")
    j = wait_job("backup-captures")
    eq((j["state"], j["total"], j["uploaded"], j["skipped"], j["failed"]), ("done", 1, 0, 1, 0),
       f"legacy converted JXR skipped: {j}")
    with WD_LOCK:
        eq(WD_FILES.get(g_legacy), legacy_jpeg, "legacy JXR output is left untouched")
        check(g_hash not in WD_FILES, "legacy JXR match must not be converted/uploaded again")
        eq(sum(1 for m, _, _ in WD_LOG if m == "PUT"), puts_before_legacy, "no PUT for legacy JXR match")
    r = api("/api/backup/captures", form=[])
    eq(r["ok"], False, "empty capture selection should fail")
    print("[ok] WebDAV capture backup: hash-named images, fast content dedup, legacy backups, videos by name+size")

    # ---- WebDAV save backup -------------------------------------------------------------------------------
    save_ids = list(sm)
    archive_prefix = {
        "PPSA10001": BASE_REMOTE + "/saves/10000001/savedata_prospero/PPSA10001/",
        "PPSA10002": BASE_REMOTE + "/saves/10000001/savedata_prospero/PPSA10002/",
        "CUSA20001": BASE_REMOTE + "/saves/10000001/savedata/CUSA20001/",
    }
    def archives_for(tid):
        prefix = archive_prefix[tid]
        with WD_LOCK:
            return {k[len(prefix):]: v for k, v in WD_FILES.items()
                    if k.startswith(prefix) and "/" not in k[len(prefix):]}

    def check_archive(tid, name, blob):
        check(re.fullmatch(rf"{re.escape(tid)}_[0-9a-f]{{16}}_\d{{8}}_\d{{6}}\.zip", name) is not None,
              f"archive name format: {name}")
        root = {"PPSA10001": save_p1, "PPSA10002": save_p2, "CUSA20001": save_p4}[tid]
        expected = {}
        for path_obj in sorted(root.rglob("*")):
            if path_obj.is_file():
                expected[path_obj.relative_to(root).as_posix()] = path_obj.read_bytes()
        try:
            zf = zipfile.ZipFile(io.BytesIO(blob))
        except zipfile.BadZipFile as e:
            raise AssertionError(f"invalid ZIP archive {name}: {e}")
        with zf:
            eq(zf.testzip(), None, f"ZIP CRC check {name}")
            got = {}
            for info in zf.infolist():
                check((info.flag_bits & 0x1) == 0, f"archive must not be encrypted: {info.filename}")
                eq(info.compress_type, zipfile.ZIP_DEFLATED, f"DEFLATE compression for {info.filename}")
                got[info.filename] = zf.read(info.filename)
            eq(got, expected, f"archive contents for {tid}")

    with WD_LOCK:
        puts_before_saves = sum(1 for m, _, _ in WD_LOG if m == "PUT")
    r = api("/api/backup/saves", form=[("ids", x) for x in save_ids])
    eq(r["ok"], True, f"start save backup: {r}")
    j = wait_job("backup-saves")
    eq((j["state"], j["total"], j["uploaded"], j["skipped"], j["failed"]),
       ("done", 3, 3, 0, 0), f"save job: {j}")
    check("speed" in j and isinstance(j["speed"], int), f"job JSON should expose upload speed: {j}")
    archived = {}
    for tid in archive_prefix:
        arch = archives_for(tid)
        eq(len(arch), 1, f"one ZIP archive for {tid}: {list(arch)}")
        name, blob = next(iter(arch.items()))
        check_archive(tid, name, blob)
        archived[tid] = (name, blob)
    eq(j["bytes"], sum(len(blob) for _, blob in archived.values()), "save job bytes = ZIP archive bytes")
    with WD_LOCK:
        eq(sum(1 for m, _, _ in WD_LOG if m == "PUT"), puts_before_saves + 3, "one PUT per save archive")
        check(not any("sce_sdmemory" in k and k.startswith(BASE_REMOTE + "/saves/") for k in WD_FILES),
              "save files must be stored as archives, not as loose files")
        check(not any(k.startswith(BASE_REMOTE + "/saves/10000001/savedata_prospero/PPSA10001/2026")
                      for k in WD_FILES), "no stray unarchived save files")

    # Unchanged content is skipped by the hash in the archive name, even when mtimes changed.
    old_arch_10002 = archives_for("PPSA10002")
    os.utime(save_p2 / "sce_sdmemory/data.bin", (1700000000, 1700000000))
    r = api("/api/backup/saves", form=[("ids", "save/savedata_prospero/10000001/PPSA10002")])
    eq(r["ok"], True, "start same-content save backup")
    j = wait_job("backup-saves")
    eq((j["state"], j["total"], j["uploaded"], j["skipped"], j["failed"]), ("done", 1, 0, 1, 0),
       f"same-content save skipped: {j}")
    eq(archives_for("PPSA10002"), old_arch_10002, "mtime-only change must not create a new archive")
    with WD_LOCK:
        eq(sum(1 for m, _, _ in WD_LOG if m == "PUT"), puts_before_saves + 3, "no PUT for duplicate save")

    r = api("/api/settings", form=[("save_keep", "101")])
    eq(r["ok"], False, "save_keep above 100 must be rejected")
    r = api("/api/settings", form=[("save_keep", "1"), ("save_prompt", "1")])
    eq(r["ok"], True, f"enable save retention prompt: {r}")
    eq(api("/api/status")["save_settings"], {"keep": 1, "prompt": True}, "save retention settings stored")

    first_10001 = archived["PPSA10001"][0]
    write(save_p1 / "sce_sdmemory/data.bin", b"S2-" + b"2" * 254)
    r = api("/api/backup/saves", form=[("ids", "save/savedata_prospero/10000001/PPSA10001")])
    eq(r["ok"], True, "start save backup that needs confirmation")
    jc = wait_job_state("backup-saves", "confirm")
    check(jc["running"] and jc["confirm"]["id"] > 0, f"job should wait for confirmation: {jc}")
    eq(jc["confirm"]["archives"], [first_10001], "confirmation lists the oldest archive")
    check("Starlight Odyssey" in jc["confirm"]["message"] and "是否删除" in jc["confirm"]["message"],
          f"prompt names the game and asks for deletion: {jc['confirm']}")
    r = api("/api/job/confirm", form=[("id", str(jc["confirm"]["id"] + 12345)), ("answer", "0")])
    eq(r["ok"], False, "stale confirmation id must be rejected")
    eq(api("/api/job")["state"], "confirm", "job keeps waiting after rejected confirmation")
    r = api("/api/job/confirm", form=[("id", str(jc["confirm"]["id"])), ("answer", "0")])
    eq(r["ok"], True, f"decline deletion: {r}")
    j = wait_job("backup-saves")
    eq((j["state"], j["total"], j["uploaded"], j["skipped"], j["failed"]), ("done", 1, 1, 0, 0),
       f"declined deletion still uploads: {j}")
    check(any("选择保留旧存档" in line for line in j["logs"]), "decline decision should be logged")
    arch = archives_for("PPSA10001")
    eq(len(arch), 2, "declining keeps old archive and adds the new one")
    check(first_10001 in arch, "old archive kept after declining")
    second_10001 = next(n for n in arch if n != first_10001)
    check_archive("PPSA10001", second_10001, arch[second_10001])
    archived["PPSA10001"] = (second_10001, arch[second_10001])

    write(save_p1 / "sce_sdmemory/data.bin", b"S3-" + b"3" * 254)
    r = api("/api/backup/saves", form=[("ids", "save/savedata_prospero/10000001/PPSA10001")])
    eq(r["ok"], True, "start save backup that will delete old archives")
    jc = wait_job_state("backup-saves", "confirm")
    eq(set(jc["confirm"]["archives"]), {first_10001, second_10001}, "both old archives listed oldest first")
    r = api("/api/job/confirm", form=[("id", str(jc["confirm"]["id"])), ("answer", "1")])
    eq(r["ok"], True, f"confirm deletion: {r}")
    j = wait_job("backup-saves")
    eq((j["state"], j["total"], j["uploaded"], j["skipped"], j["failed"]), ("done", 1, 1, 0, 0),
       f"confirmed deletion job: {j}")
    check("删除旧存档 2 个" in j["message"], f"job summary reports deleted archives: {j['message']}")
    arch = archives_for("PPSA10001")
    eq(len(arch), 1, "keep limit 1 leaves only the new archive")
    check(first_10001 not in arch and second_10001 not in arch, "only oldest archives are removed")
    third_10001 = next(iter(arch))
    check_archive("PPSA10001", third_10001, arch[third_10001])
    with WD_LOCK:
        check(not any(first_10001 in k or second_10001 in k for k in WD_FILES), "deleted archives removed from WebDAV")

    r = api("/api/settings", form=[("save_keep", "1"), ("save_prompt", "0")])
    eq(r["ok"], True, f"disable save retention prompt: {r}")
    write(save_p1 / "sce_sdmemory/data.bin", b"S4-" + b"4" * 254)
    r = api("/api/backup/saves", form=[("ids", "save/savedata_prospero/10000001/PPSA10001")])
    eq(r["ok"], True, "start save backup with prompt disabled")
    j = wait_job("backup-saves")
    eq((j["state"], j["total"], j["uploaded"], j["skipped"], j["failed"]), ("done", 1, 1, 0, 0),
       f"automatic deletion job: {j}")
    check(any("已删除旧存档" in line for line in j["logs"]), "automatic deletion should be logged")
    arch = archives_for("PPSA10001")
    eq(len(arch), 1, "automatic cleanup enforces keep limit")
    check(third_10001 not in arch, "automatic cleanup removed the oldest archive")

    r = api("/api/settings", form=[("save_keep", "0"), ("save_prompt", "1")])
    eq(r["ok"], True, "disable save retention limit")
    write(save_p1 / "sce_sdmemory/data.bin", b"S5-" + b"5" * 254)
    r = api("/api/backup/saves", form=[("ids", "save/savedata_prospero/10000001/PPSA10001")])
    eq(r["ok"], True, "start save backup with unlimited retention")
    j = wait_job("backup-saves")
    eq((j["state"], j["total"], j["uploaded"], j["skipped"], j["failed"]), ("done", 1, 1, 0, 0),
       f"unlimited retention job: {j}")
    eq(len(archives_for("PPSA10001")), 2, "keep=0 never deletes old archives and does not prompt")
    print("[ok] WebDAV save backup: unencrypted DEFLATE ZIPs, timestamp+hash names, dedupe by hash, retention prompt")

    # ---- Telegram -----------------------------------------------------------------------------------------
    with TG_LOCK:
        uploads_before = len(TG_UPLOADS)
    send_ids = [id_a, id_e, id_b, id_g]
    r = api("/api/telegram", form=[("ids", x) for x in send_ids])
    eq(r["ok"], True, f"start telegram: {r}")
    j = wait_job("telegram")
    sent_bytes = len(modified_bigger) + len(data_e) + len(data_b) + len(jxr_data)
    eq((j["state"], j["total"], j["uploaded"], j["failed"], j["bytes"]), ("done", 4, 4, 0, sent_bytes), f"tg job: {j}")
    with TG_LOCK:
        uploads = TG_UPLOADS[uploads_before:]
    eq(len(uploads), 4, "telegram upload count")
    by_name = {u["file"]["filename"]: u for u in uploads}
    eq(set(by_name), {"alpha one.jpg", "clip one.mp4", "中文 图.png", "中文 截图.jpg"}, "telegram filenames")
    ph = by_name["alpha one.jpg"]
    eq((ph["method"], ph["file"]["field"], ph["file"]["data"]), ("sendPhoto", "photo", modified_bigger), "tg photo A")
    eq(ph["fields"].get("chat_id"), TG_CHAT, "tg chat id")
    check("Starlight Odyssey" in ph["fields"].get("caption", "") and "alpha one.jpg" in ph["fields"].get("caption", ""),
          "tg caption A")
    pp = by_name["中文 图.png"]
    eq((pp["method"], pp["file"]["data"]), ("sendPhoto", data_b), "tg PNG B")
    pv = by_name["clip one.mp4"]
    eq((pv["method"], pv["file"]["field"], pv["file"]["data"]), ("sendVideo", "video", data_e), "tg video E")
    eq(pv["fields"].get("supports_streaming"), "true", "tg video streaming flag")
    check("Starlight Odyssey" in pv["fields"].get("caption", ""), "tg caption video")
    pj = by_name["中文 截图.jpg"]
    eq((pj["method"], pj["file"]["field"]), ("sendPhoto", "photo"), "tg JXR G is converted and sent as a photo")
    check(pj["file"]["data"].startswith(b"\xff\xd8") and pj["file"]["data"].endswith(b"\xff\xd9"),
          "tg JXR upload is a JPEG, not the raw .jxr bytes")
    check("Starlight Odyssey" in pj["fields"].get("caption", ""), "tg caption JXR")
    st = api("/api/status")
    eq(st["sent"], 4, "sent counter after telegram job")
    print("[ok] Telegram: photo, PNG, JXR→JPEG, video multipart uploads with captions and chat id")

    # ---- delete --------------------------------------------------------------------------------------------
    r = api("/api/delete", form=[("ids", id_d), ("ids", id_b), ("ids", id_g)])
    eq((r["ok"], r["deleted"], r["failed"]), (True, 3, 0), f"delete: {r}")
    check(not (av / "photo/NPXS40087/PPSA02530/system.jpg").exists(), "D file deleted")
    check(not (av / "photo/_PS5Vault/PPSA10001/sub dir/中文 图.png").exists(), "B file deleted")
    check(not (av / "photo/_PS5Vault/PPSA10001/sub dir/中文 截图.jxr").exists(), "G JXR file deleted")
    check(not (av / "thumbnails/photo/_PS5Vault/PPSA10001/sub dir/中文 截图.jxr.jxr").exists(),
          "G .jxr.jxr thumbnail deleted")
    check((av / "photo/_PS5Vault/PPSA10001/alpha one.jpg").exists(), "other file kept")
    caps = api("/api/captures")
    eq({it["id"] for it in caps["items"]}, {id_a, id_c, id_e, id_f, id_h}, "capture ids after delete")
    games = {g["id"]: g for g in caps["games"]}
    eq(set(games), {"PPSA10001", "PPSA10002"}, "games after delete")
    eq((games["PPSA10001"]["p"], games["PPSA10001"]["v"]), (1, 1), "counts after delete")
    eq((games["PPSA10002"]["p"], games["PPSA10002"]["v"]), (2, 1), "counts after delete 2")
    st = api("/api/status")
    eq((st["photos"], st["videos"], st["saves"]), (3, 2, 3), "status counts after delete")
    code, _, _ = get_bytes("/f/" + q_b)
    eq(code, 404, "deleted file must be gone")
    code, _, _ = get_bytes("/t/" + q_g)
    eq(code, 404, "deleted JXR thumbnail must be gone")
    code, _, _ = get_bytes("/v/" + q_g)
    eq(code, 404, "deleted JXR photo preview must be gone")
    r = api("/api/delete", form=[("ids", id_b)])
    eq((r["ok"], r["deleted"], r["failed"]), (False, 0, 1), f"deleting missing file: {r}")
    r = api("/api/delete", form=[])
    eq(r["ok"], False, "empty delete selection")
    print("[ok] delete: multi-select delete, thumbnail cleanup, scan refresh, missing file error")

    # ---- disable login and confirm access changes ----------------------------------------------------------
    r = api("/api/settings", form=[("clear_auth_pass", "1")])
    eq(r["ok"], True, f"clear auth: {r}")
    st = api("/api/status", auth=None)
    eq(st["auth"]["pass_set"], False, "auth disabled")
    code, _, _ = raw_request("GET", "/", auth=None)
    eq(code, 200, "page accessible after login disabled")
    code, _ = raw_request("POST", "/api/delete", form=[("ids", id_c)], action=False)[:2]
    eq(code, 403, "CSRF token still required after auth disabled")
    print("[ok] login can be disabled; CSRF still enforced")

    # ---- summary -------------------------------------------------------------------------------------------
    print("ALL HOST E2E TESTS PASSED")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except AssertionError as e:
        print("TEST FAILURE:", e)
        proc = globals().get("SERVER_PROC")
        if proc is not None and proc.poll() is not None:
            log = globals().get("SERVER_LOG")
            print("server exited with", proc.returncode)
        raise
