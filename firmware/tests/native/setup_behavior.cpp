#include <assert.h>
#include <string>
#include "WiFi.h"
#include "network/WifiSetup.h"
#include "ui/TouchGesture.h"

uint32_t fakeNow = 0;
FakeSerial Serial;
FakeWiFi WiFi;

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
    setup.begin("", "");
    assert(setup.active() && setup.apReady() && !setup.hasSavedNetwork());
    assert(WiFi.currentMode == WIFI_AP && !WiFi.autoReconnect);
    assert(setup.takeMenuRequest() && !setup.takeMenuRequest());
    advance(setup, 60000);
    assert(WiFi.connections == 0 && WiFi.reconnects == 0);
  } else if (scenario == "missing_network") {
    setup.begin("Office", "saved-secret");
    assert(setup.connecting() && setup.takeMenuRequest());
    WiFi.currentStatus = WL_NO_SSID_AVAIL;
    advance(setup, 29999);
    assert(!setup.active() && !setup.takeMenuRequest());
    advance(setup, 1);
    assert(setup.active() && setup.takeMenuRequest());
    assert(WiFi.currentMode == WIFI_AP && !WiFi.autoReconnect);
    advance(setup, 120000);
    assert(WiFi.reconnects == 0 && WiFi.connections == 1);
    setup.retrySavedNetwork();
    assert(!setup.active() && WiFi.autoReconnect);
    assert(WiFi.ssid == "Office" && WiFi.password == "saved-secret");
  } else if (scenario == "bad_password") {
    setup.begin("Office", "wrong-secret");
    advance(setup, 15000);
    assert(WiFi.reconnects == 1 && !setup.active());
    advance(setup, 15000);
    assert(setup.active());
    advance(setup, 60000);
    assert(WiFi.reconnects == 1);
  } else if (scenario == "connection_loss") {
    setup.begin("Office", "secret");
    assert(setup.connecting() && setup.ssid() == "Office");
    WiFi.currentStatus = WL_CONNECTED;
    advance(setup, 60000);
    assert(!setup.active());
    assert(!setup.connecting() && setup.takeConnectedEvent());
    assert(!setup.takeConnectedEvent());
    advance(setup, 1000);
    assert(!setup.takeConnectedEvent());
    WiFi.currentStatus = WL_DISCONNECTED;
    advance(setup, 29999);
    assert(!setup.active());
    assert(setup.connecting());
    advance(setup, 1);
    assert(setup.active());
    assert(!setup.connecting());
  } else if (scenario == "manual_setup") {
    setup.begin("Office", "secret");
    WiFi.currentStatus = WL_CONNECTED;
    setup.startSetup();
    assert(setup.active() && setup.takeMenuRequest());
    assert(WiFi.currentMode == WIFI_AP && !WiFi.autoReconnect);
    advance(setup, 120000);
    assert(WiFi.reconnects == 0);
    setup.updateCredentials("Home", "home-secret");
    assert(!setup.active() && WiFi.connections == 2);
    assert(setup.connecting() && setup.ssid() == "Home");
    assert(WiFi.ssid == "Home" && WiFi.password == "home-secret");
    setup.updateCredentials("Home", "home-secret");
    assert(WiFi.connections == 2);
    setup.updateCredentials("Open", "");
    assert(WiFi.password.isEmpty() && WiFi.ssid == "Open");
  } else if (scenario == "hotspot_failure") {
    WiFi.apSucceeds = false;
    setup.begin("", "");
    assert(setup.active() && !setup.apReady());
    advance(setup, 4999);
    assert(WiFi.apAttempts == 1);
    WiFi.apSucceeds = true;
    advance(setup, 1);
    assert(setup.apReady() && WiFi.apAttempts == 2);
  } else if (scenario == "clock_wrap") {
    fakeNow = UINT32_MAX - 20000;
    setup.begin("Office", "secret");
    advance(setup, 29999);
    assert(!setup.active());
    advance(setup, 1);
    assert(setup.active());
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
