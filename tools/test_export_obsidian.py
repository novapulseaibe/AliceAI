"""python3 tools/test_export_obsidian.py"""
import json
import tempfile
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

from export_obsidian import export

NOTES = [{"id": "20261202T143205-ab12", "recorded_at": 1796221925, "status": "done", "title": "A/B : test?",
          "tags": ["x"], "tasks": [{"text": "Écrire", "due": "", "done": True}]},
         {"id": "20261203T090000-cd34", "recorded_at": 0, "status": "pending", "title": "", "tags": [], "tasks": []}]


class Device(BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path == "/api/notes":
            body = json.dumps(NOTES).encode()
        elif self.path.endswith("/audio"):
            body = b"RIFF"
        else:
            body = "# A/B\n\n## Tâches\n- [ ] Écrire\n".encode()
        self.send_response(200)
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, *a):
        pass


server = ThreadingHTTPServer(("127.0.0.1", 0), Device)
threading.Thread(target=server.serve_forever, daemon=True).start()
url = f"http://127.0.0.1:{server.server_port}"
with tempfile.TemporaryDirectory() as d:
    assert export(url, "pw", d) == (1, 2)
    md = next(Path(d).glob("*.md"))
    assert "A B test (" in md.name
    assert "- [x] Écrire" in md.read_text() and "![[20261202T143205-ab12.wav]]" in md.read_text()
    assert len(list((Path(d) / "audio").glob("*.wav"))) == 2   # the pending idea is backed up too
    md.write_text("mes notes")
    assert export(url, "pw", d) == (0, 2) and md.read_text() == "mes notes"   # never overwritten
server.shutdown()
print("OK")
