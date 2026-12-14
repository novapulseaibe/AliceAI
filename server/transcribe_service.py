"""AliceAI webhook without n8n: same contract as server/README.md.
WAV in -> OpenAI transcription -> Claude or OpenAI structuring -> {id, titre, resume, tags, taches, rdv, texte}.

Env: DEVICE_TOKEN, OPENAI_API_KEY (required); ANTHROPIC_API_KEY (optional: Claude Haiku structures the note, else gpt-4o-mini);
     TRANSCRIBE_MODEL (default gpt-4o-mini-transcribe), STRUCTURE_MODEL (default per provider),
     OPENAI_BASE / ANTHROPIC_BASE (default: the real APIs; overridden by the tests).
     Agenda sync (optional, POST /agenda/sync): GOOGLE_CLIENT_ID, GOOGLE_CLIENT_SECRET, GOOGLE_REFRESH_TOKEN,
     GOOGLE_CALENDAR_ID (default primary), TZ_NAME (default Europe/Paris), GOOGLE_API_BASE / GOOGLE_TOKEN_URL (tests).
Run: uvicorn transcribe_service:app --host 0.0.0.0 --port 8080
"""
import hmac
import json
import os
import re
import urllib.parse
from datetime import datetime, timedelta
from zoneinfo import ZoneInfo

import httpx
from fastapi import FastAPI, Request
from fastapi.responses import JSONResponse, Response

MAX_AUDIO = 25 * 1024 * 1024   # the OpenAI transcription limit
ID_RE = re.compile(r"^[0-9a-fTu-]{1,40}$")
DATE_RE = re.compile(r"^\d{4}-\d{2}-\d{2}$")
TIME_RE = re.compile(r"^([01]\d|2[0-3]):[0-5]\d$")

SYSTEM = (
    'Tu structures une note vocale en francais. Reponds uniquement par un objet JSON {"titre": string (max 60 caracteres, '
    'non vide), "resume": string (1 a 2 phrases), "tags": string[] (0 a 5 mots-cles courts en minuscules), '
    '"taches": [{"texte": string (action concrete, max 100 caracteres), "echeance": string AAAA-MM-JJ ou null}] (0 a 8 taches), '
    '"rdv": [{"texte": string (max 100 caracteres), "date": string AAAA-MM-JJ, "heure": string HH:MM ou null}] (0 a 8 rendez-vous)}. '
    "Une tache est une action que la personne dit devoir faire. Un rendez-vous est un evenement a date fixe (reunion, medecin, "
    "anniversaire), distinct des taches. Ne rien inventer : un rendez-vous exige une date dite ou deduite de la date de la note, "
    "sinon ne pas le lister. echeance : une date AAAA-MM-JJ uniquement si elle est dite ou se deduit de la date de la note, sinon "
    "null. Date de la note : {date}. Pour « demain », « vendredi », « lundi prochain », etc., prends la date exacte dans ce "
    "calendrier : le prochain jour nomme, jamais une date passee ni un autre jour de la semaine. "
    "Ne reformule pas les faits, ne rien inventer."
)

DAYS = ["lundi", "mardi", "mercredi", "jeudi", "vendredi", "samedi", "dimanche"]


def calendar_hint(recorded_at: str) -> str:
    """The note's date and the next 14 days with their weekday: models are unreliable at weekday arithmetic."""
    tz = ZoneInfo(os.environ.get("TZ_NAME", "Europe/Paris"))
    try:
        t = datetime.fromisoformat(recorded_at.replace("Z", "+00:00")).astimezone(tz)
    except ValueError:
        t = datetime.now(tz)
    days = [t + timedelta(days=i) for i in range(1, 15)]
    return f"{DAYS[t.weekday()]} {t:%Y-%m-%d}. Calendrier : " + ", ".join(f"{DAYS[d.weekday()]} {d:%Y-%m-%d}" for d in days)


app = FastAPI()


def assemble(note_id: str, texte: str, claude_text: str | None) -> dict:
    """Same rules as the n8n 'Assembler la reponse' node: a failed summary never fails the note."""
    out = {"id": note_id, "titre": "Note vide", "resume": "", "tags": [], "taches": [], "rdv": [], "texte": texte}
    if not texte:
        return out
    out["titre"] = texte[:60]
    try:
        j = json.loads(re.search(r"\{[\s\S]*\}", claude_text or "").group(0))
        out["titre"] = str(j.get("titre") or "").strip() or out["titre"]
        out["resume"] = str(j.get("resume") or "")
        out["tags"] = [str(t) for t in j.get("tags") or []][:5]
        out["taches"] = [
            {"texte": str(t.get("texte") or "").strip()[:100], "echeance": t["echeance"] if DATE_RE.match(str(t.get("echeance"))) else None}
            for t in j.get("taches") or [] if str(t.get("texte") or "").strip()
        ][:8]
        out["rdv"] = [
            {"texte": str(r.get("texte") or "").strip()[:100], "date": r["date"], "heure": r["heure"] if TIME_RE.match(str(r.get("heure"))) else None}
            for r in j.get("rdv") or [] if str(r.get("texte") or "").strip() and DATE_RE.match(str(r.get("date")))
        ][:8]
    except Exception:
        pass   # keep the fallback title (and whatever was parsed before the error)
    return out


def describe(e: Exception) -> str:
    """HTTP status + OpenAI error code/type only: no message text, which can echo part of the key."""
    if isinstance(e, httpx.HTTPStatusError):
        try:
            err = e.response.json().get("error", {})
        except Exception:
            err = {}
        return f"HTTP {e.response.status_code} {err.get('code') or ''} {err.get('type') or ''}".strip()
    return type(e).__name__


async def transcribe(audio: bytes) -> str:
    async with httpx.AsyncClient(timeout=120) as c:
        r = await c.post(
            os.environ.get("OPENAI_BASE", "https://api.openai.com") + "/v1/audio/transcriptions",
            headers={"Authorization": "Bearer " + os.environ["OPENAI_API_KEY"]},
            files={"file": ("note.wav", audio, "audio/wav")},
            data={"model": os.environ.get("TRANSCRIBE_MODEL", "gpt-4o-mini-transcribe"), "language": "fr", "response_format": "json"},
        )
        r.raise_for_status()
        return str(r.json().get("text") or "").strip()


async def structure(texte: str, recorded_at: str) -> str | None:
    """Claude when ANTHROPIC_API_KEY is set, otherwise OpenAI chat (JSON mode): one key is enough."""
    system = SYSTEM.replace("{date}", calendar_hint(recorded_at))
    try:
        async with httpx.AsyncClient(timeout=60) as c:
            if os.environ.get("ANTHROPIC_API_KEY"):
                r = await c.post(
                    os.environ.get("ANTHROPIC_BASE", "https://api.anthropic.com") + "/v1/messages",
                    headers={"x-api-key": os.environ["ANTHROPIC_API_KEY"], "anthropic-version": "2023-06-01"},
                    json={"model": os.environ.get("STRUCTURE_MODEL", "claude-haiku-5-5"), "max_tokens": 1100,
                          "system": system, "messages": [{"role": "user", "content": texte}]},
                )
                r.raise_for_status()
                return r.json()["content"][0]["text"]
            r = await c.post(
                os.environ.get("OPENAI_BASE", "https://api.openai.com") + "/v1/chat/completions",
                headers={"Authorization": "Bearer " + os.environ["OPENAI_API_KEY"]},
                json={"model": os.environ.get("STRUCTURE_MODEL", "gpt-4o-mini"), "response_format": {"type": "json_object"},
                      "messages": [{"role": "system", "content": system}, {"role": "user", "content": texte}]},
            )
            r.raise_for_status()
            return r.json()["choices"][0]["message"]["content"]
    except Exception as e:
        print("structuring failed:", describe(e), flush=True)
        return None


@app.post("/webhook/aliceai")
async def webhook(request: Request):
    # Auth first, and parse the body by hand: FastAPI would answer 422 before the token is checked.
    expected = "Bearer " + os.environ["DEVICE_TOKEN"]
    if not hmac.compare_digest(request.headers.get("authorization", ""), expected):
        return Response(status_code=401)
    if int(request.headers.get("content-length") or 0) > MAX_AUDIO + 100_000:
        return Response(status_code=413)
    form = await request.form()
    note_id, audio = str(form.get("id") or ""), form.get("audio")
    if not ID_RE.match(note_id) or not hasattr(audio, "read"):
        return Response(status_code=400)
    data = await audio.read()
    if len(data) > MAX_AUDIO:
        return Response(status_code=413)
    try:
        texte = await transcribe(data)
    except Exception as e:
        print("transcription failed:", describe(e), flush=True)
        return Response(status_code=502)   # the device keeps the idea pending and retries later
    claude_text = await structure(texte, str(form.get("recorded_at") or "")) if texte else None
    return JSONResponse(assemble(note_id, texte, claude_text))


# ---- agenda sync: Google Calendar <-> the device, title + date + time only (never description, place or guests) ----
# The device is the only holder of state: it sends its appointments of the window and what it learned last time (gid).
# Google wins when both sides differ (the device has no way to edit an appointment). Deleting a note on the device
# never deletes the Google event. Events AliceAI made carry private property aliceai=<key>, which makes a lost reply harmless.
KEY_RE = re.compile(r"^[0-9a-fTu-]{1,40}\.\d$")
MAX_WINDOW_DAYS, MAX_EVENTS, MAX_INBOUND, MAX_TITLE = 62, 200, 100, 100


def gcfg(name: str) -> str:
    return os.environ.get(name, "")


async def google_token(c: httpx.AsyncClient) -> str:
    r = await c.post(gcfg("GOOGLE_TOKEN_URL") or "https://oauth2.googleapis.com/token", data={
        "client_id": gcfg("GOOGLE_CLIENT_ID"), "client_secret": gcfg("GOOGLE_CLIENT_SECRET"),
        "refresh_token": gcfg("GOOGLE_REFRESH_TOKEN"), "grant_type": "refresh_token"})
    r.raise_for_status()
    return r.json()["access_token"]


def from_google(g: dict, tz: ZoneInfo) -> dict | None:
    """{id, key, titre, date, heure|None, gone} or None when the event has no usable start."""
    start = g.get("start") or {}
    out = {"id": g["id"], "gone": g.get("status") == "cancelled",
           "key": ((g.get("extendedProperties") or {}).get("private") or {}).get("aliceai"),
           "titre": (str(g.get("summary") or "").strip() or "(sans titre)")[:MAX_TITLE]}
    if start.get("date"):
        out["date"], out["heure"] = start["date"][:10], None
    elif start.get("dateTime"):
        t = datetime.fromisoformat(start["dateTime"].replace("Z", "+00:00")).astimezone(tz)
        out["date"], out["heure"] = f"{t:%Y-%m-%d}", f"{t:%H:%M}"
    else:
        return None if not out["gone"] else {**out, "date": "", "heure": None}
    return out


def to_google(e: dict, tz_name: str) -> dict:
    body = {"summary": e["titre"][:MAX_TITLE], "extendedProperties": {"private": {"aliceai": e["key"]}}}
    day = datetime.strptime(e["date"], "%Y-%m-%d")
    if e["heure"]:
        t = datetime.strptime(e["date"] + " " + e["heure"], "%Y-%m-%d %H:%M")
        body["start"] = {"dateTime": t.isoformat(), "timeZone": tz_name}
        body["end"] = {"dateTime": (t + timedelta(hours=1)).isoformat(), "timeZone": tz_name}
    else:
        body["start"] = {"date": e["date"]}
        body["end"] = {"date": f"{day + timedelta(days=1):%Y-%m-%d}"}
    return body


def valid_local(e: dict) -> bool:
    try:
        datetime.strptime(e["date"], "%Y-%m-%d")
        return bool(KEY_RE.match(e["key"]) and str(e.get("titre") or "").strip()
                    and (not e.get("heure") or TIME_RE.match(e["heure"])) and isinstance(e.get("gid", ""), str))
    except (KeyError, TypeError, ValueError):
        return False


async def agenda_plan(c: httpx.AsyncClient, tz_name: str, cal: str, win: tuple[str, str], local: list[dict]) -> dict:
    """Does the Google calls, returns {links, updates, gone, inbound}. Raises on any Google failure."""
    tz = ZoneInfo(tz_name)
    base = (gcfg("GOOGLE_API_BASE") or "https://www.googleapis.com/calendar/v3") + "/calendars/" + urllib.parse.quote(cal, safe="")
    c.headers["Authorization"] = "Bearer " + await google_token(c)
    lo = datetime.strptime(win[0], "%Y-%m-%d").replace(tzinfo=tz)
    hi = datetime.strptime(win[1], "%Y-%m-%d").replace(tzinfo=tz) + timedelta(days=1)
    r = await c.get(base + "/events", params={
        "timeMin": lo.isoformat(), "timeMax": hi.isoformat(), "singleEvents": "true", "showDeleted": "true", "maxResults": 250,
        "fields": "items(id,status,summary,start,extendedProperties/private)"})
    r.raise_for_status()
    listed = [x for x in (from_google(g, tz) for g in r.json().get("items", [])) if x]
    by_id = {x["id"]: x for x in listed}
    by_key = {x["key"]: x for x in listed if x["key"] and not x["gone"]}
    plan = {"links": [], "updates": [], "gone": [], "inbound": []}

    def same(e, g):
        return e["titre"].strip()[:MAX_TITLE] == g["titre"] and e["date"] == g["date"] and (e.get("heure") or None) == g["heure"]

    for e in local:
        g = by_id.get(e.get("gid") or "")
        if e.get("gid") and g is None:   # moved out of the window, or deleted for long enough to be absent from the list
            r = await c.get(base + "/events/" + e["gid"], params={"fields": "id,status,summary,start,extendedProperties/private"})
            g = from_google(r.json(), tz) if r.status_code == 200 else {"gone": True}
            if r.status_code not in (200, 404, 410):
                r.raise_for_status()
        if e.get("gid"):
            if g is None or g["gone"]:
                plan["gone"].append(e["key"])
            elif not same(e, g):
                plan["updates"].append({"key": e["key"], "titre": g["titre"], "date": g["date"], "heure": g["heure"]})
            continue
        g = by_key.get(e["key"])   # created by an earlier sync whose reply was lost: adopt, never duplicate
        if g is None:
            r = await c.post(base + "/events", json=to_google(e, tz_name), params={"fields": "id"})
            if r.status_code != 200:
                print("agenda: create failed", r.status_code, flush=True)
                continue   # stays unlinked, retried at the next sync
            plan["links"].append({"key": e["key"], "gid": r.json()["id"]})
        else:
            plan["links"].append({"key": e["key"], "gid": g["id"]})
            if not same(e, g):
                plan["updates"].append({"key": e["key"], "titre": g["titre"], "date": g["date"], "heure": g["heure"]})
    foreign = sorted((x for x in listed if not x["gone"] and not x["key"]), key=lambda x: (x["date"], x["heure"] or ""))
    plan["inbound"] = [{"gid": x["id"], "titre": x["titre"], "date": x["date"], "heure": x["heure"]} for x in foreign if win[0] <= x["date"] <= win[1]][:MAX_INBOUND]
    return plan


@app.post("/agenda/sync")
async def agenda_sync(request: Request):
    if not hmac.compare_digest(request.headers.get("authorization", ""), "Bearer " + os.environ["DEVICE_TOKEN"]):
        return Response(status_code=401)
    if not all(gcfg(k) for k in ("GOOGLE_CLIENT_ID", "GOOGLE_CLIENT_SECRET", "GOOGLE_REFRESH_TOKEN")):
        return Response(status_code=501)   # Google not configured on this server
    if int(request.headers.get("content-length") or 0) > 100_000:
        return Response(status_code=413)
    try:
        j = await request.json()
        win = (str(j["from"]), str(j["to"]))
        span = (datetime.strptime(win[1], "%Y-%m-%d") - datetime.strptime(win[0], "%Y-%m-%d")).days
        assert 0 <= span <= MAX_WINDOW_DAYS and isinstance(j["events"], list) and len(j["events"]) <= MAX_EVENTS
        local = [e for e in j["events"] if isinstance(e, dict) and valid_local(e)]
        assert all(win[0] <= e["date"] <= win[1] for e in local)
    except Exception:
        return Response(status_code=400)
    try:
        async with httpx.AsyncClient(timeout=30) as c:
            return JSONResponse(await agenda_plan(c, os.environ.get("TZ_NAME", "Europe/Paris"), gcfg("GOOGLE_CALENDAR_ID") or "primary", win, local))
    except Exception as e:
        print("agenda sync failed:", describe(e), flush=True)
        return Response(status_code=502)
