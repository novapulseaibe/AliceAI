"""Self-check, no real Google: python3 test_agenda_sync.py  (needs requirements.txt). A fake Google Calendar runs locally."""
import json, os, threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlparse, parse_qs

G = {"events": {}, "next": 1, "fail": False, "creates": 0, "token_form": None}   # id -> google event

class Fake(BaseHTTPRequestHandler):
    def reply(self, code, out):
        data = json.dumps(out).encode()
        self.send_response(code); self.send_header("Content-Length", str(len(data))); self.end_headers(); self.wfile.write(data)
    def do_POST(self):
        body = self.rfile.read(int(self.headers["Content-Length"]))
        if self.path == "/token":
            G["token_form"] = body.decode()
            return self.reply(200, {"access_token": "at-1"})
        assert self.headers["Authorization"] == "Bearer at-1"
        assert self.path.startswith("/calendars/primary/events")
        G["creates"] += 1
        ev = json.loads(body); ev["id"] = f"g{G['next']}"; G["next"] += 1
        G["events"][ev["id"]] = ev
        self.reply(200, {"id": ev["id"]})
    def do_GET(self):
        assert self.headers["Authorization"] == "Bearer at-1"
        u = urlparse(self.path)
        if G["fail"]: return self.reply(500, {})
        if u.path == "/calendars/primary/events":
            q = parse_qs(u.query)
            assert q["showDeleted"] == ["true"] and q["singleEvents"] == ["true"] and q["timeMin"][0].startswith("2026-12-13T00:00:00+01:00"), q
            return self.reply(200, {"items": [e for e in G["events"].values() if not e.get("hidden")]})
        gid = u.path.rsplit("/", 1)[1]
        self.reply(200, G["events"][gid]) if gid in G["events"] else self.reply(404, {})
    def log_message(self, *a): pass

srv = ThreadingHTTPServer(("127.0.0.1", 0), Fake)
threading.Thread(target=srv.serve_forever, daemon=True).start()
base = f"http://127.0.0.1:{srv.server_port}"
os.environ.update(DEVICE_TOKEN="tok", OPENAI_API_KEY="x", GOOGLE_API_BASE=base, GOOGLE_TOKEN_URL=base + "/token")

from fastapi.testclient import TestClient
from transcribe_service import app
c = TestClient(app)
H = {"Authorization": "Bearer tok"}
K1, K2, K3 = "20261213T090000-ab12.0", "20261213T090000-ab12.1", "20261214T090000-cd34.0"
def sync(events, **kw):
    return c.post("/agenda/sync", headers=H, json={"from": "2026-12-13", "to": "2027-01-12", "events": events, **kw})
def ev(key, titre, date, heure=None, gid=""):
    return {"key": key, "titre": titre, "date": date, "heure": heure, "gid": gid}

# auth first, then config, then body
assert c.post("/agenda/sync").status_code == 401
assert sync([]).status_code == 501
os.environ.update(GOOGLE_CLIENT_ID="cid", GOOGLE_CLIENT_SECRET="sec", GOOGLE_REFRESH_TOKEN="rt")
assert c.post("/agenda/sync", headers=H, content=b"nope").status_code == 400
assert c.post("/agenda/sync", headers=H, json={"from": "2026-12-13", "to": "2028-12-13", "events": []}).status_code == 400   # window too wide
assert sync([ev(K1, "Hors fenetre", "2027-03-01")]).status_code == 400
assert sync([ev("../x", "Mauvaise cle", "2026-12-20")]).json()["links"] == []   # invalid entries are ignored
assert "refresh_token=rt" in G["token_form"] and "client_secret=sec" in G["token_form"]

# create: timed (1 h, Paris) and all-day; nothing but title + time + our key is written
j = sync([ev(K1, "Dentiste", "2026-12-20", "14:30"), ev(K2, "Anniversaire Léa", "2026-12-21")]).json()
assert [l["key"] for l in j["links"]] == [K1, K2] and j["updates"] == [] and j["gone"] == [] and j["inbound"] == [], j
g1, g2 = G["events"][j["links"][0]["gid"]], G["events"][j["links"][1]["gid"]]
assert g1["summary"] == "Dentiste" and g1["start"] == {"dateTime": "2026-12-20T14:30:00", "timeZone": "Europe/Paris"}
assert g1["end"]["dateTime"] == "2026-12-20T15:30:00" and g1["extendedProperties"]["private"]["aliceai"] == K1
assert g2["start"] == {"date": "2026-12-21"} and g2["end"] == {"date": "2026-12-22"}
assert set(g1) == {"summary", "start", "end", "extendedProperties", "id"}, set(g1)   # no description/location/attendees

# reply lost: the device resends without gid, the existing event is adopted, no duplicate
n = G["creates"]
j2 = sync([ev(K1, "Dentiste", "2026-12-20", "14:30")]).json()
assert j2["links"] == [j["links"][0]] and G["creates"] == n and j2["updates"] == []
gid1, gid2 = j["links"][0]["gid"], j["links"][1]["gid"]

# nothing changed: quiet
assert sync([ev(K1, "Dentiste", "2026-12-20", "14:30", gid1), ev(K2, "Anniversaire Léa", "2026-12-21", None, gid2)]).json() == {"links": [], "updates": [], "gone": [], "inbound": []}

# Google edited (title + hour, sent in UTC): Google wins, converted to Paris time
g1["summary"] = "Dentiste (reporté)"; g1["start"] = {"dateTime": "2026-12-20T16:00:00Z"}
j = sync([ev(K1, "Dentiste", "2026-12-20", "14:30", gid1)]).json()
assert j["updates"] == [{"key": K1, "titre": "Dentiste (reporté)", "date": "2026-12-20", "heure": "17:00"}], j

# moved by Google outside the window: not in the list, found by id
g1["hidden"] = True; g1["start"] = {"dateTime": "2027-02-01T09:00:00+01:00"}
j = sync([ev(K1, "Dentiste", "2026-12-20", "14:30", gid1)]).json()
assert j["updates"][0]["date"] == "2027-02-01" and j["updates"][0]["heure"] == "09:00" and j["gone"] == [], j

# deleted in Google: cancelled in the list, or gone for good (404)
g2["status"] = "cancelled"
assert sync([ev(K2, "Anniversaire Léa", "2026-12-21", None, gid2)]).json()["gone"] == [K2]
del G["events"][gid2]
assert sync([ev(K2, "Anniversaire Léa", "2026-12-21", None, gid2)]).json()["gone"] == [K2]

# foreign events come in as title + date + hour only, sorted; ours, cancelled ones and out-of-window ones do not
G["events"].update({
    "f1": {"id": "f1", "summary": "Réunion", "description": "secret", "start": {"dateTime": "2026-12-15T08:00:00Z"}},
    "f2": {"id": "f2", "summary": "Vacances", "start": {"date": "2026-12-14"}},
    "f3": {"id": "f3", "status": "cancelled", "summary": "Annulé", "start": {"date": "2026-12-16"}},
    "f4": {"id": "f4", "start": {"date": "2026-12-17"}},
    "f5": {"id": "f5", "summary": "Trop tard", "start": {"date": "2027-01-13"}},
    "f6": {"id": "f6", "summary": "Orphelin AliceAI", "start": {"date": "2026-12-18"}, "extendedProperties": {"private": {"aliceai": K3}}},
})
j = sync([]).json()
assert j["inbound"] == [{"gid": "f2", "titre": "Vacances", "date": "2026-12-14", "heure": None},
                        {"gid": "f1", "titre": "Réunion", "date": "2026-12-15", "heure": "09:00"},
                        {"gid": "f4", "titre": "(sans titre)", "date": "2026-12-17", "heure": None}], j["inbound"]
assert "secret" not in json.dumps(j) and "f6" in G["events"]   # an AliceAI event whose note is gone is left alone

# Google down: 502, the device keeps what it has
G["fail"] = True
assert sync([]).status_code == 502
print("OK")
