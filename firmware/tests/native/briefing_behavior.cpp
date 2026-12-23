#include "briefing/BriefingDecode.h"
#include "network/CooperativeJsonReader.h"
#include "ui/TouchGesture.h"
#include "weather/WeatherFormat.h"
#include "weather/WeatherTime.h"
#include <cassert>
#include <fstream>
#include <sstream>
#include <string>
using namespace micro_radar;
JsonDocument json(const std::string& text) {JsonDocument doc;assert(!deserializeJson(doc,text));return doc;}
JsonDocument fixture(const char* dir,const char* file) {std::ifstream f(std::string(dir)+"/"+file);std::stringstream s;s<<f.rdbuf();return json(s.str());}
constexpr uint32_t now=1797524663; // 17 Dec 2026 16:24:23Z, source retrieval time.
static size_t schedulerBreaks=0;
static void pauseReader(){++schedulerBreaks;}
int main(int argc,char** argv) {
 assert(argc==3);const std::string scenario=argv[1];
 if(scenario=="cooperative_json") {
  std::string payload="[";
  for(unsigned i=0;i<4000;++i) {
   if(i)payload+=",";
   payload+="{\"id\":"+std::to_string(i)+",\"raw\":\"AÉROCLUB DE MONTRÉAL "+std::string(100,'x')+"\"}";
  }
  payload+="]";
  network::CooperativeJsonReader reader(payload.data(),payload.size(),pauseReader);
  JsonDocument doc;assert(!deserializeJson(doc,reader));
  assert(doc.size()==4000&&doc[3999]["id"].as<unsigned>()==3999);
  assert(!strcmp(doc[0]["raw"].as<const char*>(),("AÉROCLUB DE MONTRÉAL "+std::string(100,'x')).c_str()));
  assert(schedulerBreaks>=payload.size()/1024-1);
  assert(reader.read()==-1);
  schedulerBreaks=0;
  const std::string bytes(4097,'Q');
  network::CooperativeJsonReader block(bytes.data(),bytes.size(),pauseReader);
  assert(block.read()=='Q');
  std::string copy(5000,'?');
  assert(block.readBytes(&copy[0],2050)==2050);
  assert(block.readBytes(&copy[2050],2950)==2046);
  assert(copy.substr(0,4096)==std::string(4096,'Q'));
  assert(block.read()==-1&&block.readBytes(&copy[0],1)==0&&schedulerBreaks==4);
  auto rows=fixture(argv[2],"briefing-pireps-montreal.json");BriefingProduct product;
  schedulerBreaks=0;
  briefing::pireps(rows.as<JsonArrayConst>(),45.4706,-73.7408,now,product,pauseReader);
  assert(schedulerBreaks==rows.size()&&product.count==2);
 } else if(scenario=="montreal_pireps") {
  auto d=fixture(argv[2],"briefing-pireps-montreal.json");BriefingProduct p;
  briefing::pireps(d.as<JsonArrayConst>(),45.4706,-73.7408,now,p);
  assert(p.count==2&&p.total==2);assert(p.reports[0].observedAt>=p.reports[1].observedAt);
  assert(p.reports[0].distanceNm<150&&!strcmp(p.reports[0].altitude,"FL340"));
  assert(p.reports[0].hazard==BriefingHazard::Turbulence);
  briefing::pireps(d.as<JsonArrayConst>(),45.4706,-73.7408,now,p);assert(p.count==2);
 } else if(scenario=="canadian_pireps") {
  auto d=fixture(argv[2],"briefing-pireps-montreal.json");bool found=false;
  for(JsonVariantConst row:d.as<JsonArrayConst>())if(strstr(row["rawOb"]|"","CYQB")&&row["tbBas1"].as<int>()==30) {
   JsonDocument one;one.to<JsonArray>().add(row);BriefingProduct p;
   briefing::pireps(one.as<JsonArrayConst>(),45.4706,-73.7408,row["obsTime"].as<uint32_t>()+60,p);
   assert(p.count==1&&p.reports[0].severity==3&&p.reports[0].distanceNm<150);
   assert(!strcmp(p.reports[0].altitude,"3000-4500 FT"));found=true;
  }
  assert(found);
 } else if(scenario=="canadian_sigmet") {
  auto d=fixture(argv[2],"briefing-sigmets-canada.json");BriefingProduct p;
  briefing::sigmets(d.as<JsonArrayConst>(),45.4706,-73.7408,now,p);assert(p.count==0);
  bool found=false;
  for(JsonVariantConst row:d.as<JsonArrayConst>())if(!strcmp(row["firId"]|"","CZUL")) {
   JsonDocument one;one.to<JsonArray>().add(row);BriefingProduct local;
   briefing::sigmets(one.as<JsonArrayConst>(),47.911,-64.337,row["validTimeFrom"].as<uint32_t>()+60,local);
   assert(local.count==1&&local.reports[0].inside&&local.reports[0].severity==4);
   assert(!strcmp(local.reports[0].altitude,"12000-30000 FT"));found=true;
  }
  assert(found);
 } else if(scenario=="geometry") {
  auto d=json("[{\"lat\":44,\"lon\":-76},{\"lat\":44,\"lon\":-71},{\"lat\":47,\"lon\":-71},{\"lat\":47,\"lon\":-76}]");bool valid=false;
  double distance=briefing::geometryDistance(d.as<JsonArrayConst>(),45.5,-73.5,true,valid);
  assert(valid&&distance==0); // All vertices are outside the radius, but the polygon contains the radar.
  distance=briefing::geometryDistance(d.as<JsonArrayConst>(),43.9,-73.5,true,valid);assert(valid&&distance<8);
  distance=briefing::geometryDistance(d.as<JsonArrayConst>(),40,-73.5,true,valid);assert(valid&&distance>150);
  auto line=json("[{\"lat\":45.5,\"lon\":-77},{\"lat\":45.5,\"lon\":-70}]");
  distance=briefing::geometryDistance(line.as<JsonArrayConst>(),45.5,-73.5,false,valid);assert(valid&&distance<6);
  auto bad=json("[{\"lat\":44,\"lon\":-76},{\"lat\":null,\"lon\":-71},{\"lat\":47,\"lon\":-76}]");
  briefing::geometryDistance(bad.as<JsonArrayConst>(),45.5,-73.5,true,valid);assert(!valid);
 } else if(scenario=="dateline") {
  auto d=json("[[{\"lat\":-12,\"lon\":179},{\"lat\":-12,\"lon\":182},{\"lat\":-9,\"lon\":182},{\"lat\":-9,\"lon\":179}]]");bool valid=false;
  auto distance=briefing::geometryDistance(d.as<JsonArrayConst>(),-10,180,true,valid);assert(valid&&distance==0);
  distance=briefing::geometryDistance(d.as<JsonArrayConst>(),45.5,-73.5,true,valid);assert(valid&&distance>1000);
  assert(fabs(briefing::segmentDistance(0,179,0,178,0,-178))<.01);
 } else if(scenario=="validity_cache") {
  BriefingProduct target,work;BriefingReport report;report.observedAt=now-60;report.to=now+120;strcpy(report.id,"one");
  briefing::retain(work,report,false);briefing::publish(target,work,true,now);
  assert(target.fetched&&!target.failed&&target.checkedAt==now&&target.count==1);
  const auto old=target;BriefingProduct empty;
  briefing::publish(target,empty,false,now+60);assert(target.failed&&target.fetched&&target.count==1&&target.checkedAt==old.checkedAt);
  assert(briefing::visible(target,false,now+6*3600)==0);assert(briefing::visible(target,true,now+120)==0);
  briefing::publish(target,empty,true,now+120);assert(target.fetched&&!target.failed&&target.count==0);
  const uint32_t start=UINT32_MAX-10000;assert(!briefing::due(target,start,start+299999));assert(briefing::due(target,start,start+300000));
  target.failed=true;assert(!briefing::due(target,start,start+59999));assert(briefing::due(target,start,start+60000));
  BriefingSnapshot snapshot;snapshot.referenceEpoch=now;snapshot.receivedMs=start;
  assert(briefing::currentEpoch(snapshot,start+20000)==now+20);
 } else if(scenario=="limits_and_unknowns") {
  BriefingProduct p;
  for(unsigned i=0;i<16;++i) {BriefingReport r;r.observedAt=now-i*60;snprintf(r.id,sizeof(r.id),"%u",i);r.urgent=i==15;briefing::retain(p,r,false);}
  assert(p.count==kBriefingReportLimit&&p.total==16&&p.reports[0].urgent);
  auto d=json("[{\"lat\":45.5,\"lon\":-73.5,\"obsTime\":1797524660,\"fltLvl\":0,\"fltLvlType\":\"DURD\",\"icgInt1\":\"MOD\",\"tbInt1\":\"LGT\",\"rawOb\":\"report\"}]");BriefingProduct decoded;
  briefing::pireps(d.as<JsonArrayConst>(),45.5,-73.5,now,decoded);assert(decoded.count==1);
  assert(decoded.reports[0].hazard==BriefingHazard::Icing&&!strcmp(decoded.reports[0].altitude,"DESCENDING"));
  BriefingReport longText;std::string text(2000,'X');briefing::rawText(longText,text.c_str());assert(longText.truncated&&strlen(longText.raw)==1023);
 } else if(scenario=="navigation_time") {
  assert(swipedPage(0,300,240,180,245)==1);assert(swipedPage(1,300,240,180,245)==2);
  assert(swipedPage(2,180,240,300,245)==1);assert(swipedPage(1,180,240,300,245)==0);
  assert(swipedPage(0,180,240,300,245)==2);assert(swipedPage(2,300,240,180,245)==0);
  assert(swipedPage(1,300,240,180,400)==-1);
  assert(swipedPage(0,180,240,300,245,true)==3);
  assert(swipedPage(3,300,240,180,245,true)==0);
  assert(swipedPage(2,300,240,180,245,true)==3);
  assert(swipedPage(3,180,240,300,245,true)==2);
  assert(briefingActionAt(140,115,false)==BriefingAction::Pireps);assert(briefingActionAt(310,115,false)==BriefingAction::Sigmets);
  assert(briefingActionAt(240,190,false)==BriefingAction::FirstCard);assert(briefingActionAt(240,300,false)==BriefingAction::SecondCard);
  assert(briefingActionAt(240,425,true)==BriefingAction::Back);assert(briefingActionAt(240,190,true)==BriefingAction::None);
  assert(weather::configureLocalZone("America/Montreal"));char value[32] {};weather::localWeatherTime(now,value,sizeof(value));assert(strstr(value,"11:24")&&strstr(value,"EST"));
 } else assert(false);
}
