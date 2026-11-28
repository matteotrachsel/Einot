#!/usr/bin/env python3
"""Test-Server, der die Spotify-Accounts- und Web-API nachbildet (nur die von der Box
genutzten Teile). Damit laesst sich die Spotify-Steuerung ohne Konto und ohne Internet
pruefen.

  python3 mock_spotify.py --port 9200
  MB_SIM_SPOTIFY_API=http://127.0.0.1:9200/v1 MB_SIM_SPOTIFY_ACCOUNTS=http://127.0.0.1:9200 ./musikbox_sim

Login in der Weboberflaeche: Client-ID beliebig, "Mit Spotify verbinden" oeffnet
http://127.0.0.1:9200/authorize?... ; der Server leitet sofort auf die Callback-Adresse
mit code=... weiter. Diese Adresse in die Box einfuegen.
Alle Anfragen werden in mock_spotify.log protokolliert.
"""
import argparse
import base64
import hashlib
import json
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlparse

DEVICE = {"id": "sim-device-1", "name": "Musikbox", "type": "Speaker"}
lock = threading.Lock()
challenges = {}          # code -> code_challenge
tokens = {"access": set(), "refresh": set()}
player = {"active": False, "playing": False, "context": None, "item": None, "base_ms": 0, "since": 0.0, "shuffle": False}
LOG = open("mock_spotify.log", "a", buffering=1)


def progress():
    if player["playing"]:
        return player["base_ms"] + int((time.time() - player["since"]) * 1000)
    return player["base_ms"]


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def _send(self, code, obj=None, headers=None):
        body = b"" if obj is None else json.dumps(obj).encode()
        self.send_response(code)
        for k, v in (headers or {}).items():
            self.send_header(k, v)
        if obj is not None:
            self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def _body(self):
        n = int(self.headers.get("Content-Length") or 0)
        return self.rfile.read(n).decode() if n else ""

    def _auth_ok(self):
        auth = self.headers.get("Authorization", "")
        return auth.startswith("Bearer ") and auth[7:] in tokens["access"]

    def _log(self, body=""):
        LOG.write(f"{self.command} {self.path} {body}\n")

    def do_GET(self):
        u = urlparse(self.path)
        q = parse_qs(u.query)
        self._log()
        if u.path == "/authorize":
            code = "code-" + str(int(time.time() * 1000))
            with lock:
                challenges[code] = q.get("code_challenge", [""])[0]
            target = q["redirect_uri"][0] + "?code=" + code + "&state=" + q.get("state", [""])[0]
            return self._send(302, None, {"Location": target})
        if not self._auth_ok():
            return self._send(401, {"error": {"status": 401, "message": "The access token expired"}})
        if u.path == "/v1/me/player/devices":
            dev = dict(DEVICE, is_active=player["active"])
            return self._send(200, {"devices": [dev]})
        if u.path == "/v1/me/player":
            with lock:
                if not player["active"]:
                    return self._send(204)
                return self._send(200, {
                    "device": dict(DEVICE, is_active=True), "is_playing": player["playing"],
                    "progress_ms": progress(), "shuffle_state": player["shuffle"],
                    "context": {"uri": player["context"]} if player["context"] else None,
                    "item": {"uri": player["item"]} if player["item"] else None})
        return self._send(404, {"error": {"status": 404, "message": "not found"}})

    def do_POST(self):
        u = urlparse(self.path)
        body = self._body()
        self._log(body)
        if u.path == "/api/token":
            f = {k: v[0] for k, v in parse_qs(body).items()}
            if f.get("grant_type") == "authorization_code":
                with lock:
                    challenge = challenges.pop(f.get("code", ""), None)
                verifier = f.get("code_verifier", "")
                calc = base64.urlsafe_b64encode(hashlib.sha256(verifier.encode()).digest()).rstrip(b"=").decode()
                if challenge is None or calc != challenge:
                    return self._send(400, {"error": "invalid_grant", "error_description": "PKCE-Pruefung fehlgeschlagen"})
            elif f.get("grant_type") == "refresh_token":
                if f.get("refresh_token") not in tokens["refresh"]:
                    return self._send(400, {"error": "invalid_grant", "error_description": "Refresh token revoked"})
            else:
                return self._send(400, {"error": "unsupported_grant_type"})
            access = "at-" + str(time.time())
            refresh = "rt-" + str(time.time())
            with lock:
                tokens["access"].add(access)
                tokens["refresh"].add(refresh)
            return self._send(200, {"access_token": access, "token_type": "Bearer", "expires_in": 3600, "refresh_token": refresh})
        if not self._auth_ok():
            return self._send(401, {"error": {"status": 401}})
        if u.path in ("/v1/me/player/next", "/v1/me/player/previous"):
            return self._send(204)
        return self._send(404, {"error": {"status": 404}})

    def do_PUT(self):
        u = urlparse(self.path)
        q = parse_qs(u.query)
        body = self._body()
        self._log(body)
        if not self._auth_ok():
            return self._send(401, {"error": {"status": 401}})
        dev = q.get("device_id", [DEVICE["id"]])[0]
        if dev != DEVICE["id"]:
            return self._send(404, {"error": {"status": 404, "message": "Device not found"}})
        with lock:
            if u.path == "/v1/me/player/play":
                data = json.loads(body) if body.strip() else {}
                if "context_uri" in data:
                    player["context"] = data["context_uri"]
                    player["item"] = data.get("offset", {}).get("uri") or data["context_uri"].replace("album", "track") + "-1"
                    player["base_ms"] = data.get("position_ms", 0)
                elif "uris" in data:
                    player["context"] = None
                    player["item"] = data["uris"][0]
                    player["base_ms"] = data.get("position_ms", 0)
                elif not player["active"]:
                    return self._send(404, {"error": {"status": 404, "reason": "NO_ACTIVE_DEVICE"}})
                else:
                    player["base_ms"] = progress()  # Fortsetzen
                player["active"] = True
                player["playing"] = True
                player["since"] = time.time()
                return self._send(204)
            if u.path == "/v1/me/player/pause":
                player["base_ms"] = progress()
                player["playing"] = False
                return self._send(204)
            if u.path == "/v1/me/player/shuffle":
                player["shuffle"] = q.get("state", ["false"])[0] == "true"
                return self._send(204)
        return self._send(404, {"error": {"status": 404}})


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", type=int, default=9200)
    ap.add_argument("--device", default="Musikbox", help="Geraetename, wie ihn die Box sucht")
    a = ap.parse_args()
    DEVICE["name"] = a.device
    print(f"Spotify-Testserver auf http://127.0.0.1:{a.port} (Geraet '{a.device}')")
    ThreadingHTTPServer(("127.0.0.1", a.port), Handler).serve_forever()
