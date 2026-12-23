#include "ui/PinchZoom.h"
#include "ui/FlightControls.h"
#include "radar/RadarEngine.h"
#include <cassert>
#include <cstring>
#include <string>
using namespace micro_radar;
uint32_t fakeNow=1000;
FakeSerial Serial;
TouchFrame pair(int gap=100) {
  TouchFrame f;
  f.count=2;
  f.contacts[0].id=2; f.contacts[1].id=7;
  f.contacts[0].point={static_cast<uint16_t>(240-gap/2),240};
  f.contacts[1].point={static_cast<uint16_t>(240+gap/2),240};
  return f;
}
int main(int argc,char** argv) {
  assert(argc==2);
  const std::string scenario=argv[1];
  if (scenario=="decode") {
    const uint8_t bytes[]={2,100,0,200,0,1,0,0,7,144,1,44,1,2,0,0};
    TouchFrame f;
    assert(decodeGt911Frame(0x82,bytes,sizeof(bytes),&f));
    assert(f.count==2 && f.contacts[0].id==2 && f.contacts[0].point.x==100 && f.contacts[0].point.y==200);
    assert(f.contacts[1].id==7 && f.contacts[1].point.x==400 && f.contacts[1].point.y==300);
    assert(!decodeGt911Frame(0x02,bytes,sizeof(bytes),&f));
    assert(!decodeGt911Frame(0x82,bytes,8,&f));
    uint8_t invalid[16]; memcpy(invalid,bytes,sizeof(bytes));
    invalid[8]=2; assert(!decodeGt911Frame(0x82,invalid,sizeof(invalid),&f));
    memcpy(invalid,bytes,sizeof(bytes)); invalid[1]=0xE0; invalid[2]=1;
    assert(!decodeGt911Frame(0x82,invalid,sizeof(invalid),&f));
    assert(!decodeGt911Frame(0x86,bytes,sizeof(bytes),&f));
    assert(decodeGt911Frame(0x80,nullptr,0,&f) && !f.count);
    assert(decodeGt911Frame(0xC0,nullptr,0,&f) && f.palm);
  } else if (scenario=="config") {
    uint8_t config[186] {};
    config[0]=0x41; config[5]=0xA1;
    config[184]=static_cast<uint8_t>(0U-config[0]-config[5]);
    uint8_t original[186]; memcpy(original,config,sizeof(config));
    assert(prepareGt911TwoContacts(config,sizeof(config)));
    assert(config[5]==0xA2 && config[185]==1);
    uint8_t sum=0; for (unsigned i=0;i<185;++i) sum+=config[i]; assert(!sum);
    for (unsigned i=0;i<184;++i) if (i!=5) assert(config[i]==original[i]);
    assert(!prepareGt911TwoContacts(config,sizeof(config))); // already enabled
    memcpy(config,original,sizeof(config)); ++config[184];
    uint8_t bad[186]; memcpy(bad,config,sizeof(config));
    assert(!prepareGt911TwoContacts(config,sizeof(config)) && !memcmp(bad,config,sizeof(config)));
  } else if (scenario=="commit") {
    PinchZoom pinch;
    assert(pinch.update(pair(),40,true).consumed && pinch.preview());
    assert(!pinch.update(pair(200),40,true).commit && pinch.rangeNm()==20);
    auto one=pair(); one.count=1;
    assert(pinch.update(one,40,true).consumed && pinch.preview());
    one.contacts[0].point.x=30; pinch.update(one,40,true); assert(pinch.rangeNm()==20);
    TouchFrame release;
    const auto result=pinch.update(release,40,true);
    assert(result.consumed && result.commit && result.rangeNm==20 && !pinch.captured());
    assert(!pinch.update(release,20,true).commit);
    pinch.update(pair(),40,true); pinch.update(pair(50),40,true);
    assert(pinch.rangeNm()==80 && pinch.update(release,40,true).commit);
  } else if (scenario=="noise_and_limits") {
    PinchZoom pinch; pinch.update(pair(),40,true);
    for (int gap : {99,102,97,101,95,105}) pinch.update(pair(gap),40,true);
    assert(pinch.rangeNm()==40);
    assert(!pinch.update(TouchFrame{},40,true).commit);
    pinch.update(pair(100),320,true); pinch.update(pair(20),320,true); assert(pinch.rangeNm()==320);
    pinch.update(TouchFrame{},320,true);
    pinch.update(pair(100),5,true); pinch.update(pair(400),5,true); assert(pinch.rangeNm()==5);
    pinch.update(TouchFrame{},5,true);
    pinch.update(pair(100),40,true);
    for (int gap=110;gap<=300;gap+=2) {
      const auto before=pinch.rangeNm(); pinch.update(pair(gap),40,true);
      assert(pinch.rangeNm()<=before && pinch.rangeNm()>=5 && pinch.rangeNm()%5==0);
    }
  } else if (scenario=="identities_and_rotation") {
    for (uint8_t rotation=0;rotation<4;++rotation) {
      PinchZoom pinch; auto first=pair(100), second=pair(200);
      for (auto* frame : {&first,&second}) for (unsigned i=0;i<2;++i)
        frame->contacts[i].point=unrotateTouchPoint(frame->contacts[i].point,rotation);
      pinch.update(first,40,true);
      std::swap(second.contacts[0],second.contacts[1]);
      pinch.update(second,40,true);
      assert(pinch.rangeNm()==20);
      assert(pinch.update(TouchFrame{},40,true).commit);
    }
    PinchZoom pinch; pinch.update(pair(),40,true);
    auto changed=pair(200); changed.contacts[0].id=9;
    pinch.update(changed,40,true); assert(!pinch.preview());
    assert(!pinch.update(TouchFrame{},40,true).commit);
  } else if (scenario=="cancellation") {
    for (unsigned cause=0;cause<6;++cause) {
      PinchZoom pinch; pinch.update(pair(),40,true); pinch.update(pair(200),40,true);
      auto frame=pair(200);
      if (cause==0) { frame.count=3; frame.contacts[2].id=9; }
      if (cause==1) frame.palm=true;
      if (cause==2) pinch.cancel(); // transport failure
      if (cause==3) { frame.count=1; pinch.update(frame,40,true); frame=pair(200); }
      pinch.update(frame,cause==4 ? 45 : 40,cause!=5);
      assert(!pinch.preview());
      assert(!pinch.update(TouchFrame{},40,true).commit);
    }
    PinchZoom pinch;
    auto one=pair(); one.count=1;
    assert(!pinch.update(one,40,true).consumed);
    assert(pinch.update(pair(),40,false).consumed && !pinch.preview());
    assert(pinch.update(one,40,true).consumed);
    assert(!pinch.update(TouchFrame{},40,true).commit);
    assert(!pinch.update(one,40,true).consumed); // a fresh one-finger gesture works
  } else if (scenario=="radar_integration") {
    RadarEngine radar; AppConfig cfg; cfg.homeLat=cfg.homeLon=0; cfg.rangeNm=40; radar.configure(cfg);
    Aircraft ac; ac.icao24="TEST01"; ac.latitude={0,FieldState::ProviderSupplied};
    ac.longitude={geo::radToDeg(1.0/geo::kEarthRadiusNm),FieldState::ProviderSupplied}; ac.distanceNm=1;
    radar.ingest({ac});
    const double initial=radar.snapshotVisibleAircraft()[0].renderX;
    PinchZoom pinch;
    unsigned saves=0;
    for (int gap : {100,120,140,160,180,200}) {
      const auto result=pinch.update(pair(gap),radar.rangeNm(),true);
      assert(!result.commit && radar.rangeNm()==40);
      assert(radar.snapshotVisibleAircraft()[0].renderX==initial);
    }
    for (unsigned i=0;i<2;++i) {
      const auto result=pinch.update(TouchFrame{},radar.rangeNm(),true);
      if (result.commit) { radar.setRange(result.rangeNm); ++saves; }
    }
    assert(saves==1 && radar.rangeNm()==20);
    assert(fabs(radar.snapshotVisibleAircraft()[0].renderX-initial*2)<0.000001);
  } else if (scenario=="flight_globe") {
    RadarEngine radar;AppConfig config;config.rangeNm=40;radar.configure(config);
    PinchZoom pinch;uint16_t range=160;
    pinch.update(pair(100),range,true);pinch.update(pair(200),range,true);
    assert(pinch.preview() && flightZoomPermille(pinch.rangeNm())==2000 && radar.rangeNm()==40);
    const auto zoom=pinch.update(TouchFrame{},range,true);
    assert(zoom.commit);range=flightZoomRange(zoom.rangeNm);
    assert(range==80 && radar.rangeNm()==40);
    pinch.update(pair(),range,true);pinch.update(pair(300),range,true);
    pinch.cancel();assert(!pinch.update(TouchFrame{},range,true).commit && range==80);
  } else assert(false);
}
