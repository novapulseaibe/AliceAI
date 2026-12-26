#!/usr/bin/env python3
"""Copies the ideas of an AliceAI device into an Obsidian folder, audio included.

Open "Connexion (web)" on the device, then:
    python3 tools/export_obsidian.py http://aliceai.local ~/Vault/AliceAI

The password is the viewer password (asked, or ALICEAI_PASSWORD). A note already in the folder is never
rewritten, so your edits in Obsidian are safe; delete the file to export it again.
"""
import base64
import getpass
import json
import os
import re
import sys
import urllib.error
import urllib.request
from datetime import datetime
from pathlib import Path


def note_name(n):
    day = datetime.fromtimestamp(n["recorded_at"]).strftime("%Y-%m-%d") if n["recorded_at"] > 1700000000 else "sans-date"
    safe = re.sub(r'[\\/:*?"<>|#^\[\]\x00-\x1f]', " ", n["title"])
    title = " ".join(safe.split())[:60].strip() or "Idée"
    return f"{day} {title} ({n['id']}).md"


def note_text(n, body):
    for t in n.get("tasks", []):
        if t["done"]:
            body = body.replace(f"- [ ] {t['text']}", f"- [x] {t['text']}", 1)
    front = ["---", f"aliceai_id: {n['id']}"]
    if n["recorded_at"] > 1700000000:
        front.append("date: " + datetime.fromtimestamp(n["recorded_at"]).strftime("%Y-%m-%dT%H:%M"))
    front.append("tags: " + json.dumps(n.get("tags", []), ensure_ascii=False))   # JSON is valid YAML
    return "\n".join(front) + f"\n---\n\n{body.rstrip()}\n\n![[{n['id']}.wav]]\n"


def export(base, password, folder):
    auth = "Basic " + base64.b64encode(f"aliceai:{password}".encode()).decode()

    def get(path):
        req = urllib.request.Request(base.rstrip("/") + path, headers={"Authorization": auth})
        with urllib.request.urlopen(req, timeout=60) as r:
            return r.read()

    def save(path, data):   # never leaves a half file that a later run would take for complete
        tmp = path.with_name(path.name + ".part")
        tmp.write_bytes(data)
        tmp.replace(path)

    folder = Path(folder).expanduser()
    (folder / "audio").mkdir(parents=True, exist_ok=True)
    notes = json.loads(get("/api/notes"))
    exported = 0
    for n in notes:
        if not re.fullmatch(r"[0-9a-fTu-]{1,40}", n["id"]):
            continue
        wav = folder / "audio" / f"{n['id']}.wav"
        if not wav.exists():   # pending ideas too: this is also the backup of the card
            save(wav, get(f"/api/notes/{n['id']}/audio"))
        if n["status"] != "done" or any(p.name.endswith(f"({n['id']}).md") for p in folder.iterdir()):
            continue
        body = get(f"/api/notes/{n['id']}/note").decode("utf-8", "replace")
        save(folder / note_name(n), note_text(n, body).encode("utf-8"))
        exported += 1
    return exported, len(notes)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    pw = os.environ.get("ALICEAI_PASSWORD") or getpass.getpass("Mot de passe du viewer : ")
    try:
        done, total = export(sys.argv[1], pw, sys.argv[2])
    except urllib.error.HTTPError as e:
        sys.exit("Mot de passe refusé." if e.code == 401 else f"L'appareil a répondu une erreur {e.code}.")
    except (urllib.error.URLError, TimeoutError) as e:
        sys.exit(f"Appareil injoignable ({getattr(e, 'reason', e)}).\nOuvre « Connexion (web) » sur l'appareil, "
                 "même Wi-Fi que le Mac, ou remplace aliceai.local par l'adresse IP affichée à l'écran.")
    print(f"{done} nouvelle(s) note(s) exportée(s), {total} idée(s) sur l'appareil.")
