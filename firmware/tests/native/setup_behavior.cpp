#include <assert.h>
#include <string>
#include "WiFi.h"
#include "network/WifiSetup.h"
#include "network/PortalDns.h"
#include "ui/TouchGesture.h"

uint32_t fakeNow = 0;
FakeSerial Serial;
FakeWiFi WiFi;
bool dnsActive = false;

void advance(micro_radar::WifiSetup& setup, uint32_t ms) {
  fakeNow += ms;
  setup.tick(fakeNow);
}

int main(int argc, char** argv) {
  using namespace micro_radar;
  assert(argc == 2);
  const std::string scenario = argv[1];
  WifiSetup setup;
  if (scenario == "first_boot") {
    setup.begin("", "", false);
    assert(!setup.active() && !setup.apReady() && !setup.hasSavedNetwork());
    assert(!dnsActive && WiFi.currentMode == WIFI_STA && WiFi.apAttempts == 0);
    assert(setup.takeMenuRequest() && !setup.takeMenuRequest());
    advance(setup, 600000);
    assert(WiFi.connections == 0 && WiFi.reconnects == 0 && WiFi.apAttempts == 0);
  } else if (scenario == "guided_setup") {
    setup.begin("", "", false);
    assert(setup.initialSetup() && setup.takeMenuRequest());
    setup.startSetup();
    assert(dnsActive && setup.takeMenuRequest() && !setup.phoneConnected());
    uint8_t query[] = {0x12,0x34,1,0,0,1,0,0,0,0,0,1, 1,'a',0,0,1,0,1, 0,0,41,4,208,0,0,0,0,0,0};
    uint8_t reply[288], ip[] = {192,168,4,1};
    assert(portalReply(query,sizeof(query),ip,reply)==35);
    assert(reply[7]==1 && reply[11]==0 && !memcmp(reply+31,ip,4));
    query[16]=28;
    assert(portalReply(query,19,ip,reply)==19 && reply[7]==0);
    assert(portalReply(query,18,ip,reply)==0);
    query[12]=0xc0;
    assert(portalReply(query,sizeof(query),ip,reply)==0);
    WiFi.clients = 1;
    assert(setup.phoneConnected());
    WiFi.clients = 0;
    assert(!setup.phoneConnected() && setup.active());
    WiFi.clients = 1;
    setup.updateCredentials("Home", "secret", false);
    assert(setup.takeMenuRequest() && setup.phoneConnected());
    WiFi.stationIp.value = 0;
    WiFi.currentStatus = WL_CONNECTED;
    advance(setup, 100);
    assert(setup.active() && !setup.connected() && !setup.takeCloseRequest());
    WiFi.stationIp.value = 1;
    advance(setup, 100);
    assert(setup.active() && setup.connected() && setup.phoneConnected() && setup.takeMenuRequest());
    advance(setup, WifiSetup::kHandoffMs - 1);
    assert(dnsActive && setup.active() && WiFi.apStops == 0);
    advance(setup, 1);
    assert(!setup.active() && setup.connected() && !setup.phoneConnected() && WiFi.apStops == 1);
    assert(!setup.takeCloseRequest() && setup.initialSetup());
    WiFi.currentStatus = WL_DISCONNECTED;
    advance(setup, 31000);
    assert(!setup.connected() && setup.takeMenuRequest() && WiFi.apAttempts == 1);
    WiFi.currentStatus = WL_CONNECTED;
    advance(setup, 100);
    assert(setup.takeMenuRequest() && !setup.takeCloseRequest());
    setup.updateCredentials("Home", "secret", true);
    assert(!setup.initialSetup() && setup.takeCloseRequest());
    setup.updateCredentials("Home", "secret", true);
    assert(!setup.takeCloseRequest() && WiFi.connections == 1);
  } else if (scenario == "handoff_timeout" || scenario == "handoff_loss" || scenario == "handoff_no_phone") {
    fakeNow = UINT32_MAX - 1500;
    setup.begin("", "", false);
    setup.startSetup();
    WiFi.clients = scenario == "handoff_no_phone" ? 0 : 1;
    if (scenario == "handoff_timeout") advance(setup, WifiSetup::kSetupDurationMs - 1000);
    setup.updateCredentials("Home", "secret", false);
    WiFi.currentStatus = WL_CONNECTED;
    advance(setup, 100);
    assert(setup.connected() && setup.active() == (WiFi.clients != 0));
    if (scenario == "handoff_loss") WiFi.currentStatus = WL_DISCONNECTED;
    advance(setup, 900);
    assert(!dnsActive && !setup.active() && WiFi.apStops == 1);
    assert(setup.connected() == (scenario != "handoff_loss"));
  } else if (scenario == "unfinished_reboot") {
    setup.begin("Home", "secret", false);
    assert(setup.initialSetup() && setup.takeMenuRequest() && setup.connecting());
    WiFi.currentStatus = WL_CONNECTED;
    advance(setup, 500);
    assert(setup.takeMenuRequest() && !setup.takeCloseRequest() && !setup.active());
    advance(setup, 600000);
    assert(setup.initialSetup() && !setup.takeCloseRequest() && !setup.takeMenuRequest());
  } else if (scenario == "missing_network") {
    setup.begin("Office", "saved-secret", true);
    assert(setup.connecting() && setup.takeMenuRequest());
    WiFi.currentStatus = WL_NO_SSID_AVAIL;
    advance(setup, 29999);
    assert(!setup.active() && !setup.takeMenuRequest());
    advance(setup, 1);
    assert(!setup.active() && setup.takeMenuRequest() && !setup.connecting());
    advance(setup, 600000);
    assert(!setup.active() && WiFi.apAttempts == 0 && !setup.takeMenuRequest());
    setup.retrySavedNetwork();
    assert(setup.connecting() && WiFi.autoReconnect && WiFi.currentMode == WIFI_STA);
    assert(WiFi.ssid == "Office" && WiFi.password == "saved-secret");
  } else if (scenario == "bad_password") {
    setup.begin("Office", "wrong-secret", true);
    advance(setup, 15000);
    assert(WiFi.reconnects == 1 && !setup.active());
    advance(setup, 15000);
    assert(!setup.active() && WiFi.apAttempts == 0);
    advance(setup, 600000);
    assert(WiFi.apAttempts == 0);
  } else if (scenario == "connection_loss") {
    setup.begin("Office", "secret", true);
    WiFi.currentStatus = WL_CONNECTED;
    advance(setup, 1000);
    assert(!setup.active() && setup.takeCloseRequest());
    assert(!setup.takeCloseRequest());
    setup.takeMenuRequest();
    WiFi.currentStatus = WL_DISCONNECTED;
    advance(setup, 30000);
    assert(!setup.active() && setup.takeMenuRequest() && WiFi.apAttempts == 0);
    advance(setup, 600000);
    assert(!setup.takeMenuRequest() && WiFi.apAttempts == 0);
  } else if (scenario == "manual_setup") {
    setup.begin("Office", "secret", true);
    WiFi.currentStatus = WL_CONNECTED;
    setup.startSetup();
    assert(setup.active() && setup.apReady() && setup.takeMenuRequest());
    assert(WiFi.currentMode == WIFI_AP && !WiFi.autoReconnect);
    advance(setup, 120000);
    assert(WiFi.reconnects == 0 && setup.secondsRemaining(fakeNow) == 180);
    setup.updateCredentials("Home", "home-secret", true);
    assert(setup.active() && setup.apReady() && WiFi.connections == 2);
    assert(WiFi.currentMode == WIFI_AP_STA && setup.connecting());
    assert(WiFi.ssid == "Home" && WiFi.password == "home-secret");
    assert(setup.secondsRemaining(fakeNow) == 180); // New credentials do not renew the lease.
    setup.updateCredentials("Home", "home-secret", true);
    assert(WiFi.connections == 2);
    WiFi.currentStatus = WL_CONNECTED;
    advance(setup, 1);
    assert(!setup.active() && !setup.apReady() && setup.takeCloseRequest());
    assert(WiFi.currentMode == WIFI_STA && WiFi.apStops == 1);
    advance(setup, 600000);
    assert(WiFi.apAttempts == 1); // Successful connection cannot reopen setup.
    setup.updateCredentials("Open", "", true);
    assert(WiFi.password.isEmpty() && WiFi.ssid == "Open" && !setup.active());
  } else if (scenario == "hotspot_failure") {
    WiFi.apSucceeds = false;
    setup.begin("", "", false);
    assert(WiFi.apAttempts == 0);
    setup.startSetup();
    assert(setup.active() && !setup.apReady());
    advance(setup, 4999);
    assert(WiFi.apAttempts == 1);
    WiFi.apSucceeds = true;
    advance(setup, 1);
    assert(setup.apReady() && WiFi.apAttempts == 2);
  } else if (scenario == "clock_wrap") {
    fakeNow = UINT32_MAX - 20000;
    setup.begin("Office", "secret", true);
    setup.startSetup();
    advance(setup, WifiSetup::kSetupDurationMs - 1);
    assert(setup.active() && setup.secondsRemaining(fakeNow) == 1);
    advance(setup, 1);
    assert(!setup.active() && !setup.apReady() && setup.secondsRemaining(fakeNow) == 0);
    advance(setup, 600000);
    assert(WiFi.apAttempts == 1);
  } else if (scenario == "hotspot_timeout") {
    setup.begin("Office", "secret", true);
    setup.startSetup();
    assert(setup.secondsRemaining(fakeNow) == 300);
    advance(setup, 299999);
    assert(setup.active() && setup.secondsRemaining(fakeNow) == 1);
    advance(setup, 1);
    assert(!dnsActive && !setup.active() && !setup.apReady() && WiFi.currentMode == WIFI_STA);
    assert(WiFi.autoReconnect && WiFi.connections == 2); // Resume saved Wi-Fi.
    advance(setup, 600000);
    assert(WiFi.apAttempts == 1);
    setup.startSetup(); // Only another physical action may reopen it.
    assert(setup.active() && setup.secondsRemaining(fakeNow) == 300 && WiFi.apAttempts == 2);
  } else if (scenario == "failed_join_timeout") {
    setup.begin("", "", false);
    setup.startSetup();
    advance(setup, 200000);
    setup.updateCredentials("Wrong", "bad-password", false);
    advance(setup, 99999);
    assert(setup.active() && setup.secondsRemaining(fakeNow) == 1);
    advance(setup, 1);
    assert(!setup.active() && WiFi.currentMode == WIFI_STA && WiFi.apAttempts == 1);
  } else if (scenario == "manual_stop") {
    setup.begin("Office", "secret", true);
    setup.startSetup();
    setup.stopSetup();
    assert(!setup.active() && !setup.apReady() && setup.connecting());
    assert(WiFi.currentMode == WIFI_STA && WiFi.connections == 2);
    advance(setup, 600000);
    assert(WiFi.apAttempts == 1);
  } else if (scenario == "gestures") {
    assert(isSetupSwipe(240, 60, 245, 160));
    assert(isSetupSwipe(160, 140, 200, 220));
    assert(!isSetupSwipe(240, 60, 245, 130));
    assert(!isSetupSwipe(240, 200, 245, 400));
    assert(!isSetupSwipe(240, 100, 245, 20));
    assert(!isSetupSwipe(240, 60, 400, 160));
    assert(!isSetupSwipe(240, 440, 240, 460));
    assert(!isTouchDrag(240, 440, 245, 443));
    assert(isTouchDrag(240, 440, 240, 400));
    assert(setupActionAt(240, 326) == SetupAction::StartWifi);
    assert(setupActionAt(240, 405) == SetupAction::RetryWifi);
    assert(setupActionAt(240, 414) == SetupAction::None);
    assert(setupActionAt(240, 430) == SetupAction::Back);
    assert(setupActionAt(90, 326) == SetupAction::None);
    // A physical downward swipe must work at each display rotation.
    const TouchPoint starts[] = {{240, 60}, {419, 240}, {239, 419}, {60, 239}};
    const TouchPoint ends[] = {{240, 160}, {319, 240}, {239, 319}, {160, 239}};
    for (uint8_t rotation = 0; rotation < 4; ++rotation) {
      const TouchPoint a = unrotateTouchPoint(starts[rotation], rotation);
      const TouchPoint b = unrotateTouchPoint(ends[rotation], rotation);
      assert(isSetupSwipe(a.x, a.y, b.x, b.y));
    }
  } else {
    assert(false && "unknown scenario");
  }
}
