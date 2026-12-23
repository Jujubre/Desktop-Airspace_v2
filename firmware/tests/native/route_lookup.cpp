#include "aircraft/RouteLookup.h"
#include "radar/RadarEngine.h"
#include <cassert>
#include <string>
using namespace micro_radar;
uint32_t fakeNow=1000;
FakeSerial Serial;
Aircraft sampleAircraft(const char* callsign) {
  Aircraft ac; ac.icao24="ABC123";
  ac.callsign={String(callsign),FieldState::ProviderSupplied};
  ac.latitude={0,FieldState::ProviderSupplied}; ac.longitude={0,FieldState::ProviderSupplied};
  return ac;
}
int main(int argc,char** argv) {
  assert(argc==2);
  const std::string scenario=argv[1];
  if (scenario=="normalization") {
    char key[17];
    assert(routeLookupKey(" aca 872 ",key,sizeof(key)) && std::string(key)=="ACA872");
    assert(sameRouteCallsign("ACA872  "," aca872"));
    assert(!sameRouteCallsign("","") && !sameRouteCallsign("ACA87","ACA872"));
    assert(!routeLookupKey("../../bad",key,sizeof(key)));
    assert(!routeLookupKey("AB",key,sizeof(key)));
    assert(!routeLookupKey("12345678901234567",key,sizeof(key)));
  } else if (scenario=="cache") {
    RouteLookupCache cache;
    RouteLookupRecord record;
    strcpy(record.callsign,"ACA872"); strcpy(record.origin,"CYUL"); strcpy(record.destination,"LFPG");
    record.state=RouteLookupState::Ready;
    cache.store(record,1000);
    const auto result=cache.lookup(" aca872 ",1100);
    assert(result && result->state==RouteLookupState::Ready && !result->airline[0]);
    assert(std::string(result->origin)=="CYUL" && std::string(result->destination)=="LFPG");
    assert(!cache.lookup("ACA873",1100));
    assert(cache.lookup("ACA872",1000+6*3600*1000-1));
    assert(!cache.lookup("ACA872",1000+6*3600*1000));
    record.state=RouteLookupState::NotFound; cache.store(record,2000);
    assert(cache.lookup("ACA872",2000+30*60*1000-1));
    assert(!cache.lookup("ACA872",2000+30*60*1000));
    record.state=RouteLookupState::RetryLater; cache.store(record,0xfffffff0U);
    assert(cache.lookup("ACA872",1000));
    assert(!cache.lookup("ACA872",30000));
  } else if (scenario=="states") {
    using S=RouteLookupState;
    assert(std::string(routeLookupLabel(S::Unknown,0,100,true,true))=="WAITING NETWORK");
    assert(std::string(routeLookupLabel(S::Queued,0,500000,true,true))=="WAITING NETWORK");
    assert(std::string(routeLookupLabel(S::Loading,1000,8999,true,true))=="LOADING...");
    assert(std::string(routeLookupLabel(S::Loading,1000,9000,true,true))=="RETRY LATER");
    assert(std::string(routeLookupLabel(S::Loading,0xfffffff0U,9000,true,true))=="RETRY LATER");
    assert(std::string(routeLookupLabel(S::NotFound,0,100,true,true))=="NOT AVAILABLE");
    assert(std::string(routeLookupLabel(S::Loading,0,100,false,true))=="OFFLINE");
    assert(std::string(routeLookupLabel(S::Unknown,0,100,true,false))=="NO CALLSIGN");
  } else if (scenario=="model_lifecycle") {
    RadarEngine radar; AppConfig cfg; cfg.homeLat=cfg.homeLon=0; radar.configure(cfg);
    radar.ingest({sampleAircraft("ACA872")});
    auto enrichment=sampleAircraft("ACA872");
    enrichment.routeOrigin={"CYUL",FieldState::ProviderSupplied};
    enrichment.routeDestination={"LFPG",FieldState::ProviderSupplied};
    enrichment.routeLookupState=RouteLookupState::Ready; enrichment.routeLookupChangedMs=1234;
    assert(radar.mergeEnrichment(enrichment));
    radar.ingest({sampleAircraft(" aca872 ")});
    auto current=radar.snapshotVisibleAircraft()[0];
    assert(current.routeLookupState==RouteLookupState::Ready && current.routeLookupChangedMs==1234);
    assert(current.routeOrigin.value=="CYUL" && !current.airlineName.available());
    radar.ingest({sampleAircraft("ACA873")});
    current=radar.snapshotVisibleAircraft()[0];
    assert(!current.routeOrigin.available() && !current.routeDestination.available());
    assert(current.routeLookupState==RouteLookupState::Unknown);
    assert(!radar.mergeEnrichment(enrichment)); // late response for previous flight
    current=radar.snapshotVisibleAircraft()[0]; assert(!current.routeOrigin.available());
    auto missing=sampleAircraft("ACA873"); missing.routeLookupState=RouteLookupState::NotFound;
    missing.routeLookupChangedMs=3000; assert(radar.mergeEnrichment(missing));
    radar.ingest({sampleAircraft("ACA873")});
    assert(radar.snapshotVisibleAircraft()[0].routeLookupState==RouteLookupState::NotFound);
    Aircraft selected;
    assert(!radar.snapshotSelectedAircraft(&selected));
    assert(radar.selectNearestDisplayPoint(0,0,48));
    assert(radar.snapshotSelectedAircraft(&selected) && selected.icao24=="ABC123");
  } else assert(false);
}
