#pragma once
#include <stdint.h>
#include <stddef.h>
class WebServer;

namespace integrations {
constexpr size_t MAX_SYMBOLS = 8;
constexpr size_t SYMBOL_SIZE = 12;
struct SpotifyConfig {
  char client_id[65];
  char refresh_token[2049];
  uint32_t revision;
};
struct StockConfig {
  char key[129];
  char secret[129];
  char symbols[MAX_SYMBOLS][SYMBOL_SIZE];
  uint8_t count;
  uint32_t revision;
};
// Startup/NVS entry points must run on an internal-stack task. Large state is
// PSRAM-only; allocation failure leaves snapshots absent and HTTP saves fail.
void begin();
// Register once, before server.begin(). Owns POST ingestion before SDK body
// buffering (Arduino-ESP32 3.3.12 early canHandle API); no collected-header edits.
// POST writes bounded raw HTTP and closes; SDK response state is GET-only.
void registerRoutes(WebServer &server);
// Task-safe snapshots; revision is provided even when credentials are absent.
// Secrets are never returned by the HTTP GET endpoint or written to logs.
bool spotify(SpotifyConfig &out);
bool stocks(StockConfig &out);
uint32_t spotifyRevision();
uint32_t stockRevision();
// Atomic compare-and-save rotated token. Reject stale worker results after edits/clear.
// Performs NVS I/O synchronously: dispatch here from an internal-stack task.
bool updateSpotifyRefresh(const char *token, uint32_t expected_revision);
} // namespace integrations
