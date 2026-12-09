<div align="center">

<img src="data/viewer/alice.webp" alt="Alice, la mascotte d'AliceAI" width="128" height="128">

# AliceAI

**Ne perds plus jamais une idée.**
Un enregistreur vocal de poche pour ESP32-S3. Tu appuies, tu parles : ton idée est sauvée, transcrite et organisée.

[Site web](https://aliceai.uwucode.be/fr/) · [Installation](#installation) · [Serveur](#ton-serveur-tes-clés) · [English](README.md)

![ESP32-S3](https://img.shields.io/badge/ESP32--S3-PlatformIO-c93a2b?style=flat-square)
![E-paper](https://img.shields.io/badge/%C3%A9cran-e--paper%20200%C3%97200-1a1816?style=flat-square)
![Hors ligne d'abord](https://img.shields.io/badge/hors%20ligne-d'abord-5b5750?style=flat-square)
![Licence MIT](https://img.shields.io/badge/licence-MIT-1a1816?style=flat-square)

</div>

---

## C'est quoi, AliceAI ?

AliceAI est le firmware open source d'un petit enregistreur vocal à écran e-paper. Tu appuies sur **REC**, tu parles, tu rappuies. L'enregistrement est écrit sur la carte microSD pendant que tu parles : l'idée est donc en sécurité même sans Wi-Fi. Dès qu'un réseau connu est à portée, l'audio part vers **ton propre serveur**, qui le transcrit et renvoie un titre, un résumé, des tags, des tâches et des rendez-vous. Tout revient sur l'appareil et se consulte, se cherche et se réécoute depuis un navigateur.

Alice écoute et écrit en **français** pour l'instant. Le contrat avec le serveur est du JSON simple : n'importe quel serveur qui le respecte convient.

## Fonctionnalités

- **Sauvé sur la carte d'abord.** Chaque enregistrement est écrit sur la microSD avant que le réseau n'entre en jeu. Un envoi raté est retenté, jamais perdu, et un enregistrement coupé par une panne d'alimentation est récupéré au démarrage suivant (environ 1 s perdue au maximum).
- **Un tap pour commencer, un tap pour finir.** WAV mono 16 kHz, jusqu'à 10 minutes par idée, écrit sur la carte au fil de la parole.
- **Pas besoin de serveur.** Colle une clé OpenAI dans la page de configuration, l'appareil fait le reste. Ou utilise ton propre serveur (workflow n8n ou petit service Python) pour que l'appareil ne contienne jamais de clé API.
- **Un viewer sur l'appareil.** Cherche tes idées (sans tenir compte des accents), réécoute l'audio, coche les tâches et lis un calendrier depuis n'importe quel navigateur de ton réseau local. Protégé par mot de passe, il s'arrête tout seul après 10 minutes.
- **Un e-paper qui ne coûte rien à regarder.** L'écran garde son image sans courant. Rafraîchissement partiel en environ 0,3 s, complet en environ 2 s. Veille légère après 60 s d'inactivité, réveil au toucher ou avec le bouton BOOT.
- **Configuration simple.** Au premier démarrage, l'appareil ouvre un Wi-Fi nommé `AliceAI-setup`. Une page captive te permet de saisir jusqu'à 5 réseaux, ta clé OpenAI (ou l'URL de ton serveur et un jeton).
- **Attentif à la batterie.** Le Wi-Fi est coupé sous 15 % de batterie pour protéger l'enregistrement.

## Comment ça marche

```
 tap REC ─► WAV sur microSD ─► Wi-Fi connu à portée ─► webhook HTTPS (jeton d'appareil)
                                                           │
 viewer ◄─ note rangée à côté de l'audio ◄─ titre, résumé, tags, tâches, rendez-vous
```

1. **Enregistrer.** Tape sur REC. Un fichier WAV arrive sur la carte microSD pendant que tu parles.
2. **Envoyer.** Quand un Wi-Fi connu est à portée, les enregistrements en attente partent vers ton webhook en HTTPS.
3. **Structurer.** Ton serveur transcrit l'audio, puis demande à un modèle de langage un titre, un résumé, des tags, des tâches et des rendez-vous.
4. **Consulter.** La note revient et est rangée à côté de l'audio. Ouvre le viewer pour chercher et réécouter.

Les notes sont rangées dans `/notes/AAAA/MM/<id>.{wav,json,md}`. Un enregistrement renvoyé avec le même `id` écrase la note précédente : pas de doublon.

### Ce que ton serveur renvoie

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

La requête est un `POST` vers `<ton-url>/webhook/aliceai` avec `Authorization: Bearer <jeton d'appareil>` et un corps multipart : `id`, `recorded_at` (ISO 8601 UTC) et `audio` (WAV mono 16 kHz 16 bits). Le contrat complet est dans [`server/README.md`](server/README.md).

## Matériel

AliceAI cible une seule carte. Le reste, ce sont des pièces courantes.

| Pièce | Détails |
|---|---|
| Carte | **Waveshare ESP32-S3-Touch-ePaper-1.54**, version 8 Mo de flash / 8 Mo de PSRAM (V2) |
| Stockage | Carte microSD en **MBR + FAT32** (une carte GPT est rejetée), testée avec 32 Go |
| Alimentation | Batterie LiPo 3,7 V mono-cellule, chargée par USB-C |
| Câble | Câble USB-C **de données** (un câble de charge seule ne permet pas de flasher) |
| Serveur | Toute machine qui fait tourner Python 3 ou n8n, plus une clé OpenAI pour la transcription |
| Ordinateur | macOS ou Linux pour le script d'installation. Windows fonctionne avec les étapes manuelles |

> Seule la version 8 Mo de flash / 8 Mo de PSRAM est prise en charge. Les variantes 4 Mo et 2 Mo ont un brochage et des exemples différents.

## Installation

Branche la carte en USB-C, puis :

### macOS et Linux

```bash
curl -fsSL https://aliceai.uwucode.be/install.sh | bash
```

Le script clone le dépôt dans `~/aliceai`, crée un environnement virtuel privé avec PlatformIO, compile le firmware et flashe la carte. Il n'utilise jamais `sudo`. Ajoute `--no-upload` pour compiler sans flasher. La première compilation télécharge la chaîne d'outils ESP32 : compte quelques minutes.

Tu préfères le lire d'abord ? Télécharge-le, relis-le, puis lance-le :

```bash
curl -fsSL https://aliceai.uwucode.be/install.sh -o install.sh
less install.sh
bash install.sh
```

### Windows (PowerShell, Git et Python 3.9+)

```powershell
git clone https://github.com/novapulseaibe/AliceAI.git
cd AliceAI
py -m venv .venv
.venv\Scripts\pip install platformio
.venv\Scripts\pio run -e device -t upload
```

### Manuel (PlatformIO)

```bash
git clone https://github.com/novapulseaibe/AliceAI.git
cd AliceAI
pip install platformio
pio run -e device -t upload
```

### Premier démarrage

1. **Rejoins le réseau de configuration.** L'écran affiche un Wi-Fi nommé `AliceAI-setup` et son mot de passe.
2. **Remplis le formulaire.** La page de configuration s'ouvre toute seule. Saisis ton Wi-Fi et ta clé OpenAI. C'est tout (voir [Sans serveur](#sans-serveur)).
3. **Tape sur REC.** Parle, rappuie : l'idée est sur la carte. Elle se synchronise dès qu'un réseau connu est à portée.

## Sans serveur

1. Crée une clé sur [platform.openai.com/api-keys](https://platform.openai.com/api-keys). Le compte doit avoir du crédit.
2. Colle-la dans le champ **Clé OpenAI** de la page `AliceAI-setup`, avec ton Wi-Fi.

L'appareil transcrit avec `gpt-4o-mini-transcribe` et structure la note avec `gpt-4o-mini`. Si l'écran affiche `HTTP 429`, le compte OpenAI n'a plus de crédit.

> **Sécurité.** La clé est stockée sans chiffrement : quelqu'un qui a l'appareil en main peut l'extraire. Utilise une clé dédiée avec un budget limité, et révoque-la si tu perds l'appareil.

## Ton serveur, tes clés

Facultatif. Avec ton propre serveur, lui seul détient les clés API. Choisis le service Python ou le workflow n8n : les deux respectent le même contrat.

**Service Python** (`server/transcribe_service.py`). Un seul fichier, pas besoin de n8n. Il transcrit avec OpenAI et structure avec Claude Haiku si une clé Anthropic est définie, sinon avec `gpt-4o-mini`.

```bash
cd server
pip install -r requirements.txt
export DEVICE_TOKEN=$(openssl rand -hex 24)
export OPENAI_API_KEY=sk-...
uvicorn transcribe_service:app --host 0.0.0.0 --port 8080
```

Renseigne ensuite `http://<ton-ip>:8080/webhook/aliceai` et le même jeton dans la page de configuration de l'appareil. Utilise HTTPS dès que tu sors de ton réseau.

**Workflow n8n** (`server/n8n/aliceai-workflow.json`). Importe-le dans ton instance n8n. Dix minutes de WAV font environ 19 Mo : règle `N8N_PAYLOAD_SIZE_MAX=32`.

`server/mock_webhook.py` imite le webhook avec une note fixe, pour tester l'appareil sans aucune clé API. Les notes de déploiement (Easypanel compris) sont dans [`server/README.md`](server/README.md).

## Organisation du projet

| Chemin | Contenu |
|---|---|
| `src/core/` | Logique pure, testée sur l'ordinateur : WAV, PCM, identifiants, tags, politique de synchro, état de l'interface, formatage |
| `src/hal/` | Couche matérielle : écran, tactile, carte SD, audio, RTC, batterie, alimentation |
| `src/net/` | Gestion du Wi-Fi, portail de configuration, client de synchro, viewer embarqué |
| `src/ui/` | Écrans et image de démarrage |
| `data/viewer/` | Pages du viewer embarquées dans le firmware (pas de LittleFS) |
| `server/` | Service Python, workflow n8n, webhook factice |
| `test/` | Tests Unity pour l'environnement natif |
| `docs/` | Spécification de conception et plan d'implémentation |

Pile technique : C++, PlatformIO, framework Arduino pour ESP32-S3, GxEPD2, ArduinoJson, Unity.

## Développement

```bash
pio test -e native      # tests unitaires sur ton ordinateur
pio run -e device       # compiler le firmware
pio run -e device -t upload
```

## Bon à savoir

- Un **Wi-Fi invité** isole les appareils entre eux : le viewer y est injoignable. Utilise ton réseau principal ou un partage de connexion.
- En veille légère, le port USB disparaît : touche l'écran avant de flasher.
- Ouvrir le port série redémarre la carte (DTR/RTS). Mets `dtr=False` et `rts=False` avant `open()`.
- Le courant en veille et l'autonomie ne sont pas encore mesurés.

## Licence

Publié sous [licence MIT](LICENSE).

---

<div align="center">

Créé par [UwUCode](https://uwucode.be) · [aliceai.uwucode.be](https://aliceai.uwucode.be/fr/)

</div>
