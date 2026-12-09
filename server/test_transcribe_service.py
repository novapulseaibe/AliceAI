"""Self-check, no real API: python3 test_transcribe_service.py  (needs requirements.txt)
Fake OpenAI and Anthropic servers run locally; the service is called through FastAPI's TestClient."""
import json, os, threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

TRANSCRIPT = {"text": "Il faut que je relise le contrat avant vendredi."}
CLAUDE = {"text": json.dumps({"titre": "Relire le contrat", "resume": "Relecture avant vendredi.", "tags": ["contrat"],
    "taches": [{"texte": "Relire le contrat", "echeance": "2026-12-04"}, {"texte": "x", "echeance": "pas une date"}, {"texte": " ", "echeance": None}],
    "rdv": [{"texte": "Appel client", "date": "2026-12-05", "heure": "9h"}, {"texte": "sans date", "date": "demain", "heure": None}]})}
seen = {}

class Fake(BaseHTTPRequestHandler):
    def do_POST(self):
        body = self.rfile.read(int(self.headers["Content-Length"]))
        if self.path == "/v1/audio/transcriptions":
            seen["openai_auth"] = self.headers["Authorization"]
            seen["openai_body"] = body
            code, out = (500, {}) if seen.get("fail_openai") else (200, TRANSCRIPT if not seen.get("silence") else {"text": "  "})
        elif self.path == "/v1/chat/completions":
            seen["chat_auth"] = self.headers["Authorization"]
            seen["chat_json_mode"] = json.loads(body)["response_format"] == {"type": "json_object"}
            code, out = (500, {}) if seen.get("fail_claude") else (200, {"choices": [{"message": {"content": CLAUDE["text"]}}]})
        else:
            seen["anthropic_key"] = self.headers["x-api-key"]
            seen["system"] = json.loads(body)["system"]
            code, out = (500, {}) if seen.get("fail_claude") else (200, {"content": [CLAUDE]})
        data = json.dumps(out).encode()
        self.send_response(code); self.send_header("Content-Length", str(len(data))); self.end_headers(); self.wfile.write(data)
    def log_message(self, *a): pass

srv = ThreadingHTTPServer(("127.0.0.1", 0), Fake)
threading.Thread(target=srv.serve_forever, daemon=True).start()
base = f"http://127.0.0.1:{srv.server_port}"
os.environ.update(DEVICE_TOKEN="tok", OPENAI_API_KEY="sk-o", ANTHROPIC_API_KEY="sk-a", OPENAI_BASE=base, ANTHROPIC_BASE=base)

from fastapi.testclient import TestClient
from transcribe_service import app, assemble, calendar_hint
c = TestClient(app)
H = {"Authorization": "Bearer tok"}
files = lambda: {"audio": ("a.wav", b"RIFF" + b"\0" * 100, "audio/wav")}
data = {"id": "20261203T073622-ebb4", "recorded_at": "2026-12-03T07:36:22Z"}

# auth: 401 before anything else, even with a malformed body
assert c.post("/webhook/aliceai").status_code == 401
assert c.post("/webhook/aliceai", headers={"Authorization": "Bearer nope"}, data=data, files=files()).status_code == 401
# bad id / no audio
assert c.post("/webhook/aliceai", headers=H, data={"id": "../x"}, files=files()).status_code == 400
assert c.post("/webhook/aliceai", headers=H, data=data).status_code == 400

# happy path
r = c.post("/webhook/aliceai", headers=H, data=data, files=files())
assert r.status_code == 200, r.text
j = r.json()
assert j["id"] == data["id"] and j["titre"] == "Relire le contrat" and j["texte"] == TRANSCRIPT["text"]
assert j["taches"] == [{"texte": "Relire le contrat", "echeance": "2026-12-04"}, {"texte": "x", "echeance": None}], j["taches"]
assert j["rdv"] == [{"texte": "Appel client", "date": "2026-12-05", "heure": None}], j["rdv"]
assert seen["openai_auth"] == "Bearer sk-o" and seen["anthropic_key"] == "sk-a"
assert b'name="language"' in seen["openai_body"] and b"gpt-4o-mini-transcribe" in seen["openai_body"]
assert "jeudi 2026-12-03" in seen["system"] and "vendredi 2026-12-04" in seen["system"]

# no Anthropic key: OpenAI chat does the structuring, same result
del os.environ["ANTHROPIC_API_KEY"]
j2 = c.post("/webhook/aliceai", headers=H, data=data, files=files()).json()
assert j2 == j and seen["chat_auth"] == "Bearer sk-o" and seen["chat_json_mode"]
os.environ["ANTHROPIC_API_KEY"] = "sk-a"

# Claude down: the note is kept with a fallback title
seen["fail_claude"] = True
j = c.post("/webhook/aliceai", headers=H, data=data, files=files()).json()
assert j["titre"] == TRANSCRIPT["text"][:60] and j["tags"] == [] and j["texte"] == TRANSCRIPT["text"]
seen["fail_claude"] = False

# silence: "Note vide", Claude not needed
seen["silence"] = True
j = c.post("/webhook/aliceai", headers=H, data=data, files=files()).json()
assert j["titre"] == "Note vide" and j["texte"] == ""
seen["silence"] = False

# transcription down: 502 so the device keeps the idea pending
seen["fail_openai"] = True
assert c.post("/webhook/aliceai", headers=H, data=data, files=files()).status_code == 502

# weekday lookups the model must not compute itself (2026-12-03 is a Thursday)
h = calendar_hint("2026-12-03T12:00:00Z")
assert h.startswith("jeudi 2026-12-03") and "vendredi 2026-12-04" in h and "lundi 2026-12-07" in h
assert "lundi" in calendar_hint("")   # unusable date: still a calendar, from today

# garbage from Claude never raises
assert assemble("id1", "bonjour", "pas du json")["titre"] == "bonjour"
print("OK")
