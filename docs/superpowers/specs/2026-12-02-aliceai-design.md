# AliceAI — design (2026-12-02)

Statut : **prêt pour approbation d'Alexis** (relecture constructeur faite, questions tranchées). Rien n'est construit.

## Intention et pourquoi

Alexis a beaucoup d'idées. Il oublie parfois de les noter, ou n'a rien pour les noter sur le moment. Il veut un appareil de poche : un appui, il parle, l'idée est sauvée. Le critère de réussite : **aucune idée perdue**, même sans Wi-Fi.

Inspiration : la vidéo « I Tried to Build the Perfect Second Brain » (Paul Lagier, Pala Note 2.0) et son layout (écran d'accueil avec date, batterie, compteurs). Le Pala Note est un produit payant sous licence « usage personnel » : **on ne copie ni son firmware ni ses fichiers**. On écrit le nôtre et on reprend seulement l'esprit du layout.

## Matériel (fixé)

- Carte Waveshare **ESP32-S3-Touch-ePaper-1.54, version 8 Mo flash / 8 Mo PSRAM** (V2).
- Écran e-paper 200×200 noir et blanc, carré. Rafraîchissement partiel ≈ 0,3 s, complet ≈ 2 s.
- Tactile FT6336 (I2C), codec audio ES8311 avec micro et haut-parleur, RTC, SHTC3, Wi-Fi 2,4 GHz, Bluetooth 5.
- Carte microSD **32 Go** (FAT32) pour tout le stockage.
- Batterie LiPo 3,7 V monocellule.

## Objectifs

1. **Capture** : un tap sur REC lance l'enregistrement, un second tap l'arrête. L'audio est écrit sur la carte SD au fil de l'eau.
2. **Zéro perte** : tout enregistrement terminé est sur la SD avant toute action réseau. Aucun traitement ne peut le supprimer.
3. **Fonctionne hors ligne** : sans Wi-Fi, la capture marche. Le traitement attend un réseau connu.
4. **Traitement par le serveur d'Alexis** (approche B) : l'audio part vers un webhook n8n sur son Easypanel, qui transcrit, structure avec Claude et renvoie une note propre (titre, résumé, tags, texte).
5. **Viewer web local** servi par l'ESP32 à la demande : liste, recherche, lecture audio, téléchargement, suppression.
6. **Écran d'accueil** : nom, date, batterie, nombre d'idées, nombre en attente d'envoi, gros bouton REC.

## Non-objectifs (v1)

Questions/réponses vocales sur les notes, briefings parlés, gestion de tâches et de calendrier, synthèse vocale, accès depuis l'extérieur du réseau local, application mobile, interface multilingue (français uniquement en v1).

## Anti-objectifs (échec même si « ça marche »)

- Perdre un enregistrement (coupure, batterie vide, Wi-Fi coupé en plein envoi).
- Une latence de plus d'environ 1 s entre le tap et le début d'enregistrement.
- Une batterie vide en moins de quelques jours en usage normal.
- Des clés API stockées dans le firmware ou dans le dépôt.
- Copier du code ou des assets du Pala Note.

## Contraintes

- Les exemples Waveshare ne sont pas interchangeables entre les versions 4 Mo/2 Mo et 8 Mo/8 Mo : s'appuyer sur la documentation et les exemples de la V2.
- Le rafraîchissement e-paper et la capture audio entrent en conflit possible (DMA I2S) : **l'écran ne se rafraîchit pas pendant l'enregistrement**.
- Claude ne transcrit pas l'audio : la transcription passe par un service Whisper (OpenAI ou Groq), Claude structure le texte.
- Le serveur est la seule chose qui détient des clés API.

## Approches considérées

| | Description | Arbitrage |
|---|---|---|
| A | La carte appelle directement Whisper et un LLM | Aucun serveur, mais clés dans le firmware et reflash pour changer d'IA |
| **B (retenue)** | La carte envoie l'audio à un webhook n8n qui fait transcription et structuration | Clés hors appareil, IA modifiable sans reflash, route vers Obsidian/PocketBase. Dépend du serveur pour la synchro |
| C | Transcription locale sur le Mac (whisper.cpp) | Gratuit et privé, mais rien ne se passe si le Mac est éteint |

Alexis a choisi **B**. Le viewer web tourne sur l'ESP32 dans les trois cas.

## Conception retenue

### Écran (tactile, 200×200)

```
 Accueil                      Menu (tap sur ≡)
┌────────────────────┐       ┌────────────────────┐
│ ALICE   02 DÉC ▮▮▯ │       │ Menu               │
│                    │       │ ▸ Enregistrer      │
│   AUJOURD'HUI      │       │   Idées            │
│ ────────────────── │       │   Connexion (web)  │
│ IDÉES           7  │       │   Réglages         │
│ EN ATTENTE      2  │       └────────────────────┘
│      ( ● REC )     │
└────────────────────┘
```

Rafraîchissement partiel pour les changements d'état, rafraîchissement complet périodique contre la rémanence. Pas de rafraîchissement pendant l'enregistrement.

### Flux de données

1. Tap REC : fichier WAV (mono, 16 kHz, 16 bits) écrit sur la SD. Un fichier de métadonnées JSON est créé avec `status = pending`.
2. Au tap d'arrêt : fichier fermé, métadonnées mises à jour, compteur `EN ATTENTE` incrémenté.
3. Quand un réseau Wi-Fi connu est disponible : l'appareil envoie chaque enregistrement `pending` en HTTPS (POST multipart, jeton d'authentification) au webhook n8n.
4. Le workflow n8n : transcrit (Whisper), structure avec Claude, renvoie un JSON `{id, titre, resume, tags, texte}`. Le serveur peut aussi pousser la note vers Obsidian ou PocketBase (à définir après la v1).
5. L'appareil écrit la note (`.md` et métadonnées) à côté de l'audio et passe `status = done`. L'`id` assure l'idempotence : un renvoi après coupure ne crée pas de doublon.
6. Un échec reste `pending` et sera retenté. Il ne supprime jamais l'audio.

### Stockage SD

Un dossier par jour (`/notes/AAAA/MM/`), un identifiant unique par enregistrement, trois fichiers par idée (`.wav`, `.json`, `.md`), plus un `index.json` reconstruit si absent pour que le viewer reste rapide.

### Viewer web

Lancé depuis Menu > Connexion (web), arrêté après inactivité ou par un tap, pour économiser la batterie. Servi par l'ESP32 depuis la SD ou la flash. Fonctions : liste, recherche, lecture audio, téléchargement, suppression. Protégé par un mot de passe. Réseau local uniquement.

### Réseau et configuration

Plusieurs réseaux Wi-Fi enregistrés. Première configuration par un portail en mode point d'accès. L'heure vient de la RTC, synchronisée en NTP à chaque connexion.

### Alimentation

Sommeil profond entre deux usages, réveil par un bouton de la carte ou le tactile selon ce que la V2 permet. L'e-paper conserve l'image sans énergie.

## Choix faits par Claude (à corriger si besoin)

- Stack : C++, PlatformIO, framework Arduino pour ESP32-S3.
- Serveur : **n8n sur l'Easypanel d'Alexis** (confirmé par Alexis : l'instance tourne déjà). L'URL publique HTTPS et la taille d'envoi acceptée (plusieurs Mo en multipart) sont à vérifier au début de la construction.
- Format audio : WAV mono 16 kHz 16 bits.
- Français uniquement en v1.
- Viewer protégé par mot de passe, réseau local uniquement.
- **Quand envoyer** : l'appareil se réveille par action de l'utilisateur (bouton ou tactile). À chaque réveil, et juste après chaque fin d'enregistrement, il tente d'envoyer les `pending` si un réseau connu est joignable. Il ne se réveille pas seul pour synchroniser. « Zéro perte » vient de la SD, pas de l'envoi : un enregistrement non envoyé reste intact et part au prochain réveil à portée d'un réseau connu. Le menu propose aussi « Envoyer maintenant ».
- **Latence** : la cible « moins d'environ 1 s entre le tap et le début d'enregistrement » s'applique à l'appareil déjà réveillé. Un réveil à froid depuis le sommeil profond peut prendre un peu plus et l'écran affiche l'état. En cas de conflit entre latence et batterie, la latence passe en premier (sommeil léger acceptable).
- **Autonomie** : cible de plusieurs jours en usage normal (quelques idées par jour), mesurée à la mise au point. Capacité exacte de la batterie à relever sur le matériel reçu, elle règle seulement les seuils d'alerte.
- **Jeton d'envoi** : un jeton par appareil, saisi dans le portail de configuration et stocké dans la mémoire interne de l'ESP32 (NVS), jamais sur la SD ni dans le dépôt. Il se révoque et se change côté serveur.
- **Cadre logiciel** : Arduino sur PlatformIO confirmé. ESP-IDF n'est envisagé que si le contrôle du sommeil ou de l'audio l'exige.

## Laissé au constructeur

Brochage exact et bibliothèques (écran, tactile, codec, SD), réglage du cycle de rafraîchissement e-paper, durée maximale d'un enregistrement, structure précise des fichiers et de `index.json`, détails du workflow n8n, schéma exact de l'API webhook, gestion de la batterie et seuils d'alerte.
