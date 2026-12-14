#pragma once

#include <ArduinoJson.h>

namespace micro_radar {
// Public settings and backups must never contain reusable credentials.
inline void redactConfigSecrets(JsonDocument& doc) {
  doc["wifiPasswordConfigured"] = doc["wifiPassword"].is<const char*>() && doc["wifiPassword"].as<const char*>()[0];
  doc["geoapifyKeyConfigured"] = doc["geoapifyApiKey"].is<const char*>() && doc["geoapifyApiKey"].as<const char*>()[0];
  doc["adminPasswordConfigured"] = doc["adminPasswordHash"].is<const char*>() && doc["adminPasswordHash"].as<const char*>()[0];
  doc.remove("wifiPassword");
  doc.remove("geoapifyApiKey");
  doc.remove("adminPasswordHash");
}

template <typename Text>
inline void updateGeoapifySecret(Text& stored, const Text& submitted, bool clear) {
  if (clear) stored = "";
  else if (submitted.length()) stored = submitted;
}
}  // namespace micro_radar
