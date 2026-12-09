#pragma once

enum class SyncKind {
    Ok,
    AuthFailed,     // 401/403: every note will fail the same way
    ServerError,    // this note was refused or the reply was unusable
    NetworkError,   // no connection, cut transfer, timeout
    LocalError,     // this note cannot be sent from here (WAV missing or empty)
    Aborted,        // the user touched the screen: recording comes first
};

// A failure that only concerns one note must not block the notes recorded after it.
inline bool syncStopsQueue(SyncKind k) {
    return k == SyncKind::AuthFailed || k == SyncKind::NetworkError || k == SyncKind::Aborted;
}
