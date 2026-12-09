#!/usr/bin/env python3
"""Local stand-in for the n8n webhook (same contract, see server/README.md). For device tests only:
no transcription, it answers a canned note. Usage: MOCK_TOKEN=test-token python3 server/mock_webhook.py [port]"""
import json, os, re, sys, time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

TOKEN = os.environ.get("MOCK_TOKEN", "test-token")
DELAY = float(os.environ.get("MOCK_DELAY", "0"))

class H(BaseHTTPRequestHandler):
    def reply(self, code, obj=None):
        body = json.dumps(obj).encode() if obj is not None else b""
        self.send_response(code)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_POST(self):
        n = int(self.headers.get("Content-Length", "0"))
        data = self.rfile.read(n)
        if self.path != "/webhook/aliceai":
            return self.reply(404)
        if self.headers.get("Authorization") != f"Bearer {TOKEN}":
            print("401 bad token", flush=True)
            return self.reply(401)
        m = re.search(rb'name="id"\r\n\r\n([^\r]+)\r\n', data)
        rec = re.search(rb'name="recorded_at"\r\n\r\n([^\r]*)\r\n', data)
        if not m or b'name="audio"' not in data:
            return self.reply(400)
        nid = m.group(1).decode()
        print(f"200 id={nid} recorded_at={rec.group(1).decode() if rec else '?'} bytes={n}", flush=True)
        time.sleep(DELAY)
        self.reply(200, {"id": nid, "titre": "Idée de test", "resume": "Note de test renvoyée par le mock.",
                         "tags": ["test", "mock"], "texte": "Texte transcrit de démonstration.",
                         "taches": [{"texte": "Relire la note de test", "echeance": time.strftime("%Y-%m-%d", time.localtime(time.time() + 86400))},
                                    {"texte": "Vérifier le viewer sur le téléphone", "echeance": None}],
                         "rdv": [{"texte": "Démo AliceAI", "date": time.strftime("%Y-%m-%d", time.localtime(time.time() + 2 * 86400)), "heure": "14:30"},
                                 {"texte": "Anniversaire de test", "date": time.strftime("%Y-%m-%d", time.localtime(time.time() + 5 * 86400)), "heure": None}]})

    def log_message(self, *a):
        pass

if __name__ == "__main__":
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 8787
    ThreadingHTTPServer(("0.0.0.0", port), H).serve_forever()
