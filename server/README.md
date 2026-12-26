# AliceAI — serveur (n8n)

## Contrat du webhook

`POST <URL publique HTTPS de n8n>/webhook/aliceai`

| | |
|---|---|
| En-tête | `Authorization: Bearer <jeton de l'appareil>` (Header Auth n8n) |
| Corps | multipart : `id` (chaîne), `recorded_at` (ISO 8601 UTC), `audio` (WAV mono 16 kHz 16 bits) |
| 200 | `{ "id", "titre", "resume", "tags": [], "taches": [{ "texte", "echeance" }], "texte" }` — `titre` jamais vide (« Note vide » si silence), `texte` peut être vide. `taches` est optionnel (0 à 8 actions, `echeance` = `AAAA-MM-JJ` ou `null`) : l'appareil les affiche dans la page Tâches du viewer. `rdv` est optionnel aussi : `[{ "texte", "date": "AAAA-MM-JJ", "heure": "HH:MM" ou null }]` (0 à 8 rendez-vous, date obligatoire), affichés dans la page Calendrier |
| 401/403 | jeton absent ou invalide (refus par le nœud Webhook) |
| 5xx | échec de transcription ou de structuration : l'appareil garde l'idée en attente |

## Installation

1. Dans n8n, importer `n8n/aliceai-workflow.json`.
2. Créer les identifiants dans n8n (jamais dans le fichier exporté) : **Header Auth** (nom `Authorization`, valeur `Bearer <jeton>`) pour le nœud Webhook, **OpenAI API** pour `Transcribe`, **Anthropic API** pour `Structure avec Claude`.
3. **Taille des envois** : 10 minutes de WAV font ≈ 19 Mo, et n8n limite les corps de requête à 16 Mo par défaut. Définir `N8N_PAYLOAD_SIZE_MAX=32` (Mo) dans l'environnement n8n sur Easypanel, puis redémarrer. Whisper accepte jusqu'à 25 Mo.
4. Activer le workflow (l'URL de production est `/webhook/aliceai`, pas `/webhook-test/`).

## Vérification (à faire avec l'URL réelle)

```bash
# 10 s de WAV de test en français, puis envoi
curl -sS -H "Authorization: Bearer $TOKEN" \
  -F id=20261202T143205-ab12 -F recorded_at=2026-12-02T14:32:05Z \
  -F audio=@sample.wav "$N8N_URL/webhook/aliceai"
# attendu : 200 et un JSON {id, titre, resume, tags, texte}

# sans jeton
curl -sS -o /dev/null -w "%{http_code}\n" -F audio=@sample.wav "$N8N_URL/webhook/aliceai"
# attendu : 403 (ou 401)

# envoi lourd (≈ 19 Mo, 10 min)
curl -sS -H "Authorization: Bearer $TOKEN" -F id=20261202T143205-ab13 \
  -F audio=@ten_minutes.wav "$N8N_URL/webhook/aliceai" -o /dev/null -w "%{http_code}\n"
# attendu : 200 (413 = N8N_PAYLOAD_SIZE_MAX trop bas)
```

## État

Workflow écrit, **pas encore importé ni testé** sur ton instance n8n (URL et identifiants requis). Le firmware est testé contre le mock local ci-dessous.

## Service sans n8n (transcription OpenAI)

`transcribe_service.py` répond au même contrat que le webhook n8n (même chemin `/webhook/aliceai`, même jeton) : WAV → OpenAI (`gpt-4o-mini-transcribe`, français) → résumé/tâches/rdv par Claude Haiku si `ANTHROPIC_API_KEY` est défini, sinon par `gpt-4o-mini` d'OpenAI (même prompt que le workflow) → JSON. Transcription en échec : 502, l'appareil garde l'idée en attente. Résumé en échec : la note garde le début du texte comme titre. Pour l'utiliser, il suffit de changer l'URL du serveur dans les Réglages de l'appareil ; n8n reste utilisable en parallèle.

Variables d'environnement (jamais dans le dépôt) : `DEVICE_TOKEN` (le même jeton que dans l'appareil), `OPENAI_API_KEY`. Facultatif : `ANTHROPIC_API_KEY` (Claude Haiku pour la structuration). Aussi facultatif : `TRANSCRIBE_MODEL` (`whisper-1` ou `gpt-4o-transcribe` possibles), `STRUCTURE_MODEL`.

Easypanel (sans dépôt git) : dans ton projet, **+ Service → App**, nom `aliceai-transcribe`. Onglet **Source** → **Dockerfile** → coller tout le contenu de `easypanel.Dockerfile` (régénéré par `python3 make_easypanel_dockerfile.py` après chaque modification du service). Onglet **Environment** : `DEVICE_TOKEN=<jeton>`, `OPENAI_API_KEY=<clé>` (facultatif : `ANTHROPIC_API_KEY`). Onglet **Domains** : un domaine HTTPS pointant vers le port **8080**. **Deploy**. L'URL de l'appareil devient `https://<domaine>/webhook/aliceai`, avec le même jeton dans ses Réglages. Générer un vrai jeton : `openssl rand -hex 24` (pas `test-token`). Taille max 25 Mo (limite OpenAI), soit environ 13 minutes de WAV 16 kHz.

Essai local : `pip install -r requirements.txt`, puis `DEVICE_TOKEN=... OPENAI_API_KEY=... uvicorn transcribe_service:app --host 0.0.0.0 --port 8080` (`--host 0.0.0.0` est indispensable : sans lui l'appareil ne peut pas joindre le Mac) ; URL de l'appareil `http://<ip-du-mac>:8080/webhook/aliceai`. Test automatique sans clés (faux OpenAI/Anthropic locaux) : `python3 test_transcribe_service.py`.

Essayé le 2026-12-03 avec la vraie API OpenAI (échantillon vocal `sample_fr2.wav`) et avec l'appareil : transcription, titre, résumé, tâche et rendez-vous corrects. Déployé sur Easypanel le 2026-12-03 (App `aliceai-transcribe`, port de domaine **8080** : à 80 le proxy renvoie 502) et validé avec l'appareil.

## Synchro Google Agenda (service Python seulement)

Route `POST /agenda/sync` (même jeton). L'appareil envoie ses rendez-vous du mois qui vient (aujourd'hui + 30 jours, toujours un mois glissant), le serveur parle à Google et renvoie les changements. **Seuls le titre, la date et l'heure circulent** : jamais la description, le lieu ni les invités.

| Sens | Ce qui se passe |
|---|---|
| AliceAI → Google | un rendez-vous dicté crée un évènement (1 h, ou journée entière sans heure). Si la réponse se perd, l'évènement existant est repris, jamais dupliqué. |
| Google → AliceAI | un titre ou une heure modifié dans Google met à jour le rendez-vous de la note ; un évènement supprimé dans Google le retire. Les évènements Google qui ne viennent pas d'AliceAI s'affichent dans la page Calendrier du viewer (badge « Google »). |
| Conflit | **Google gagne** (l'appareil ne peut pas modifier un rendez-vous). |
| Pas propagé | supprimer une note sur l'appareil ne supprime pas l'évènement Google. |

Déclenchement : après chaque envoi de notes réussi (même session Wi-Fi, aucun écran d'erreur si ça échoue), et bouton **Synchroniser Google** dans la page Calendrier du viewer. Il faut l'URL du serveur et le jeton dans les Réglages de l'appareil (le mode « clé OpenAI seule » n'a pas de serveur). Un workflow n8n n'a pas cette route.

Variables d'environnement du service (jamais dans le dépôt) : `GOOGLE_CLIENT_ID`, `GOOGLE_CLIENT_SECRET`, `GOOGLE_REFRESH_TOKEN`. Facultatif : `GOOGLE_CALENDAR_ID` (défaut `primary`), `TZ_NAME` (défaut `Europe/Paris`, **le même fuseau que l'appareil**). Sans les trois premières, la route répond 501 et le reste du service ne change pas.

Obtenir les identifiants Google (une fois) :
1. [console.cloud.google.com](https://console.cloud.google.com) : créer un projet, activer **Google Calendar API**, écran de consentement OAuth « Externe », puis des identifiants **ID client OAuth** de type « Application Web » avec l'URI de redirection `https://developers.google.com/oauthplayground`.
2. **Passer l'écran de consentement en « En production »** (sinon Google expire le jeton de rafraîchissement au bout de 7 jours). Pour un usage personnel, l'avertissement « application non validée » est normal.
3. Sur [developers.google.com/oauthplayground](https://developers.google.com/oauthplayground) : roue dentée → **Use your own OAuth credentials**, coller l'ID et le secret ; autoriser le scope `https://www.googleapis.com/auth/calendar.events` ; **Exchange authorization code for tokens** ; copier le **Refresh token**.
4. Easypanel : ajouter les trois variables dans l'onglet Environment, redéployer (`easypanel.Dockerfile` régénéré).

Test sans Google : `python3 test_agenda_sync.py` (faux Google local). Côté appareil : `pio test -e native -f test_agenda`. Vérifié avec le vrai Google Agenda et l’appareil le 2026-12-26. Easypanel ne suit pas le dépôt : après chaque changement du service, recoller `easypanel.Dockerfile` et redéployer.

## Mock local

`server/mock_webhook.py` imite le webhook (même contrat, note canned) pour tester l'appareil sans n8n :
`MOCK_TOKEN=test-token MOCK_DELAY=0 python3 server/mock_webhook.py 8787`, puis URL `http://<ip-du-mac>:8787/webhook/aliceai` dans le portail de l'appareil.

## Recette (2026-12-03, appareil flashé, serveur = mock)

| # | Critère | Résultat |
|---|---------|----------|
| 1 | Idée hors ligne puis retour du Wi-Fi : note structurée visible sur l'appareil et dans le viewer | OK avec le mock (EN ATTENTE 1 → 0, titre/résumé/tags dans le viewer). **Pas encore avec n8n réel** (transcription Whisper non testée). |
| 2 | Coupure en plein enregistrement : audio récupérable | OK (reset matériel pendant l'enregistrement ; au démarrage, WAV de 5,0 s valide avec de la voix, état en attente). Vraie coupure d'alimentation non testée. |
| 3 | Jeton invalide ou serveur arrêté : rien n'est perdu | OK pour le jeton invalide (401, note reste en attente, `.wav` intact). Serveur arrêté : couvert par le cas réseau (timeout), non rejoué séparément. |
| 4 | Renvoi après coupure en plein envoi : pas de doublon | OK : le mock a reçu deux fois le même identifiant, l'appareil affiche IDÉES 2 / EN ATTENTE 0, aucune note en plus (écrasement par identifiant). |
| 5 | Tap → début d'enregistrement < ~1 s, appareil réveillé | Réveil par tap OK, premier tap lance l'enregistrement. **Latence non chronométrée** (ressenti uniquement). |
| 6 | Aucune clé API dans le firmware | OK : aucune clé, aucun jeton, aucun nom de Wi-Fi dans `firmware.bin` (`strings` avec motifs précis ; `grep -i "sk-"` seul donne des faux positifs `TLS-PSK-`). |

Autres vérifications faites sur l'appareil : viewer (401 sans mot de passe, 400 sur identifiant forgé ou traversée de chemin, Range 206/416, recherche sans accent, suppression qui retire la note de l'index), carte SD retirée à chaud (message clair puis reprise sans redémarrage), portail de configuration depuis un téléphone.

**Non mesuré** : courant en veille et autonomie à 5 idées par jour (pas d'ampèremètre) ; voir l'en-tête de `src/hal/power.cpp`.
**Non fait** : import et test du workflow n8n sur ton instance ; un réseau « invité » isole les appareils entre eux et empêche d'ouvrir le viewer (utiliser un réseau principal ou un partage de connexion).
