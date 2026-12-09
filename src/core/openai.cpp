#include "core/openai.h"
#include <cctype>
#include <ArduinoJson.h>

static const char* kTranscribeModel = "gpt-4o-mini-transcribe";
static const char* kStructureModel = "gpt-4o-mini";

// Keep in step with SYSTEM in server/transcribe_service.py.
static const char* kSystem =
    "Tu structures une note vocale en francais. Reponds uniquement par un objet JSON {\"titre\": string (max 60 caracteres, "
    "non vide), \"resume\": string (1 a 2 phrases), \"tags\": string[] (0 a 5 mots-cles courts en minuscules), "
    "\"taches\": [{\"texte\": string (action concrete, max 100 caracteres), \"echeance\": string AAAA-MM-JJ ou null}] (0 a 8 taches), "
    "\"rdv\": [{\"texte\": string (max 100 caracteres), \"date\": string AAAA-MM-JJ, \"heure\": string HH:MM ou null}] (0 a 8 rendez-vous)}. "
    "Une tache est une action que la personne dit devoir faire. Un rendez-vous est un evenement a date fixe (reunion, medecin, "
    "anniversaire), distinct des taches. Ne rien inventer : un rendez-vous exige une date dite ou deduite de la date de la note, "
    "sinon ne pas le lister. echeance : une date AAAA-MM-JJ uniquement si elle est dite ou se deduit de la date de la note, sinon "
    "null. Pour « demain », « vendredi », « lundi prochain », etc., prends la date exacte dans le calendrier ci-dessous : "
    "le prochain jour nomme, jamais une date passee ni un autre jour de la semaine. "
    "Ne reformule pas les faits, ne rien inventer. Date de la note : ";

bool isValidApiKey(const std::string& key) {
    if (key.size() < 4 || key.compare(0, 3, "sk-") != 0) return false;
    for (unsigned char c : key) if (!isalnum(c) && c != '-' && c != '_') return false;
    return true;
}

std::string maskApiKey(const std::string& key) {
    return key.size() < 12 ? "sk-..." : "sk-..." + key.substr(key.size() - 4);
}

std::string calendarHint(time_t recordedAt) {
    static const char* days[] = {"dimanche", "lundi", "mardi", "mercredi", "jeudi", "vendredi", "samedi"};
    struct tm base;
    localtime_r(&recordedAt, &base);
    std::string out;
    for (int i = 0; i <= 14; i++) {
        struct tm d = base;
        d.tm_mday += i;
        d.tm_hour = 12;       // noon: a daylight-saving change cannot move the date
        d.tm_isdst = -1;
        mktime(&d);           // normalises month ends and fills tm_wday
        char date[16];
        strftime(date, sizeof date, "%Y-%m-%d", &d);
        if (i == 1) out += ". Calendrier : ";
        if (i > 1) out += ", ";
        out += std::string(days[d.tm_wday]) + " " + date;
    }
    return out;
}

Multipart buildTranscriptionMultipart(const std::string& b) {
    auto field = [&](const char* name, const char* value) {
        return "--" + b + "\r\nContent-Disposition: form-data; name=\"" + name + "\"\r\n\r\n" + value + "\r\n";
    };
    Multipart m;
    m.contentType = "multipart/form-data; boundary=" + b;
    m.head = field("model", kTranscribeModel) + field("language", "fr") + field("response_format", "json") +
             "--" + b + "\r\nContent-Disposition: form-data; name=\"file\"; filename=\"note.wav\"\r\n" +
             "Content-Type: audio/wav\r\n\r\n";
    m.tail = "\r\n--" + b + "--\r\n";
    return m;
}

bool parseTranscription(const std::string& body, std::string& textOut) {
    JsonDocument doc;
    if (deserializeJson(doc, body) != DeserializationError::Ok || !doc["text"].is<const char*>()) return false;
    std::string t = doc["text"].as<const char*>();
    size_t first = t.find_first_not_of(" \t\r\n"), last = t.find_last_not_of(" \t\r\n");
    textOut = first == std::string::npos ? "" : t.substr(first, last - first + 1);
    return true;
}

std::string buildStructureRequest(const std::string& transcript, const std::string& hint) {
    JsonDocument doc;
    doc["model"] = kStructureModel;
    doc["response_format"]["type"] = "json_object";
    doc["messages"][0]["role"] = "system";
    doc["messages"][0]["content"] = kSystem + hint;
    doc["messages"][1]["role"] = "user";
    doc["messages"][1]["content"] = transcript;
    std::string out;
    serializeJson(doc, out);
    return out;
}

std::string openAiNoteJson(const std::string& id, const std::string& transcript, const std::string& chatBody) {
    JsonDocument chat, note, out;
    if (deserializeJson(chat, chatBody) == DeserializationError::Ok) {
        const char* content = chat["choices"][0]["message"]["content"] | "";
        if (deserializeJson(note, content) != DeserializationError::Ok) note.clear();
    }
    if (note.is<JsonObject>()) out.set(note);
    out["id"] = id;
    out["texte"] = transcript;
    if (std::string(out["titre"] | "").empty()) {
        size_t cut = transcript.size() < 60 ? transcript.size() : 60;
        while (cut > 0 && cut < transcript.size() && ((unsigned char)transcript[cut] & 0xC0) == 0x80) cut--;
        out["titre"] = transcript.empty() ? std::string("Note vide") : transcript.substr(0, cut);
    }
    std::string s;
    serializeJson(out, s);
    return s;
}
