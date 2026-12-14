#include <cassert>
#include <cmath>
#include <string>
#include "web/ConfigSecrets.h"

int main(int argc, char** argv) {
  assert(argc == 2);
  const std::string scenario = argv[1];
  using namespace micro_radar;
  if (scenario == "redaction") {
    JsonDocument doc;
    doc["wifiSsid"] = "Office";
    doc["wifiPassword"] = "private-wifi-password";
    doc["geoapifyApiKey"] = "private-map-key";
    doc["adminPasswordHash"] = "private-admin-hash";
    doc["homeLat"] = 45.4;
    doc["rangeNm"] = 75;
    redactConfigSecrets(doc);
    assert(doc["wifiPassword"].isNull() && doc["geoapifyApiKey"].isNull() && doc["adminPasswordHash"].isNull());
    assert(doc["wifiPasswordConfigured"] == true && doc["geoapifyKeyConfigured"] == true && doc["adminPasswordConfigured"] == true);
    assert(doc["homeLat"] == 45.4 && doc["rangeNm"] == 75 && doc["wifiSsid"] == "Office");
    std::string out;
    serializeJson(doc, out);
    assert(out.find("private-") == std::string::npos);
    JsonDocument imported;
    assert(!deserializeJson(imported, out));
    assert(imported["geoapifyApiKey"].isNull()); // Import leaves saved credentials untouched.
    assert(imported["rangeNm"] == 75);
  } else if (scenario == "empty_secrets") {
    JsonDocument doc;
    doc["wifiPassword"] = "";
    doc["geoapifyApiKey"] = nullptr;
    redactConfigSecrets(doc);
    assert(doc["wifiPasswordConfigured"] == false && doc["geoapifyKeyConfigured"] == false && doc["adminPasswordConfigured"] == false);
    assert(doc["wifiPassword"].isNull() && doc["geoapifyApiKey"].isNull());
  } else if (scenario == "secret_update") {
    std::string key = "saved-map-key";
    updateGeoapifySecret(key, std::string(), false);
    assert(key == "saved-map-key");
    updateGeoapifySecret(key, std::string("new-map-key"), false);
    assert(key == "new-map-key");
    updateGeoapifySecret(key, std::string("ignored"), true);
    assert(key.empty());
  } else if (scenario == "patched_numeric") {
    // Untrusted import strings exercise the numeric conversion fixed in 7.2.2.
    const std::string value = "1e-" + std::string(512, '9');
    JsonDocument doc;
    assert(!deserializeJson(doc, "{\"homeLat\":\"" + value + "\"}"));
    const double latitude = doc["homeLat"].as<double>();
    assert(std::isfinite(latitude) && latitude == 0.0);
  } else assert(false);
}
