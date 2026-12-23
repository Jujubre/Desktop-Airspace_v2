#pragma once

#include <ArduinoJson.h>
#include <string.h>

namespace micro_radar {
// Public settings and backups must never contain reusable credentials.
inline void redactConfigSecrets(JsonDocument& doc) {
  doc["wifiPasswordConfigured"] = doc["wifiPassword"].is<const char*>() && doc["wifiPassword"].as<const char*>()[0];
  doc["geoapifyKeyConfigured"] = doc["geoapifyApiKey"].is<const char*>() && doc["geoapifyApiKey"].as<const char*>()[0];
  doc["airframesKeyConfigured"] = doc["airframesApiKey"].is<const char*>() && doc["airframesApiKey"].as<const char*>()[0];
  doc["adminPasswordConfigured"] = doc["adminPasswordHash"].is<const char*>() && doc["adminPasswordHash"].as<const char*>()[0];
  doc.remove("wifiPassword");
  doc.remove("geoapifyApiKey");
  doc.remove("airframesApiKey");
  doc.remove("adminPasswordHash");
}

template <typename Text>
inline void updateConfigSecret(Text& stored, const Text& submitted, bool clear) {
  if (clear) stored = "";
  else if (submitted.length()) stored = submitted;
}
inline bool submittedConfigToggle(bool present,const char* value,bool partial,bool previous) {
  if(partial && !present) return previous;
  return present && strcmp(value,"0")!=0;
}
}  // namespace micro_radar
