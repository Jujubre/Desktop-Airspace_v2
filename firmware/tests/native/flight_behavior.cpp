#include "flight/FlightDecode.h"
#include "flight/AirportTimes.h"
#include "flight/FlightGeometry.h"
#include "flight/AirframesDecode.h"
#include "flight/FlightSession.h"
#include "flight/FlightAtlas.h"
#include "flight/FlightPlaces.h"
#include "ui/FlightControls.h"
#include <assert.h>
#include <string>
#include <fstream>
#include <sstream>

using namespace micro_radar::flight;
Target target() {
  Target t;
  t.enabled=true;
  strcpy(t.name,"Phil"); strcpy(t.number,"AC870"); strcpy(t.date,"2026-12-17");
  return t;
}
Snapshot followed() {
  Snapshot data;
  configure(data,target());
  strcpy(data.callsign,"ACA870");
  return data;
}
void decode(const char* json,Snapshot& data,uint32_t now=1000) {
  JsonDocument doc;
  assert(!deserializeJson(doc,json));
  assert(decodePositions(doc.as<JsonVariantConst>(),data,now));
}
int main(int argc,char** argv) {
  assert(argc>=2);
  const std::string scenario=argv[1];
  if (scenario=="arrival_evidence" || scenario=="arrival_session" || scenario=="arrival_ui") {
    auto data=followed();
    strcpy(data.hex,"abcdef");data.airframesFlightId=123;data.lastReportEpoch=dateEpoch(data.target.date)+7200;
    Position p;p.latitude=48;p.longitude=2;p.ageSec=0;p.hasSpeed=p.hasTrack=true;p.speedKt=450;p.trackDeg=90;
    acceptPosition(data,p,"abcdef",1000);
    const uint32_t epoch=dateEpoch(data.target.date)+10800;
    JsonDocument report;
    report["id"]=123;report["flight"]="AC870";report["airframe"]["icao"]="abcdef";
    report["departureTimeActual"]="2026-12-17T01:00:00Z";
    report["departureTimeScheduled"]="2026-12-17T00:55:00Z";
    report["arrivalTimeScheduled"]="2026-12-17T04:00:00Z";
    report["status"]="radio-silence";report["arrivalTimeEstimated"]="2026-12-17T02:30:00Z";
    assert(!applyFlightArrival(report.as<JsonVariantConst>(),data,epoch));
    assert(data.departedAt==dateEpoch(data.target.date)+3600 && data.departurePlan==data.departedAt-300);
    assert(data.arrivalEstimate==dateEpoch(data.target.date)+9000 && data.arrivalPlan==dateEpoch(data.target.date)+14400);
    report["phase"]="landed";report["phaseSource"]="position";report["phaseAt"]="2026-12-17T02:30:00Z";
    assert(!applyFlightArrival(report.as<JsonVariantConst>(),data,epoch));
    report["phaseSource"]="oooi";
    auto wrong=report;wrong["id"]=124;assert(!applyFlightArrival(wrong.as<JsonVariantConst>(),data,epoch));
    wrong=report;wrong["airframe"]["icao"]="123456";assert(!applyFlightArrival(wrong.as<JsonVariantConst>(),data,epoch));
    wrong=report;wrong["flight"]="AC871";wrong["flightIcao"]="ACA870";assert(!applyFlightArrival(wrong.as<JsonVariantConst>(),data,epoch));
    wrong=report;wrong["phaseAt"]="2026-12-18T01:00:00Z";assert(!applyFlightArrival(wrong.as<JsonVariantConst>(),data,epoch));
    wrong=report;wrong["phaseAt"]="2026-12-16T23:00:00Z";assert(!applyFlightArrival(wrong.as<JsonVariantConst>(),data,epoch));
    assert(!data.arrivedAt && displayPosition(data,61000).estimated);
    assert(applyFlightArrival(report.as<JsonVariantConst>(),data,epoch));
    assert(data.arrivedAt==dateEpoch(data.target.date)+9000 && data.stoppedOnGround);
    assert(phase(data,epoch,1000)==Phase::Arrived && !displayPosition(data,61000).estimated);
    assert(!applyFlightArrival(report.as<JsonVariantConst>(),data,epoch+120));
    if(scenario=="arrival_session") {
      JsonDocument saved;assert(writeSession(data,saved));
      auto disabled=data.target;disabled.enabled=false;configure(data,disabled);
      assert(data.arrivedAt && phase(data,epoch,1000)==Phase::Arrived);
      auto reboot=Snapshot{};configure(reboot,disabled);
      assert(restoreSession(saved.as<JsonVariantConst>(),reboot));
      assert(reboot.arrivedAt==data.arrivedAt && reboot.stoppedOnGround && !reboot.hasPosition);
      auto enabled=disabled;enabled.enabled=true;configure(reboot,enabled);
      assert(reboot.arrivedAt); // Same completed journey never restarts itself.
      strcpy(enabled.date,"2026-12-18");configure(reboot,enabled);
      assert(!reboot.arrivedAt && !restoreSession(saved.as<JsonVariantConst>(),reboot));
      JsonDocument malformed=saved;malformed["arrivedAt"]=1;
      auto empty=Snapshot{};configure(empty,disabled);assert(!restoreSession(malformed.as<JsonVariantConst>(),empty));
    }
    if(scenario=="arrival_ui") {
      micro_radar::FlightAutoReturn ui;
      auto flying=data;flying.arrivedAt=0;
      assert(!ui.update(flying));assert(ui.update(data));assert(!ui.update(data));
      data.target.enabled=false;assert(!ui.update(data));
      strcpy(data.target.name,"Dad");assert(!ui.update(data));
      strcpy(data.target.date,"2026-12-18");data.arrivedAt=0;assert(!ui.update(data));
      data.arrivedAt=epoch+86400;assert(ui.update(data));
    }
    auto actual=followed();strcpy(actual.hex,"abcdef");actual.airframesFlightId=123;
    report["phase"]="airborne";report["phaseSource"]="aircraft-status";report["arrivalTimeActual"]="2026-12-17T02:40:00Z";
    assert(applyFlightArrival(report.as<JsonVariantConst>(),actual,epoch));
  } else if (scenario=="atlas") {
    std::ifstream file(argv[2],std::ios::binary);
    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(file)),std::istreambuf_iterator<char>());
    Atlas atlas;assert(atlas.open(bytes.data(),bytes.size()) && atlas.ready());
    assert(atlas.detailed && atlas.shores<atlas.borders && atlas.borders<atlas.towns && atlas.townCount>1000);
    assert(!atlasSize(kAtlasMaxBytes+1));
    auto legacy=bytes;
    legacy.resize(kAtlasBytes);
    legacy[7]='1';legacy[9]=4;legacy[11]=2;
    const uint32_t checksum=atlasCrc(legacy.data()+16,legacy.size()-16);
    memcpy(legacy.data()+12,&checksum,4);
    Atlas oldAtlas;
    assert(oldAtlas.open(legacy.data(),legacy.size()) && !oldAtlas.detailed && !oldAtlas.towns);
    const auto east=atlas.sample(25,180),west=atlas.sample(25,-180);
    assert(fabs(east.red-west.red)<.001 && fabs(east.green-west.green)<.001 && fabs(east.blue-west.blue)<.001);
    for(float lat:{-90.f,0.f,90.f}) { const auto c=atlas.sample(lat,0);assert(isfinite(c.red)&&isfinite(c.green)&&isfinite(c.blue)); }
    const auto ice=atlas.sample(72,-42),ocean=atlas.sample(0,-30);
    assert(ice.red>ocean.red && ocean.blue>ocean.red);
    assert(!atlas.open(bytes.data(),bytes.size()-1) && !atlas.ready());
    bytes.back()^=1;assert(!atlas.open(bytes.data(),bytes.size()));bytes.back()^=1;
    bytes[0]='X';assert(!atlas.open(bytes.data(),bytes.size()));bytes[0]='M';
    assert(atlas.open(bytes.data(),bytes.size()));
  } else if (scenario=="identity_and_date") {
    auto t=target(); assert(valid(t));
    assert(dateEpoch("2024-02-29")); assert(!dateEpoch("2026-02-29"));
    assert(!dateEpoch("2026-13-01")); assert(!dateEpoch("2026-12-17x"));
    assert(!dateEpoch("2026-12-00"));
    char normalized[9]; normalizeIdentifier(" ac 870 ",normalized,sizeof(normalized));
    assert(!strcmp(normalized,"AC870"));
    assert(!identifierValid("AC870/../")); assert(!identifierValid("ACA123456"));
    normalizeIdentifier("ACA123456",normalized,sizeof(normalized)); assert(!normalized[0]);
    t.enabled=false; strcpy(t.number,"BAD?"); assert(!valid(t));
    auto data=followed(); data.hasPosition=true; strcpy(data.hex,"abcdef");
    t=target(); strcpy(t.name,"Dad"); configure(data,t); assert(data.hasPosition);
    strcpy(t.date,"2026-12-18"); configure(data,t); assert(!data.hasPosition && !data.hex[0]);
  } else if (scenario=="stale_and_missing") {
    auto data=followed();
    decode("{\"ac\":[{\"hex\":\"abcdef\",\"flight\":\"ACA870 \",\"lat\":45,\"lon\":-73,\"gs\":450,\"track\":90,\"alt_baro\":35000,\"seen\":0.1,\"seen_pos\":150}]}",data);
    assert(data.hasPosition && positionAge(data,1000)==150);
    assert(phase(data,dateEpoch(data.target.date)+3600,1000)==Phase::Stale);
    assert(data.trailCount==0);
    data=followed();
    decode("{\"ac\":[{\"hex\":\"abcdef\",\"flight\":\"ACA870\",\"lat\":45,\"lon\":-73,\"seen\":0.1}]}",data);
    assert(positionAge(data,1000)==UINT32_MAX && !data.position.hasSpeed && !data.position.hasAltitude);
    decode("{\"ac\":[]}",data,2000); assert(data.hasPosition && data.receivedMs==1000);
    decode("{\"ac\":[{\"hex\":\"abcdef\",\"flight\":\"ACA870\",\"lat\":450,\"lon\":-73,\"seen_pos\":0}]}",data,2000);
    assert(data.position.latitude==45 && data.receivedMs==1000);
    JsonDocument malformed; deserializeJson(malformed,"{\"error\":\"limit\"}");
    assert(!decodePositions(malformed.as<JsonVariantConst>(),data,3000));
  } else if (scenario=="fresh_and_lock") {
    auto data=followed();
    decode("{\"ac\":[{\"hex\":\"abcdef\",\"flight\":\"ACA870\",\"lat\":45,\"lon\":-73,\"alt_baro\":35000,\"seen_pos\":0.2}]}",data);
    assert(data.hasPosition && data.trailCount==1 && positionAge(data,2000)==2);
    const uint32_t epoch=dateEpoch(data.target.date)+3600;
    assert(phase(data,epoch,1000)==Phase::Live);
    assert(phase(data,epoch,92000)==Phase::Stale);
    decode("{\"ac\":[{\"hex\":\"123456\",\"flight\":\"ACA870\",\"lat\":48,\"lon\":2,\"seen_pos\":0}]}",data,2000);
    assert(data.position.latitude==45 && !strcmp(data.hex,"abcdef"));
    decode("{\"ac\":[{\"hex\":\"abcdef\",\"flight\":\"ACA871\",\"lat\":48,\"lon\":2,\"seen_pos\":0}]}",data,3000);
    assert(data.receivedMs==1000);
    decode("{\"ac\":[{\"hex\":\"abcdef\",\"flight\":\"ACA870\",\"lat\":48,\"lon\":2,\"alt_baro\":\"ground\",\"seen_pos\":0}]}",data,4000);
    assert(phase(data,epoch,4000)==Phase::Ground && !data.position.hasAltitude);
    assert(data.stoppedOnGround); // Do not follow another leg after an observed landing.
    data.failed=true; assert(phase(data,epoch,4000)==Phase::Stale);
  } else if (scenario=="ambiguous") {
    auto data=followed();
    decode("{\"ac\":[{\"hex\":\"abcdef\",\"flight\":\"ACA870\",\"lat\":45,\"lon\":-73,\"seen_pos\":0},{\"hex\":\"123456\",\"flight\":\"ACA870\",\"lat\":48,\"lon\":2,\"seen_pos\":0}]}",data);
    assert(data.ambiguous && !data.hasPosition && !data.hex[0]);
    assert(phase(data,dateEpoch(data.target.date),1000)==Phase::Ambiguous);
  } else if (scenario=="cached_snapshot") {
    auto data=followed();
    JsonDocument doc;
    const uint32_t epoch=dateEpoch(data.target.date);
    deserializeJson(doc,"{\"now\":1797465600000,\"ac\":[{\"hex\":\"abcdef\",\"flight\":\"ACA870\",\"lat\":45,\"lon\":-73,\"seen_pos\":0.1}]}");
    assert(decodePositions(doc.as<JsonVariantConst>(),data,1000,epoch+3600));
    assert(positionAge(data,1000)==3601 && phase(data,epoch+3600,1000)==Phase::Stale);
    doc.remove("now");
    data=followed();
    assert(decodePositions(doc.as<JsonVariantConst>(),data,2000,epoch));
    assert(positionAge(data,2000)==UINT32_MAX);
  } else if (scenario=="activation_window") {
    auto data=followed(); const uint32_t start=dateEpoch(data.target.date);
    assert(phase(data,0,1000)==Phase::ClockWaiting);
    assert(phase(data,start-1,1000)==Phase::Scheduled);
    assert(phase(data,start,1000)==Phase::Waiting);
    assert(phase(data,start+86400,1000)==Phase::Waiting);
    strcpy(data.hex,"abcdef"); assert(phase(data,start+86400,1000)==Phase::Waiting);
    assert(phase(data,start+172800,1000)==Phase::Expired);
    data.airframesFlightId=123; data.lastReportEpoch=start+172790;
    assert(phase(data,start+172800,1000)==Phase::Waiting);
    assert(phase(data,data.lastReportEpoch+86400,1000)==Phase::Expired);
    data.target.enabled=false; assert(phase(data,start,1000)==Phase::Disabled);
  } else if (scenario=="midnight_recovery" || scenario=="session_persistence") {
    JsonDocument doc; std::ifstream file(argv[2]); std::stringstream buffer; buffer<<file.rdbuf();
    assert(!deserializeJson(doc,buffer.str()));
    auto data=followed(); strcpy(data.target.number,"AF174"); strcpy(data.commercialFlight,"AF174"); strcpy(data.callsign,"AFR174");
    const auto requested=data.target;
    const uint32_t start=dateEpoch(requested.date),epoch=start+86400+3600;
    // First boot after midnight can recover a departure-day report without
    // accepting today's unrelated use of the same commercial flight number.
    assert(phase(data,epoch,1000)==Phase::Waiting);
    assert(decodeAirframes(doc.as<JsonVariantConst>(),data,1000,epoch));
    assert(data.hasPosition && data.airframesFlightId==5561463207ULL);
    assert(data.lastReportEpoch==airframesEpoch("2026-12-17T21:52:30.382Z"));
    JsonDocument record; assert(writeSession(data,record));
    if (scenario=="session_persistence") {
      auto rebooted=Snapshot{}; configure(rebooted,requested);
      assert(restoreSession(record.as<JsonVariantConst>(),rebooted));
      assert(!rebooted.hasPosition && !rebooted.trailCount);
      assert(rebooted.airframesFlightId==data.airframesFlightId && !strcmp(rebooted.hex,data.hex));
      assert(rebooted.lastReportEpoch==data.lastReportEpoch);
      auto renamed=requested; strcpy(renamed.name,"Dad"); configure(rebooted,renamed);
      assert(restoreSession(record.as<JsonVariantConst>(),rebooted));
      for (int change=0;change<4;++change) {
        auto other=Snapshot{}; auto t=requested;
        if(change==0)strcpy(t.date,"2026-12-18");
        if(change==1)strcpy(t.number,"AF175");
        if(change==2)strcpy(t.callsign,"AFR174A");
        if(change==3)t.enabled=false;
        configure(other,t);assert(!restoreSession(record.as<JsonVariantConst>(),other));
        assert(!other.hex[0] && !other.airframesFlightId);
      }
      JsonDocument malformed=record; malformed["id"]=0;
      auto empty=Snapshot{};configure(empty,requested);
      assert(!restoreSession(malformed.as<JsonVariantConst>(),empty) && !empty.hex[0]);
      malformed=record;malformed["reportAt"]=start-1;
      assert(!restoreSession(malformed.as<JsonVariantConst>(),empty));
      malformed=record;malformed["hex"]="../bad";
      assert(!restoreSession(malformed.as<JsonVariantConst>(),empty));
      malformed=record;malformed["v"]=2;
      assert(!restoreSession(malformed.as<JsonVariantConst>(),empty));
      data=rebooted;
    }
    doc["messages"][0]["timestamp"]="2026-12-18T00:45:00Z";
    doc["messages"][1]["timestamp"]="2026-12-18T00:35:00Z";
    auto unknown=Snapshot{};configure(unknown,requested);
    assert(decodeAirframes(doc.as<JsonVariantConst>(),unknown,1000,epoch));
    assert(!unknown.hex[0] && !unknown.hasPosition);
    auto dated=doc;
    for(auto report:dated["messages"].as<JsonArray>())report["flight"]["departureTimeActual"]="2026-12-17T23:40:00Z";
    assert(decodeAirframes(dated.as<JsonVariantConst>(),unknown,1000,epoch) && unknown.hasPosition);
    auto tomorrow=Snapshot{};configure(tomorrow,requested);
    for(auto report:dated["messages"].as<JsonArray>())report["flight"]["departureTimeActual"]="2026-12-18T00:05:00Z";
    assert(decodeAirframes(dated.as<JsonVariantConst>(),tomorrow,1000,epoch) && !tomorrow.hasPosition);
    assert(decodeAirframes(doc.as<JsonVariantConst>(),data,2000,epoch));
    assert(data.hasPosition && data.lastReportEpoch==epoch-900 && data.airframesFlightId==5561463207ULL);
    assert(phase(data,epoch,2000)!=Phase::Expired);
    // Continuation is driven by recent reports of this exact instance, not by
    // the next calendar boundary or the same tail's following rotation.
    const uint32_t later=start+172800+3600;
    doc["messages"][0]["timestamp"]="2026-12-19T00:45:00Z";
    doc["messages"][1]["timestamp"]="2026-12-19T00:35:00Z";
    assert(decodeAirframes(doc.as<JsonVariantConst>(),data,3000,later));
    assert(phase(data,later,3000)!=Phase::Expired);
    assert(phase(data,data.lastReportEpoch+86400,3000)==Phase::Expired);
    const auto previous=data.position;
    for (JsonObject row:doc["messages"].as<JsonArray>())row["flight"]["id"]=5561463208ULL;
    assert(decodeAirframes(doc.as<JsonVariantConst>(),data,4000,later+120));
    assert(data.airframesFlightId==5561463207ULL && data.position.latitude==previous.latitude && data.receivedMs==3000);
  } else if (scenario=="airframes") {
    JsonDocument doc; std::ifstream file(argv[2]); std::stringstream buffer; buffer<<file.rdbuf();
    assert(!deserializeJson(doc,buffer.str()));
    auto data=followed(); strcpy(data.target.number,"AF174"); strcpy(data.commercialFlight,"AF174"); strcpy(data.callsign,"AFR174");
    const uint32_t epoch=airframesEpoch("2026-12-17T21:55:00.000Z");
    assert(epoch && !airframesEpoch("2026-12-17T25:00:00Z") && !airframesEpoch("2026-12-17T21:55:00+01:00"));
    assert(decodeAirframes(doc.as<JsonVariantConst>(),data,1000,epoch));
    assert(data.hasPosition && !strcmp(data.hex,"39CF04") && data.airframesFlightId==5561463207ULL);
    assert(data.position.ageSec==150 && data.position.motionDerived && data.position.hasSpeed && data.position.hasTrack);
    assert(data.position.speedKt>400 && data.position.speedKt<600);
    assert(!data.position.hasAltitude); // The nested flight altitude/speed are stale.
    assert(data.source==Source::Airframes && data.trailCount==1);
    assert(displayPosition(data,1000).estimated);
    JsonDocument duplicated=doc;
    for (unsigned i=0;i<10;++i) duplicated["messages"].as<JsonArray>().add(doc["messages"][0]);
    auto duplicates=followed(); strcpy(duplicates.target.number,"AF174"); strcpy(duplicates.commercialFlight,"AF174"); strcpy(duplicates.callsign,"AFR174");
    assert(decodeAirframes(duplicated.as<JsonVariantConst>(),duplicates,1000,epoch));
    assert(duplicates.position.motionDerived && fabs(duplicates.position.speedKt-data.position.speedKt)<0.01);
    assert(decodeAirframes(doc.as<JsonVariantConst>(),data,121000,epoch+120));
    assert(data.receivedMs==1000 && data.trailCount==1 && positionAge(data,121000)==270);
    auto arrived=data;JsonDocument completed=doc;
    completed["messages"][0]["flight"]["arrivalTimeActual"]="2026-12-17T21:54:00Z";
    assert(decodeAirframes(completed.as<JsonVariantConst>(),arrived,121000,epoch+120));
    assert(arrived.arrivedAt==airframesEpoch("2026-12-17T21:54:00Z")); // Repeated position still carries a new arrival.
    auto wrong=data; wrong.hasPosition=false; wrong.hex[0]=0; wrong.airframesFlightId=0;
    strcpy(wrong.target.number,"AF1748"); strcpy(wrong.commercialFlight,"AF1748"); strcpy(wrong.callsign,"AFR1748");
    assert(decodeAirframes(doc.as<JsonVariantConst>(),wrong,1000,epoch) && !wrong.hasPosition);
    auto future=data; future.hasPosition=false; future.hex[0]=0; future.airframesFlightId=0;
    assert(decodeAirframes(doc.as<JsonVariantConst>(),future,1000,epoch-3600) && !future.hasPosition);
    auto ambiguous=data; ambiguous.hasPosition=false; ambiguous.hex[0]=0; ambiguous.airframesFlightId=0;
    doc["messages"][1]["airframe"]["icao"]="123456";
    assert(decodeAirframes(doc.as<JsonVariantConst>(),ambiguous,1000,epoch) && ambiguous.ambiguous && !ambiguous.hasPosition);
    // A locked flight instance rejects the same tail used on another rotation.
    doc["messages"][0]["flight"]["id"]=5561463208ULL;
    doc["messages"][1]["flight"]["id"]=5561463208ULL;
    auto locked=data; locked.hasPosition=false;
    assert(decodeAirframes(doc.as<JsonVariantConst>(),locked,1000,epoch) && !locked.hasPosition);
  } else if (scenario=="estimation") {
    auto data=followed(); Position p; p.latitude=0; p.longitude=179.9; p.ageSec=0;
    p.hasSpeed=p.hasTrack=true; p.speedKt=600; p.trackDeg=90;
    acceptPosition(data,p,"abcdef",1000);
    auto first=displayPosition(data,1000),moved=displayPosition(data,121000);
    assert(!first.estimated && moved.estimated && !moved.limited && moved.position.longitude<0);
    assert(fabs(cityDistanceKm(p.latitude,p.longitude,moved.position.latitude,moved.position.longitude)-37.04)<0.01);
    auto stopped=displayPosition(data,1001000),later=displayPosition(data,2001000);
    assert(!stopped.limited && stopped.approximation==2 && stopped.position.longitude!=later.position.longitude);
    const auto hour=displayPosition(data,4001000);
    assert(hour.approximation==3 && !hour.limited && hour.position.longitude!=later.position.longitude);
    assert(data.position.longitude==179.9 && data.trailCount==1); // Observation remains untouched.
    data.ambiguous=true; assert(!displayPosition(data,121000).estimated); data.ambiguous=false;
    data.position.onGround=data.position.hasGround=true; assert(!displayPosition(data,121000).estimated);
    data.position.hasGround=false; data.position.hasSpeed=false; assert(!displayPosition(data,121000).estimated);
    data.position.hasSpeed=true; data.position.latitude=89.99; data.position.trackDeg=0;
    const auto polar=displayPosition(data,121000); assert(isfinite(polar.position.latitude) && isfinite(polar.position.longitude));
    data.position.latitude=0; data.position.trackDeg=90;
    const auto before=displayPosition(data,121000);
    p.latitude=0; p.longitude=-179.8; acceptPosition(data,p,"abcdef",121000);
    const auto correction=displayPosition(data,121000);
    assert(data.hasCorrection && correction.estimated);
    assert(cityDistanceKm(before.position.latitude,before.position.longitude,correction.position.latitude,correction.position.longitude)<0.01);
    const auto settled=displayPosition(data,136000);
    assert(settled.position.longitude>p.longitude);
    data.receivedMs=UINT32_MAX-1000; data.hasCorrection=false;
    assert(positionAge(data,1000)==2 && displayPosition(data,1000).estimated);
  } else if (scenario=="flight_controls_and_places") {
    using namespace micro_radar;
    assert(flightZoomPermille(160)==1000 && flightZoomPermille(20)==8000);
    assert(stepFlightZoom(160,1)==110 && stepFlightZoom(20,1)==20 && stepFlightZoom(20,-1)==40);
    assert(flightZoomActionAt(130,352)==-1 && flightZoomActionAt(350,352)==1 && !flightZoomActionAt(240,352));
    double distance=0; const int city=nearestFlightPlace(48.38,-89.25,&distance);
    assert(city>=0 && !strcmp(kFlightPlaces[city].name,"Thunder Bay") && distance<1);
    bool used[kFlightPlaceCount] {};
    assert(forwardFlightPlace(52,-87,220,used)>=0);
    GlobeView zoomed(0,0,4); const auto point=zoomed.project(0,5),normal=GlobeView(0,0).project(0,5);
    assert(fabs((point.x-240)/(normal.x-240)-4)<0.001);
    GlobePoint a {-500,250,1},b {700,250,1}; assert(clipGlobeViewport(a,b) && a.x==0 && b.x==479);
    a={-500,700,1};b={700,700,1};assert(!clipGlobeViewport(a,b));
    auto data=followed();Position p;p.ageSec=0;p.hasAltitude=true;p.altitudeFt=36000;
    acceptPosition(data,p,"abcdef",1000);assert(data.hasLastAltitude && data.lastAltitudeFt==36000);
    p.hasAltitude=false;acceptPosition(data,p,"abcdef",121000);
    assert(!data.position.hasAltitude && data.hasLastAltitude && lastAltitudeAge(data,121000)==120);
    auto t=data.target;strcpy(t.number,"AC871");configure(data,t);assert(!data.hasLastAltitude);
  } else if (scenario=="adsb_lol") {
    Snapshot data=followed();
    const uint32_t epoch=dateEpoch(data.target.date)+4000;
    JsonDocument doc;
    doc["now"]=uint64_t(epoch)*1000;
    auto row=doc["ac"].to<JsonArray>().add<JsonObject>();
    row["flight"]="ACA870 ";row["hex"]="abcdef";row["lat"]=45;row["lon"]=-73;row["seen_pos"]=1;row["alt_baro"]=30000;
    assert(decodeFallback(doc.as<JsonVariantConst>(),data,1000,epoch,Source::AdsbLol));
    assert(data.source==Source::AdsbLol && data.hasPosition && data.position.altitudeFt==30000);
    row["seen_pos"]=0;
    assert(decodeFallback(doc.as<JsonVariantConst>(),data,1900,epoch,Source::AdsbFi));
    assert(data.source==Source::AdsbFi && needsFallback(data,1900,epoch));
    row["hex"]="aabbcc";
    assert(!decodeFallback(doc.as<JsonVariantConst>(),data,2000,epoch+1,Source::AdsbFi));
    assert(!decodeFallback(doc.as<JsonVariantConst>(),data,2000,epoch+1,Source::AdsbLol));
    row["hex"]="abcdef";
    assert(!decodeFallback(doc.as<JsonVariantConst>(),data,100000,epoch+99,Source::AdsbLol));
    data.source=Source::Airframes;
    assert(!needsFallback(data,2000,epoch+1));
    assert(needsFallback(data,100000,epoch+99));
    assert(!needsFallback(followed(),2000,epoch+86400));
    Snapshot overnight=followed();
    overnight.hasRoute=true;
    overnight.originLat=45.47;overnight.originLon=-73.74;
    overnight.destinationLat=-33.39;overnight.destinationLon=-70.79;
    const uint32_t next=dateEpoch(overnight.target.date)+86400+4*3600;
    doc["now"]=uint64_t(next)*1000;
    row["lat"]=45.47;row["lon"]=-73.74;
    assert(!decodeFallback(doc.as<JsonVariantConst>(),overnight,1000,next,Source::AdsbFi));
    row["lat"]=11;row["lon"]=-71;
    assert(!decodeFallback(doc.as<JsonVariantConst>(),overnight,1000,next,Source::AdsbFi));
    row["gs"]=430;row["track"]=0;
    assert(!decodeFallback(doc.as<JsonVariantConst>(),overnight,1000,next,Source::AdsbFi));
    row["track"]=180;
    assert(decodeFallback(doc.as<JsonVariantConst>(),overnight,1000,next,Source::AdsbFi));
    overnight.hex[0]=0;
    row["lat"]=-12;
    assert(decodeFallback(doc.as<JsonVariantConst>(),overnight,1000,next,Source::AdsbFi));
    assert(!needsFallback(followed(),1000,next+86400));
  } else if (scenario=="airframes_schedule") {
    AirframesSchedule schedule; const uint32_t epoch=dateEpoch("2026-12-17");
    assert(schedule.due(epoch)); schedule.consume(epoch);
    assert(!schedule.due(epoch+179) && schedule.due(epoch+180));
    AirframesSchedule rebooted; rebooted.nextAt=schedule.nextAt;
    assert(!rebooted.due(epoch+60));
    schedule.failure(epoch+180,3600); assert(schedule.nextAt==epoch+3780);
    schedule.success(); schedule.consume(epoch+3780); assert(schedule.nextAt==epoch+3960);
    schedule.failure(epoch,UINT32_MAX); assert(schedule.nextAt==epoch+86400);
    schedule.success();schedule.failure(epoch,1);assert(schedule.nextAt==epoch+180);
    schedule.failure(epoch);assert(schedule.nextAt==epoch+360);
    schedule.failure(epoch);assert(schedule.nextAt==epoch+720);
    schedule.failure(epoch);assert(schedule.nextAt==epoch+900);
    // Simulate a full day, recreating the schedule after every request to
    // represent reboot/target edits. Arrival GETs use these same slots.
    AirframesSchedule day;
    unsigned requests=0;
    for(uint32_t now=epoch;now<epoch+86400;++now) {
      if(day.due(now)) {
        day.consume(now);++requests;
        AirframesSchedule reboot;reboot.nextAt=day.nextAt;day=reboot;
      }
    }
    assert(requests==480);
  } else if (scenario=="polling") {
    PollSchedule schedule; assert(schedule.due(0));
    schedule.success(UINT32_MAX-10000,true);
    assert(!schedule.due(1000)); assert(schedule.due(6000));
    schedule.failure(6000,3600); assert(schedule.intervalMs==3600000 && !schedule.due(70000));
    schedule.success(4000000,false); assert(schedule.intervalMs==60000);
    for (unsigned i=0;i<10;++i) schedule.failure(5000000+i);
    assert(schedule.intervalMs==900000);
    schedule.failure(6000000,UINT32_MAX); assert(schedule.intervalMs==86400000);
  } else if (scenario=="oceanic_budget") {
    OceanicBudget budget;
    const uint32_t epoch=dateEpoch("2026-12-17");
    assert(!budget.due(0) && budget.due(epoch));
    budget.consume(epoch); assert(budget.used==1 && !budget.due(epoch+899));
    assert(budget.due(epoch+900));
    budget.block(epoch,3600); assert(!budget.due(epoch+900) && budget.due(epoch+3600));
    for (unsigned i=1;i<80;++i) budget.consume(epoch+i*900);
    assert(!budget.due(epoch+80*900));
    budget.consume(epoch+86400); assert(budget.used==1 && budget.day==(epoch+86400)/86400);
    assert(!budget.due(epoch)); // A clock adjustment cannot reset the wait.
  } else if (scenario=="coverage_and_discovery") {
    auto data=followed();
    assert(phase(data,dateEpoch(data.target.date),1000)==Phase::Waiting);
    assert(!needsOceanicLookup(data,1000)); // Try the main source first.
    decode("{\"ac\":[]}",data);
    assert(phase(data,dateEpoch(data.target.date),1000)==Phase::NoPosition);
    assert(!strcmp(phaseLabel(phase(data,dateEpoch(data.target.date),1000)),"NO POSITION AVAILABLE"));
    assert(!data.hex[0] && needsOceanicLookup(data,1000));
    char id[9] {};
    assert(acarsIdentifier("AF174",true,id,sizeof(id)) && !strcmp(id,"AF0174"));
    assert(acarsIdentifier("AF0174",false,id,sizeof(id)) && !strcmp(id,"AF174"));
    assert(acarsIdentifier("B61",true,id,sizeof(id)) && !strcmp(id,"B60001"));
    assert(!acarsIdentifier("AFR174",true,id,sizeof(id)));
    assert(!acarsIdentifier("AF12345",true,id,sizeof(id)));
    assert(!acarsIdentifier("AF174/",true,id,sizeof(id)));
  } else if (scenario=="adsc_acquisition") {
    assert(argc==3); std::ifstream file(argv[2]); std::stringstream buffer; buffer<<file.rdbuf();
    JsonDocument fixture; assert(!deserializeJson(fixture,buffer.str()));
    JsonDocument doc; doc["messages"]=fixture["reports"];
    auto data=followed();
    strcpy(data.target.number,"NZ165"); strcpy(data.commercialFlight,"NZ165");strcpy(data.callsign,"ANZ165");
    decode("{\"ac\":[]}",data);
    assert(needsOceanicLookup(data,1000) && !data.hex[0]);
    const uint32_t epoch=1797538437;
    assert(decodeAdsc(doc.as<JsonVariantConst>(),data,1000,epoch));
    assert(data.hasPosition && !strcmp(data.hex,"c827ee") && !data.noPositionReported);
    assert(data.source==Source::AvioAdsc && data.position.ageSec==100);
    auto ambiguous=followed();strcpy(ambiguous.commercialFlight,"NZ165");strcpy(ambiguous.callsign,"ANZ165");
    doc["messages"].as<JsonArray>().add(doc["messages"][0]);
    doc["messages"][1]["hex"]="123456";
    assert(decodeAdsc(doc.as<JsonVariantConst>(),ambiguous,1000,epoch));
    assert(ambiguous.ambiguous && !ambiguous.hasPosition && !ambiguous.hex[0]);
    doc["messages"].as<JsonArray>().remove(1);
    auto wrong=followed();strcpy(wrong.commercialFlight,"NZ166");strcpy(wrong.callsign,"ANZ165");
    assert(decodeAdsc(doc.as<JsonVariantConst>(),wrong,1000,epoch));assert(!wrong.hasPosition);
    doc["messages"][0]["adsc"]["timestamp"]=dateEpoch(data.target.date)-1;
    auto old=followed();strcpy(old.commercialFlight,"NZ165");strcpy(old.callsign,"ANZ165");
    assert(decodeAdsc(doc.as<JsonVariantConst>(),old,1000,dateEpoch(data.target.date)+100));assert(!old.hasPosition);
  } else if (scenario=="adsc") {
    auto data=followed(); strcpy(data.hex,"c827ee");
    strcpy(data.commercialFlight,"NZ165"); strcpy(data.callsign,"ANZ165");
    assert(sameFlightNumber("NZ0165","NZ165")); assert(!sameFlightNumber("NZ166","NZ165"));
    assert(!sameFlightNumber("AC870","ACA870"));
    assert(argc==3); std::ifstream file(argv[2]); std::stringstream buffer; buffer<<file.rdbuf();
    JsonDocument doc; assert(!deserializeJson(doc,buffer.str()));
    const uint32_t epoch=1797538437;
    assert(decodeAdsc(doc.as<JsonVariantConst>(),data,1000,epoch));
    assert(data.hasPosition && data.position.ageSec==100 && data.source==Source::AvioAdsc);
    assert(!data.position.hasSpeed && !data.position.hasTrack && data.position.hasAltitude);
    const double lat=data.position.latitude;
    assert(decodeAdsc(doc.as<JsonVariantConst>(),data,2000,epoch+1));
    assert(data.receivedMs==1000); // Repeated reports retain their true age.
    JsonDocument older; deserializeJson(older,"{\"ac\":[{\"hex\":\"c827ee\",\"flight\":\"ANZ165\",\"lat\":1,\"lon\":2,\"seen_pos\":500}]}");
    assert(decodePositions(older.as<JsonVariantConst>(),data,3000));
    assert(data.position.latitude==lat && data.source==Source::AvioAdsc);
    auto mismatch=followed(); strcpy(mismatch.hex,"c827ee");
    assert(decodeAdsc(doc.as<JsonVariantConst>(),mismatch,1000,epoch)); assert(!mismatch.hasPosition);
    data.hasPosition=false; doc["reports"][0]["adsc"]["timestamp"]=nullptr;
    assert(decodeAdsc(doc.as<JsonVariantConst>(),data,1000,epoch)); assert(!data.hasPosition);
  } else if (scenario=="route_fixture") {
    assert(argc==3);
    std::ifstream file(argv[2]); std::stringstream buffer; buffer<<file.rdbuf();
    JsonDocument doc; assert(!deserializeJson(doc,buffer.str()));
    auto data=followed(); assert(decodeRoute(doc.as<JsonVariantConst>(),data));
    assert(!strcmp(data.callsign,"ACA870") && data.hasRoute && !strcmp(data.origin,"YUL") && !strcmp(data.destination,"CDG"));
    assert(!strcmp(data.originCity,"Montréal") && !strcmp(data.destinationCountry,"France"));
    uint32_t local=0;
    const uint32_t day=dateEpoch("2026-12-29");
    assert(airportClock("YUL",day+3600,local) && local==day-14400);
    assert(!coherentArrival(day,day+12*86400) && !coherentArrival(day,day-1));
    assert(coherentArrival(day,day+7*3600));
    const uint32_t base=local;
    assert(airportClock("SCL",day+9*3600,local) && local==day+6*3600);
    char clock[24];
    airportTimeText(clock,sizeof(clock),local,base);
    assert(!strcmp(clock,"06:00 +1"));
    assert(airportClock("YUL",dateEpoch("2026-07-01")+14400,local) && local==dateEpoch("2026-07-01"));
    assert(airportClock("SCL",dateEpoch("2026-07-01")+14400,local) && local==dateEpoch("2026-07-01"));
    assert(!airportClock("???",day,local) && !airportClock("YUL",0,local));
    strcpy(data.target.callsign,"ACA999"); assert(!decodeRoute(doc.as<JsonVariantConst>(),data));
  } else if (scenario=="geometry") {
    assert(angleDifference(1,359)==2 && angleDifference(359,1)==-2);
    assert(cityDistanceKm(0,179,0,-179)>220 && cityDistanceKm(0,179,0,-179)<224);
    assert(cityBearing(0,0,0,1)>89 && cityBearing(0,0,0,1)<91);
  } else if (scenario=="globe_geometry") {
    GlobeView view(0,0);
    const auto center=view.project(0,0),back=view.project(0,180),north=view.project(30,0);
    assert(fabs(center.x-240)<0.001 && fabs(center.y-240)<0.001 && center.depth>0.999);
    assert(back.depth<-0.999 && north.y<240 && fabs(north.x-240)<0.001);
    auto a=view.project(0,80),b=view.project(0,100);
    assert(clipGlobeSegment(a,b) && fabs(b.x-462)<0.01 && fabs(b.y-240)<0.01 && b.depth==0);
    a=view.project(0,120); b=view.project(20,160); assert(!clipGlobeSegment(a,b));
    GlobeView pacific(20,180);
    a=pacific.project(20,179); b=pacific.project(20,-179);
    assert(a.depth>0.99 && b.depth>0.99 && fabs(a.x-b.x)<8 && clipGlobeSegment(a,b));
    const auto direction=sphereVector(50,-70);
    for (float lat: {-90.f,-60.f,0.f,60.f,90.f}) {
      GlobeView polar(lat,179);
      const auto front=polar.surface(0,0);
      assert(fabs(sphereDot(front,front)-1)<0.0001 && sphereDot(front,polar.front)>0.999);
      const auto point=polar.project(direction);
      assert(isfinite(point.x) && isfinite(point.y) && isfinite(point.depth));
      assert((point.x-240)*(point.x-240)+(point.y-240)*(point.y-240)<=222*222+0.1);
    }
    SphereVector midpoint;
    assert(sphereInterpolate(sphereVector(20,179),sphereVector(20,-179),0.5,midpoint));
    assert(pacific.project(midpoint).depth>0.999);
    assert(!sphereInterpolate(sphereVector(0,0),sphereVector(0,180),0.5,midpoint));
  } else assert(false && "Unknown scenario");
}
