#include <cassert>
#include <cmath>
#include <string>
#include "web/ConfigSecrets.h"
#include "flight/AirframesAuth.h"
#include "config/SetupProgress.h"

int main(int argc, char** argv) {
  assert(argc == 2);
  const std::string scenario = argv[1];
  using namespace micro_radar;
  if (scenario == "redaction") {
    JsonDocument doc;
    doc["wifiSsid"] = "Office";
    doc["wifiPassword"] = "private-wifi-password";
    doc["geoapifyApiKey"] = "private-map-key";
    doc["airframesApiKey"] = "private-airframes-key";
    doc["adminPasswordHash"] = "private-admin-hash";
    doc["homeLat"] = 45.4;
    doc["rangeNm"] = 75;
    redactConfigSecrets(doc);
    assert(doc["wifiPassword"].isNull() && doc["geoapifyApiKey"].isNull() && doc["adminPasswordHash"].isNull());
    assert(doc["airframesApiKey"].isNull() && doc["airframesKeyConfigured"] == true);
    assert(doc["wifiPasswordConfigured"] == true && doc["geoapifyKeyConfigured"] == true && doc["adminPasswordConfigured"] == true);
    assert(doc["homeLat"] == 45.4 && doc["rangeNm"] == 75 && doc["wifiSsid"] == "Office");
    std::string out;
    serializeJson(doc, out);
    assert(out.find("private-") == std::string::npos);
    JsonDocument imported;
    assert(!deserializeJson(imported, out));
    assert(imported["geoapifyApiKey"].isNull()); // Import leaves saved credentials untouched.
    assert(imported["airframesApiKey"].isNull());
    assert(imported["rangeNm"] == 75);
  } else if (scenario == "empty_secrets") {
    JsonDocument doc;
    doc["wifiPassword"] = "";
    doc["geoapifyApiKey"] = nullptr;
    redactConfigSecrets(doc);
    assert(doc["wifiPasswordConfigured"] == false && doc["geoapifyKeyConfigured"] == false && doc["adminPasswordConfigured"] == false);
    assert(doc["airframesKeyConfigured"] == false && doc["airframesApiKey"].isNull());
    assert(doc["wifiPassword"].isNull() && doc["geoapifyApiKey"].isNull());
  } else if (scenario == "secret_update") {
    std::string key = "saved-map-key";
    updateConfigSecret(key, std::string(), false);
    assert(key == "saved-map-key");
    updateConfigSecret(key, std::string("new-map-key"), false);
    assert(key == "new-map-key");
    updateConfigSecret(key, std::string("ignored"), true);
    assert(key.empty());
  } else if (scenario == "airframes_auth") {
    using namespace micro_radar::flight;
    assert(validAirframesApiKey("") && validAirframesApiKey("af_test-only-credential"));
    assert(!validAirframesApiKey("key\r\nInjected: header") && !validAirframesApiKey("key with spaces"));
    assert(validAirframesApiKey(std::string(512,'a').c_str()));
    assert(!validAirframesApiKey(std::string(513,'a').c_str()));
    struct Http {
      std::string header,value;
      void addHeader(const char* name,const char* key) {header=name;value=key;}
    };
    for (const char* path:{"messages/search","flights/123"}) {
      Http http;
      const std::string url=std::string("https://api.airframes.io/v1/")+path;
      assert(authenticateAirframesRequest(http,url.c_str(),"test-only-key"));
      assert(http.header=="X-API-Key" && http.value=="test-only-key");
      Http missing;
      assert(!authenticateAirframesRequest(missing,url.c_str(),""));
      assert(!authenticateAirframesRequest(missing,url.c_str(),"key\ninvalid"));
      assert(missing.header.empty());
    }
    for(const char* url:{"https://api.adsbdb.com/v0/callsign/AF174","https://api.airframes.io.evil.test/","http://api.airframes.io/"}) {
      Http http;
      authenticateAirframesRequest(http,url,"test-only-key");
      assert(http.header.empty() && http.value.empty());
    }
  } else if (scenario == "setup_progress") {
    struct Config {std::string wifiSsid;bool setupCompleted=false,locationConfigured=false;};
    JsonDocument old;
    Config fresh;
    readSetupProgress(old,fresh);
    assert(!fresh.setupCompleted && !fresh.locationConfigured);
    Config existing;existing.wifiSsid="saved-network";
    readSetupProgress(old,existing);
    assert(existing.setupCompleted && existing.locationConfigured);
    JsonDocument unfinished;
    unfinished["setupCompleted"]=false;unfinished["locationConfigured"]=false;
    readSetupProgress(unfinished,existing);
    assert(!existing.setupCompleted && !existing.locationConfigured);
    assert(!setupCanFinish(false,false) && !setupCanFinish(true,false) && !setupCanFinish(false,true));
    assert(setupCanFinish(true,true));
    existing.setupCompleted=true;existing.locationConfigured=true;
    writeSetupProgress(unfinished,existing);
    Config rebooted;readSetupProgress(unfinished,rebooted);
    assert(rebooted.setupCompleted && rebooted.locationConfigured);
    assert(existing.wifiSsid=="saved-network");
  } else if (scenario == "partial_toggles") {
    assert(submittedConfigToggle(false,"",true,true)); // Omitted section stays unchanged.
    assert(!submittedConfigToggle(false,"",true,false));
    assert(!submittedConfigToggle(true,"0",true,true)); // Explicit off must work.
    assert(submittedConfigToggle(true,"1",true,false));
    assert(!submittedConfigToggle(false,"",false,true)); // Legacy whole-form semantics.
    assert(submittedConfigToggle(true,"on",false,false));
  } else if (scenario == "patched_numeric") {
    // Untrusted import strings exercise the numeric conversion fixed in 7.2.2.
    const std::string value = "1e-" + std::string(512, '9');
    JsonDocument doc;
    assert(!deserializeJson(doc, "{\"homeLat\":\"" + value + "\"}"));
    const double latitude = doc["homeLat"].as<double>();
    assert(std::isfinite(latitude) && latitude == 0.0);
  } else assert(false);
}
