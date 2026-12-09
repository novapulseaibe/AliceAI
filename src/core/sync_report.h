#pragma once
#include <string>
#include "core/sync_policy.h"

// Why a sync did not happen, in words the e-paper screen can show. Pure logic, no hardware.

enum class WifiResult { Ok, NoneSaved, NotFound, JoinFailed };

enum class SyncProblem {
    None,
    LowBattery,        // Wi-Fi is cut below 15 %
    ConfigIncomplete,  // Wi-Fi, server URL or token missing
    NoWifiSaved,
    WifiNotFound,      // none of the saved networks is visible
    WifiJoinFailed,    // visible but the join timed out (wrong password, weak signal)
    ServerUnreachable,
    AuthFailed,
    ServerError,
    LocalError,
};

SyncProblem problemFromWifi(WifiResult r);
SyncProblem problemFromSync(SyncKind k);   // Ok and Aborted (user touch) are not problems

// Two lines of at most 24 characters each, empty for SyncProblem::None.
// `detail`: host:port for ServerUnreachable, "Code HTTP n" (or empty) for ServerError; ignored otherwise.
void describeProblem(SyncProblem p, const std::string& detail, std::string& line1, std::string& line2);

std::string httpStatusDetail(int status);   // "Code HTTP 404"; empty for 200 and for "no status"
std::string serverLabel(const std::string& host, int port, bool https);   // "host" or "host:port" when not the default port
