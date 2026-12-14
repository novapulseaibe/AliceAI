#pragma once

// Local web viewer on port 80, HTTP Basic auth (user "aliceai", password = the viewer password from the portal).
// Routes: GET / | /app.js | /app.css | /api/notes | /api/notes/<id>/audio (Range) | /api/notes/<id>/note,
//         DELETE /api/notes/<id>, GET /api/agenda, PUT /api/agenda/sync (two-way Google Calendar sync, see core/agenda.h). Needs Wi-Fi already up.
bool viewerStart();      // false when no viewer password is configured (the viewer never runs open)
void viewerLoop();       // call often; stops itself after 10 minutes without a request
void viewerStop();
bool viewerRunning();
