<div align="center">

<img src="data/viewer/alice.webp" alt="Alice, the AliceAI mascot" width="128" height="128">

# AliceAI

**Never lose an idea.**
A pocket voice recorder for ESP32-S3. Tap, talk, and your idea is saved, transcribed and organized.

[Website](https://aliceai.uwucode.be) · [Install](#install) · [Server](#your-server-your-keys) · [Français](README.fr.md)

![ESP32-S3](https://img.shields.io/badge/ESP32--S3-PlatformIO-c93a2b?style=flat-square)
![E-paper](https://img.shields.io/badge/display-e--paper%20200%C3%97200-1a1816?style=flat-square)
![Offline first](https://img.shields.io/badge/offline-first-5b5750?style=flat-square)
![License: MIT](https://img.shields.io/badge/license-MIT-1a1816?style=flat-square)

</div>

---

## What is AliceAI?

AliceAI is open source firmware for a small e-paper voice recorder. You tap **REC**, speak, tap again. The recording is written to the microSD card while you talk, so the idea is safe even with no Wi-Fi. When a known network is in reach, the audio is sent to **your own server**, which transcribes it and returns a title, a summary, tags, tasks and appointments. Everything comes back to the device and can be searched and replayed from a browser.

Alice listens and writes in **French** for now. The server contract is plain JSON, so any server that answers it will do.

## Features

- **Saved to the card first.** Every recording is written to the microSD card before anything touches the network. A failed send is retried, never lost, and a recording cut short by a power loss is recovered at the next boot (at most about 1 s is lost).
- **One tap in, one tap out.** Mono 16 kHz WAV, up to 10 minutes per idea, streamed to the card as you speak.
- **No server needed.** Paste an OpenAI key in the setup page and the device does the rest. Or run your own server (n8n workflow or small Python service) so the device never holds an API key.
- **A viewer on the device.** Search ideas (accent-insensitive), replay audio, tick off tasks and read a calendar from any browser on your local network. Password protected, it stops by itself after 10 minutes.
- **E-paper that costs nothing to look at.** The screen keeps its image with no power. Partial refresh in about 0.3 s, full refresh in about 2 s. Light sleep after 60 s of inactivity, wake on touch or the BOOT button.
- **Easy setup.** On first boot the device opens a Wi-Fi called `AliceAI-setup`. A captive page lets you enter up to 5 networks, your OpenAI key (or your server URL and a device token).
- **Battery aware.** Wi-Fi is switched off below 15 % battery to protect the recording.

## How it works

```
 REC tap ─► WAV on microSD ─► known Wi-Fi in reach ─► HTTPS webhook (device token)
                                                           │
 viewer ◄─ note stored next to the audio ◄─ title, summary, tags, tasks, appointments
```

1. **Record.** Tap REC. A WAV file lands on the microSD card as you talk.
2. **Send.** When a known Wi-Fi is in reach, pending recordings go to your webhook over HTTPS.
3. **Structure.** Your server transcribes the audio, then asks a language model for a title, summary, tags, tasks and appointments.
4. **Browse.** The note comes back and is stored next to the audio. Open the viewer to search and replay.

Notes are stored as `/notes/YYYY/MM/<id>.{wav,json,md}`. A resent recording with the same `id` overwrites the previous note, so there are no duplicates.

### What your server returns

```json
{
  "id": "20261202T143205-ab12",
  "titre": "Newsletter sur les capteurs",
  "resume": "Une idée de newsletter mensuelle.",
  "tags": ["contenu"],
  "taches": [{ "texte": "Écrire le brouillon", "echeance": "2026-12-09" }],
  "rdv": [],
  "texte": "Il faut que je pense à une newsletter..."
}
```

The request is a `POST` to `<your-url>/webhook/aliceai` with `Authorization: Bearer <device token>` and a multipart body: `id`, `recorded_at` (ISO 8601 UTC) and `audio` (WAV mono 16 kHz 16 bit). See [`server/README.md`](server/README.md) for the full contract.

## Hardware

AliceAI targets one board. Everything else is common parts.

| Part | Details |
|---|---|
| Board | **Waveshare ESP32-S3-Touch-ePaper-1.54**, 8 MB flash / 8 MB PSRAM version (V2) |
| Storage | microSD card, **MBR + FAT32** (a GPT card is rejected), tested with 32 GB |
| Power | Single-cell 3.7 V LiPo, charged over USB-C |
| Cable | USB-C **data** cable (a charge-only cable will not flash the board) |
| Server | Any machine that runs Python 3 or n8n, plus an OpenAI key for transcription |
| Computer | macOS or Linux for the install script. Windows works with the manual steps |

> Only the 8 MB flash / 8 MB PSRAM version is supported. The 4 MB and 2 MB variants use different pins and example code.

## Install

Plug the board in over USB-C, then:

### macOS and Linux

```bash
curl -fsSL https://aliceai.uwucode.be/install.sh | bash
```

It clones the repository to `~/aliceai`, creates a private virtualenv with PlatformIO, builds the firmware and flashes the board. It never uses `sudo`. Add `--no-upload` to build without flashing. The first build downloads the ESP32 toolchain, so allow a few minutes.

Prefer to read it first? Download it, review it, then run it:

```bash
curl -fsSL https://aliceai.uwucode.be/install.sh -o install.sh
less install.sh
bash install.sh
```

### Windows (PowerShell, Git and Python 3.9+)

```powershell
git clone https://github.com/novapulseaibe/AliceAI.git
cd AliceAI
py -m venv .venv
.venv\Scripts\pip install platformio
.venv\Scripts\pio run -e device -t upload
```

### Manual (PlatformIO)

```bash
git clone https://github.com/novapulseaibe/AliceAI.git
cd AliceAI
pip install platformio
pio run -e device -t upload
```

### First boot

1. **Join the setup network.** The screen shows a Wi-Fi called `AliceAI-setup` and its password.
2. **Fill in the form.** The setup page opens by itself. Enter your Wi-Fi and your OpenAI key. That is all (see [Without a server](#without-a-server)).
3. **Tap REC.** Talk, tap again, and the idea is on the card. It syncs whenever a known network is in range.

## Without a server

1. Create a key on [platform.openai.com/api-keys](https://platform.openai.com/api-keys). The account needs some credit.
2. Paste it in the **OpenAI key** field of the `AliceAI-setup` page, with your Wi-Fi.

The device transcribes with `gpt-4o-mini-transcribe` and structures the note with `gpt-4o-mini`. If the screen shows `HTTP 429`, the OpenAI account is out of credit.

> **Security.** The key is stored unencrypted on the device: anyone who holds it can extract the key. Use a dedicated key with a spending limit, and revoke it if you lose the device.

## Your server, your keys

Optional. With your own server, only the server holds API keys. Pick the Python service or the n8n workflow, both speak the same contract.

**Python service** (`server/transcribe_service.py`). One file, no n8n needed. It transcribes with OpenAI and structures with Claude Haiku when an Anthropic key is set, or with `gpt-4o-mini` otherwise.

```bash
cd server
pip install -r requirements.txt
export DEVICE_TOKEN=$(openssl rand -hex 24)
export OPENAI_API_KEY=sk-...
uvicorn transcribe_service:app --host 0.0.0.0 --port 8080
```

Then set `http://<your-ip>:8080/webhook/aliceai` and the same token in the device setup page. Use HTTPS for anything beyond your own network.

**n8n workflow** (`server/n8n/aliceai-workflow.json`). Import it into your n8n instance. Ten minutes of WAV is about 19 MB, so set `N8N_PAYLOAD_SIZE_MAX=32`.

`server/mock_webhook.py` imitates the webhook with a canned note, to test the device without any API key. Deployment notes (including Easypanel) are in [`server/README.md`](server/README.md).

## Project layout

| Path | Content |
|---|---|
| `src/core/` | Pure logic, unit tested on the host: WAV, PCM, ids, tags, sync policy, UI state, formatting |
| `src/hal/` | Hardware layer: display, touch, SD card, audio, RTC, battery, power |
| `src/net/` | Wi-Fi manager, setup portal, sync client, on-device viewer |
| `src/ui/` | Screens and splash image |
| `data/viewer/` | Viewer pages embedded in the firmware (no LittleFS) |
| `server/` | Python service, n8n workflow, mock webhook |
| `test/` | Unity tests for the native environment |
| `docs/` | Design spec and implementation plan |

Stack: C++, PlatformIO, Arduino framework for ESP32-S3, GxEPD2, ArduinoJson, Unity.

## Development

```bash
pio test -e native      # unit tests on your computer
pio run -e device       # build the firmware
pio run -e device -t upload
```

## Good to know

- A **guest Wi-Fi** isolates devices from each other, so the viewer cannot be reached from it. Use your main network or a phone hotspot.
- In light sleep the USB port disappears: touch the screen before flashing.
- Opening the serial port resets the board (DTR/RTS). Set `dtr=False` and `rts=False` before `open()`.
- Standby current and battery life are not measured yet.

## License

Released under the [MIT License](LICENSE).

---

<div align="center">

Made by [UwUCode](https://uwucode.be) · [aliceai.uwucode.be](https://aliceai.uwucode.be)

</div>
