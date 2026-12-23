#include "weather/WeatherDecode.h"
#include "weather/WeatherTime.h"
#include "ui/TouchGesture.h"
#include <cassert>
#include <fstream>
#include <sstream>
#include <string>
#include <tuple>
using namespace micro_radar;
JsonDocument document(const char* text) {
  JsonDocument doc;
  assert(!deserializeJson(doc,text));
  return doc;
}
int main(int argc,char** argv) {
  assert(argc>=2);
  const std::string scenario=argv[1];
  using namespace weather;
  if (scenario=="conditions") {
    char text[28];
    assert(describe("+TSRA","BKN",text,sizeof(text))==WeatherIcon::Thunderstorm);
    assert(describe("-FZRA","OVC",text,sizeof(text))==WeatherIcon::FreezingRain);
    assert(describe("-RASN","OVC",text,sizeof(text))==WeatherIcon::Snow);
    assert(std::string(text)=="Rain and snow");
    assert(describe("-RA BR","OVC",text,sizeof(text))==WeatherIcon::Rain);
    assert(std::string(text)=="Light rain");
    assert(describe("FG","VV",text,sizeof(text))==WeatherIcon::Fog);
    assert(describe("","SCT",text,sizeof(text))==WeatherIcon::PartlyCloudy);
    assert(describe("","CLR",text,sizeof(text))==WeatherIcon::Clear);
    assert(describe(nullptr,nullptr,text,sizeof(text))==WeatherIcon::Unknown);
    auto doc=document(R"({"wdir":"VRB","wspd":12,"wgst":24,"visib":"6+","clouds":[{"cover":"OVC","base":3500},{"cover":"SCT","base":1500},{"cover":"BKN","base":2000}]})");
    WeatherConditions result;
    conditions(doc.as<JsonVariantConst>(),result);
    assert(std::string(result.description)=="Overcast");
    assert(std::string(result.ceiling)=="2000 ft");
    assert(std::string(result.wind)=="VRB/12G24 kt");
    assert(std::string(result.visibility)=="6+ sm");
    conditions(JsonVariantConst(),result);
    assert(result.icon==WeatherIcon::Unknown && std::string(result.ceiling)=="Not reported");
  } else if (scenario=="station_selection") {
    auto doc=document(R"([
      {"icaoId":"OLD","lat":45,"lon":-73,"obsTime":1797190000,"rawOb":"OLD"},
      {"icaoId":"BAD","lat":null,"lon":-73,"obsTime":1797202800,"rawOb":"BAD"},
      {"icaoId":"FAR","lat":50,"lon":-73,"obsTime":1797202800,"rawOb":"FAR"},
      {"icaoId":"NEAR","lat":45.1,"lon":-73,"obsTime":1797202800,"rawOb":"NEAR","temp":-4,"cover":"SCT"},
      {"icaoId":"NEAR","lat":45.1,"lon":-73,"obsTime":1797200000,"rawOb":"OLDER NEAR"},
      {"icaoId":"NEXT","lat":45.5,"lon":-73,"obsTime":1797202800,"rawOb":"NEXT"}])");
    WeatherSnapshot data;
    data.referenceEpoch=1797206400;
    selectMetar(doc.as<JsonArrayConst>(),45,-73,data);
    assert(data.hasMetar && std::string(data.metarStation)=="NEAR");
    assert(std::string(data.rawMetar)=="NEAR" && std::string(data.temperature)=="-4 C");
    assert(data.metarDistanceNm>5.9 && data.metarDistanceNm<6.1);
    assert(data.current.icon==WeatherIcon::PartlyCloudy);
    data={}; selectMetar(doc.as<JsonArrayConst>(),-45,100,data);
    assert(!data.hasMetar);
  } else if (scenario=="taf_groups") {
    auto doc=document(R"([{"icaoId":"TEST","lat":45,"lon":-73,"validTimeFrom":1797206400,"validTimeTo":1797292800,"rawTAF":"TAF TEST",
      "fcsts":[
       {"timeFrom":1797206400,"timeTo":1797224400,"wdir":180,"wspd":10,"visib":"6+","clouds":[{"cover":"SCT","base":4000}]},
       {"timeFrom":1797210000,"timeTo":1797213600,"fcstChange":"TEMPO","wxString":"TSRA","clouds":[{"cover":"BKN","base":1000}]},
       {"timeFrom":1797210000,"timeTo":1797217200,"fcstChange":"PROB","probability":30,"wxString":"FG"},
       {"timeFrom":1797224400,"timeTo":1797292800,"fcstChange":"BECMG","wspd":8},
       {"timeFrom":1797000000,"timeTo":1797003600,"wxString":"SN"}]}])");
    WeatherSnapshot data; data.referenceEpoch=1797206400;
    selectTaf(doc.as<JsonArrayConst>(),45,-73,data);
    assert(data.hasTaf && data.forecastCount==4);
    assert(data.forecasts[0].conditions.icon==WeatherIcon::PartlyCloudy);
    assert(data.forecasts[1].conditions.icon==WeatherIcon::Thunderstorm);
    assert(std::string(data.forecasts[1].conditions.wind)=="180/10 kt");
    assert(std::string(data.forecasts[2].change)=="PROB30");
    assert(data.forecasts[3].conditions.icon==WeatherIcon::PartlyCloudy);
    auto clear=document(R"([{"icaoId":"TEST","lat":45,"lon":-73,"validTimeFrom":1797206400,"validTimeTo":1797292800,"rawTAF":"TAF TEST",
      "fcsts":[
       {"timeFrom":1797206400,"timeTo":1797224400,"wxString":"RA","clouds":[{"cover":"OVC","base":1000}]},
       {"timeFrom":1797224400,"timeTo":1797292800,"fcstChange":"FM","clouds":[{"cover":"SKC","base":null}]}]}])");
    WeatherSnapshot clearing; clearing.referenceEpoch=1797206400;
    selectTaf(clear.as<JsonArrayConst>(),45,-73,clearing);
    assert(clearing.forecasts[0].conditions.icon==WeatherIcon::Rain);
    assert(clearing.forecasts[1].conditions.icon==WeatherIcon::Clear);
    data={}; data.referenceEpoch=1797292801;
    selectTaf(doc.as<JsonArrayConst>(),45,-73,data); assert(!data.hasTaf);
  } else if (scenario=="live_shape") {
    assert(argc==3);
    std::ifstream input(argv[2]); std::stringstream content; content<<input.rdbuf();
    auto doc=document(content.str().c_str());
    WeatherSnapshot data; data.referenceEpoch=1797206400;
    selectTaf(doc.as<JsonArrayConst>(),45.468,-73.742,data);
    assert(data.hasTaf && std::string(data.tafStation)=="CYUL" && data.forecastCount>=8);
    bool temporary=false,probability=false,rain=false;
    for (unsigned i=0;i<data.forecastCount;++i) {
      temporary|=std::string(data.forecasts[i].change)=="TEMPO";
      probability|=std::string(data.forecasts[i].change)=="PROB30";
      rain|=data.forecasts[i].conditions.icon==WeatherIcon::Rain;
    }
    assert(temporary && probability && rain);
    assert(forecastPages(data,data.referenceEpoch)>=3);
    assert(forecastPages(data,data.tafTo)==1);
  } else if (scenario=="utc_and_pagination") {
    assert(httpDate("Mon, 14 Dec 2026 00:00:00 GMT")==1797206400);
    assert(httpDate("bad")==0);
    char stamp[24]; utcTime(1797206400,stamp,sizeof(stamp),true);
    assert(std::string(stamp)=="14/12 00:00Z");
    WeatherSnapshot data; data.referenceEpoch=1797206400; data.receivedMs=0xfffffff0U;
    assert(currentEpoch(data,984)==1797206401);
    const std::string token(60,'X');
    const std::string raw="METAR TEST\n 18010KT "+token+" END";
    char lines[10][27] {};
    const unsigned count=reportLines(raw.c_str(),0,lines,10);
    assert(count>=4);
    std::string joined;
    for (unsigned i=0;i<count;++i) {
      assert(strlen(lines[i])<=26);
      if (!joined.empty()) joined+=' ';
      joined+=lines[i];
    }
    assert(joined.find("METAR TEST")!=std::string::npos && joined.find("END")!=std::string::npos);
    assert(std::count(joined.begin(),joined.end(),'X')==60);
    std::string longReport;
    for (int i=0;i<120;++i) longReport+="TOKEN ";
    assert(reportPages(longReport.c_str())>1);
    char shortBuffer[8]; assert(copyReport(shortBuffer,sizeof(shortBuffer),"LONG REPORT"));
    assert(std::string(shortBuffer)=="LONG RE");
  } else if (scenario=="report_colors") {
    const char* raw="METAR TSRA 132300Z 17008G14KT 140V200 1 1/2SM R24L/1200V1800U -TSRA BKN008CB M02/M05 A3019 RMK WIND 01005KT";
    char lines[20][27] {}; ReportInk inks[20][26] {};
    const unsigned count=reportLines(raw,0,lines,20,inks);
    const auto find=[&](const char* token,ReportInk expected) {
      bool found=false;
      for (unsigned row=0;row<count;++row) {
        const char* at=strstr(lines[row],token);
        if (at) {
          found=true;
          for (unsigned c=at-lines[row];c<at-lines[row]+strlen(token);++c) assert(inks[row][c]==expected);
        }
      }
      assert(found);
    };
    assert(inks[0][6]==ReportInk::Text && inks[0][9]==ReportInk::Text);
    find("132300Z",ReportInk::Time);
    find("17008G14KT",ReportInk::Wind);
    find("140V200",ReportInk::Wind);
    find("1/2SM",ReportInk::Visibility);
    find("R24L/1200V1800U",ReportInk::Visibility);
    find("-TSRA",ReportInk::Weather);
    find("BKN008CB",ReportInk::Ceiling);
    find("M02/M05",ReportInk::Temperature);
    find("A3019",ReportInk::Pressure);
    find("01005KT",ReportInk::Remark);
    assert(reportInk("TEMPO",5,nullptr,false)==ReportInk::Change);
    assert(reportInk("FM140500",8,nullptr,false)==ReportInk::Change);
    assert(reportInk("1400/1506",9,nullptr,false)==ReportInk::Time);
    assert(reportInk("1",1," 1/2SM",false)==ReportInk::Visibility);
    assert(reportInk("CAVOK",5,nullptr,false)==ReportInk::Visibility);
    assert(!weatherToken("CYUL",4) && weatherToken("VCSH",4));
    // Page two retains RMK context and the exact word wrapping from page one.
    char page[10][27] {}; ReportInk pageInk[10][26] {};
    reportLines(raw,2,page,10,pageInk);
    for (unsigned row=2;row<count;++row) {
      assert(!strcmp(lines[row],page[row-2]));
      assert(!memcmp(inks[row],pageInk[row-2],sizeof(inks[row])));
    }
  } else if (scenario=="local_time") {
    char stamp[32];
    assert(configureLocalZone("America/Montreal"));
    localWeatherTime(1797206400,stamp,sizeof(stamp),true);
    assert(std::string(stamp)=="13/12 19:00 EST");
    localWeatherTime(1782950400,stamp,sizeof(stamp),true);
    assert(std::string(stamp)=="01/07 20:00 EDT");
    // Spring clock change: the missing local hour is skipped.
    const auto before=httpDate("Sun, 08 Mar 2026 06:59:00 GMT");
    localWeatherTime(before,stamp,sizeof(stamp));
    assert(std::string(stamp)=="01:59 EST");
    localWeatherTime(before+60,stamp,sizeof(stamp));
    assert(std::string(stamp)=="03:00 EDT");
    assert(configureLocalZone("Asia/Kathmandu"));
    localWeatherTime(1797206400,stamp,sizeof(stamp));
    assert(std::string(stamp)=="05:45 +0545");
    assert(!configureLocalZone("Unknown/Zone"));
    localWeatherTime(1797206400,stamp,sizeof(stamp));
    assert(std::string(stamp)=="00:00 UTC");
    utcTime(1797206400,stamp,sizeof(stamp),true);
    assert(std::string(stamp)=="14/12 00:00Z");
  } else if (scenario=="flight_categories") {
    for (const auto& sample : {
      std::make_tuple(3500,6,"VFR"),std::make_tuple(3000,6,"MVFR"),
      std::make_tuple(1000,6,"MVFR"),std::make_tuple(999,6,"IFR"),
      std::make_tuple(500,6,"IFR"),std::make_tuple(499,6,"LIFR"),
      std::make_tuple(5000,5,"MVFR"),std::make_tuple(5000,3,"MVFR"),
      std::make_tuple(5000,2,"IFR"),std::make_tuple(5000,1,"IFR")}) {
      WeatherConditions conditions;
      snprintf(conditions.ceiling,sizeof(conditions.ceiling),"%d ft",std::get<0>(sample));
      snprintf(conditions.visibility,sizeof(conditions.visibility),"%d sm",std::get<1>(sample));
      deriveFlightCategory(conditions);
      assert(std::string(conditions.category)==std::get<2>(sample));
    }
    auto doc=document(R"({"visib":"6+","clouds":[{"cover":"OVC","base":null}]})");
    WeatherConditions unknown;
    conditions(doc.as<JsonVariantConst>(),unknown);
    assert(std::string(unknown.ceiling)=="Not reported" && !unknown.category[0]);
    doc=document(R"({"visib":"6+","clouds":[{"cover":"SCT","base":2500}]})");
    conditions(doc.as<JsonVariantConst>(),unknown);
    assert(std::string(unknown.ceiling)=="No ceiling" && std::string(unknown.category)=="VFR");
    WeatherConditions invalid;
    strcpy(invalid.ceiling,"3500 ft"); strcpy(invalid.visibility,"nan sm");
    deriveFlightCategory(invalid); assert(!invalid.category[0]);
    char number[20]; metricNumber("No ceiling",number,sizeof(number),true);
    assert(std::string(number)=="NONE");
  } else if (scenario=="navigation") {
    assert(isWeatherSwipe(380,240,220,240,false));
    assert(isWeatherSwipe(120,240,280,240,true));
    assert(!isWeatherSwipe(120,240,280,240,false));
    assert(!isWeatherSwipe(380,240,220,420,false));
    assert(isSetupSwipe(240,40,240,150));
    assert(reportSwipe(240,320,240,150)==1 && reportSwipe(240,150,240,320)==-1);
    assert(weatherActionAt(172,430,false)==WeatherAction::Metar);
    assert(weatherActionAt(308,430,false)==WeatherAction::Taf);
    assert(weatherActionAt(240,430,true)==WeatherAction::Back);
    assert(weatherActionAt(144,430,true)==WeatherAction::None);
    assert(weatherActionAt(336,430,true)==WeatherAction::None);
    assert(isReportScroll(240,320,242,295));
    assert(isReportScroll(240,128,242,220)); // Downward report drag wins over Setup.
    assert(!isReportScroll(240,320,242,310)); // Ignore touch jitter.
    assert(!isReportScroll(240,320,340,295)); // Keep horizontal navigation.
    assert(!isReportScroll(240,430,240,300)); // Back button cannot start scrolling.
    assert(!isReportScroll(240,60,240,150)); // Header keeps the Setup gesture.
    assert(reportScrollOffset(20,320,295,500)==45);
    assert(reportScrollOffset(20,320,280,500)==60); // Continues during one drag.
    assert(reportScrollOffset(60,200,240,500)==20);
    assert(reportScrollOffset(20,200,300,500)==0);
    assert(reportScrollOffset(480,320,200,500)==500);
    assert(reportMaxScroll("")==0 && reportMaxScroll("METAR CYUL 170000Z")==0);
    std::string longReport;
    for (unsigned i=0;i<100;++i) longReport+="OVC030 ";
    const int rows=reportLines(longReport.c_str(),0,nullptr,0);
    assert(reportMaxScroll(longReport.c_str())==(rows-1)*25+15-260);
    assert(reportScrollOffset(0,320,150,0)==0);
    for (unsigned rotation=0;rotation<4;++rotation) {
      const TouchPoint start=unrotateTouchPoint({380,240},rotation), end=unrotateTouchPoint({220,240},rotation);
      const TouchPoint a=unrotateTouchPoint(start,(4-rotation)%4), b=unrotateTouchPoint(end,(4-rotation)%4);
      assert(isWeatherSwipe(a.x,a.y,b.x,b.y,false));
    }
  } else if (scenario=="dateline") {
    QueryBox boxes[2];
    assert(queryBoxes(0,179.5,boxes)==2);
    assert(boxes[0].east==180 && boxes[1].west==-180);
    assert(queryBoxes(0,-179.5,boxes)==2);
    assert(queryBoxes(89,0,boxes)==1 && boxes[0].west==-180 && boxes[0].east==180);
    assert(queryBoxes(45,-73,boxes)==1);
    assert(fabs(boxes[0].south-42.5)<0.01 && fabs(boxes[0].north-47.5)<0.01);
  } else { assert(false); }
}
