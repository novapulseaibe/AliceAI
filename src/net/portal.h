#pragma once

// Setup portal: Wi-Fi access point "AliceAI-setup" (WPA2, random password shown on the e-paper) serving one form
// (up to 5 Wi-Fi networks, webhook URL, token, viewer password, timezone). Saved to NVS, then the board restarts.
// Returns false, without changes, when the BOOT button is pressed or after 10 minutes: capture must never be blocked.
bool portalRun();
