#include "core/sync_report.h"

SyncProblem problemFromWifi(WifiResult r) {
    switch (r) {
        case WifiResult::NoneSaved: return SyncProblem::NoWifiSaved;
        case WifiResult::NotFound: return SyncProblem::WifiNotFound;
        case WifiResult::JoinFailed: return SyncProblem::WifiJoinFailed;
        case WifiResult::Ok: break;
    }
    return SyncProblem::None;
}

SyncProblem problemFromSync(SyncKind k) {
    switch (k) {
        case SyncKind::NetworkError: return SyncProblem::ServerUnreachable;
        case SyncKind::AuthFailed: return SyncProblem::AuthFailed;
        case SyncKind::ServerError: return SyncProblem::ServerError;
        case SyncKind::LocalError: return SyncProblem::LocalError;
        case SyncKind::Ok:
        case SyncKind::Aborted: break;
    }
    return SyncProblem::None;
}

// At most `max` characters (not bytes); longer text ends with "..". Never cuts inside a UTF-8 sequence.
static std::string fit(const std::string& s, size_t max) {
    size_t chars = 0, cut = 0;
    for (size_t i = 0; i < s.size(); i++) {
        if (((unsigned char)s[i] & 0xC0) != 0x80) {
            if (chars == max - 2) cut = i;
            chars++;
        }
    }
    return chars <= max ? s : s.substr(0, cut) + "..";
}

void describeProblem(SyncProblem p, const std::string& detail, std::string& l1, std::string& l2) {
    switch (p) {
        case SyncProblem::None: l1.clear(); l2.clear(); return;
        case SyncProblem::LowBattery: l1 = "Batterie faible"; l2 = "Branche le chargeur"; return;
        case SyncProblem::ConfigIncomplete: l1 = "Réglages incomplets"; l2 = "Wi-Fi ou clé OpenAI"; return;
        case SyncProblem::NoWifiSaved: l1 = "Aucun Wi-Fi enregistré"; l2 = "Menu > Réglages"; return;
        case SyncProblem::WifiNotFound: l1 = "Réseau Wi-Fi introuvable"; l2 = "Nom exact dans Réglages"; return;
        case SyncProblem::WifiJoinFailed: l1 = "Connexion Wi-Fi échouée"; l2 = "Mot de passe Wi-Fi ?"; return;
        case SyncProblem::ServerUnreachable: l1 = "Serveur injoignable"; l2 = detail.empty() ? "Vérifie l'URL" : fit(detail, 24); return;
        case SyncProblem::AuthFailed: l1 = detail == "openai" ? "Clé OpenAI refusée" : "Jeton refusé"; l2 = "Vérifie-le dans Réglages"; return;
        case SyncProblem::ServerError: l1 = "Réponse serveur refusée"; l2 = detail.empty() ? "Réponse inutilisable" : fit(detail, 24); return;
        case SyncProblem::LocalError: l1 = "Fichier audio vide"; l2 = "cette idée est ignorée"; return;
    }
}

std::string httpStatusDetail(int status) {
    return status > 0 && status != 200 ? "Code HTTP " + std::to_string(status) : "";
}

std::string serverLabel(const std::string& host, int port, bool https) {
    return port == (https ? 443 : 80) ? host : host + ":" + std::to_string(port);
}
