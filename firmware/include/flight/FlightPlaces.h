#pragma once
#include "FlightGeometry.h"
namespace micro_radar { namespace flight {
struct Place { const char* name; float latitude,longitude; };
// Rounded reference city centres, bundled for offline geographic context.
static const Place kFlightPlaces[]={
 {"Paris",48.86,2.35},{"London",51.51,-.13},{"Dublin",53.35,-6.26},{"Reykjavik",64.15,-21.94},
 {"Nuuk",64.18,-51.72},{"Iqaluit",63.75,-68.52},{"Goose Bay",53.30,-60.42},{"Gander",48.96,-54.61},
 {"St Johns",47.56,-52.71},{"Halifax",44.65,-63.57},{"Quebec",46.81,-71.21},{"Montreal",45.50,-73.57},
 {"Ottawa",45.42,-75.70},{"Toronto",43.65,-79.38},{"Sudbury",46.49,-80.99},{"Timmins",48.48,-81.33},
 {"Thunder Bay",48.38,-89.25},{"Winnipeg",49.90,-97.14},{"Regina",50.45,-104.62},{"Saskatoon",52.13,-106.67},
 {"Calgary",51.05,-114.07},{"Edmonton",53.55,-113.49},{"Vancouver",49.28,-123.12},{"Yellowknife",62.45,-114.38},
 {"Duluth",46.79,-92.10},{"Minneapolis",44.98,-93.27},{"Chicago",41.88,-87.63},{"Detroit",42.33,-83.05},
 {"Boston",42.36,-71.06},{"New York",40.71,-74.01},{"Washington",38.91,-77.04},{"Atlanta",33.75,-84.39},
 {"Miami",25.76,-80.19},{"Dallas",32.78,-96.80},{"Houston",29.76,-95.37},{"Denver",39.74,-104.99},
 {"Phoenix",33.45,-112.07},{"Las Vegas",36.17,-115.14},{"Los Angeles",34.05,-118.24},{"San Francisco",37.77,-122.42},
 {"Seattle",47.61,-122.33},{"Anchorage",61.22,-149.90},{"Honolulu",21.31,-157.86},{"Monterrey",25.69,-100.32},
 {"Mexico City",19.43,-99.13},{"Cancun",21.16,-86.85},{"Guadalajara",20.67,-103.35},{"Havana",23.11,-82.37},
 {"Bogota",4.71,-74.07},{"Lima",-12.05,-77.04},{"Santiago",-33.45,-70.67},{"Buenos Aires",-34.60,-58.38},
 {"Sao Paulo",-23.55,-46.63},{"Rio",-22.91,-43.17},{"Lisbon",38.72,-9.14},{"Madrid",40.42,-3.70},
 {"Barcelona",41.39,2.17},{"Rome",41.90,12.50},{"Zurich",47.38,8.54},{"Berlin",52.52,13.41},
 {"Frankfurt",50.11,8.68},{"Amsterdam",52.37,4.90},{"Copenhagen",55.68,12.57},{"Oslo",59.91,10.75},
 {"Stockholm",59.33,18.07},{"Helsinki",60.17,24.94},{"Warsaw",52.23,21.01},{"Vienna",48.21,16.37},
 {"Athens",37.98,23.73},{"Istanbul",41.01,28.98},{"Moscow",55.76,37.62},{"Cairo",30.04,31.24},
 {"Casablanca",33.57,-7.59},{"Dakar",14.72,-17.47},{"Nairobi",-1.29,36.82},{"Johannesburg",-26.20,28.05},
 {"Cape Town",-33.93,18.42},{"Dubai",25.20,55.27},{"Doha",25.29,51.53},{"Delhi",28.61,77.21},
 {"Mumbai",19.08,72.88},{"Bangkok",13.76,100.50},{"Singapore",1.35,103.82},{"Hong Kong",22.32,114.17},
 {"Beijing",39.90,116.41},{"Shanghai",31.23,121.47},{"Seoul",37.57,126.98},{"Tokyo",35.68,139.65},
 {"Osaka",34.69,135.50},{"Taipei",25.03,121.57},{"Manila",14.60,120.98},{"Jakarta",-6.21,106.85},
 {"Perth",-31.95,115.86},{"Sydney",-33.87,151.21},{"Melbourne",-37.81,144.96},{"Brisbane",-27.47,153.03},
 {"Auckland",-36.85,174.76},{"Wellington",-41.29,174.78}
};
static constexpr unsigned kFlightPlaceCount=sizeof(kFlightPlaces)/sizeof(kFlightPlaces[0]);
inline int nearestFlightPlace(double lat,double lon,double* distance=nullptr) {
  int selected=-1; double best=50000;
  for (unsigned i=0;i<kFlightPlaceCount;++i) {
    const auto& p=kFlightPlaces[i]; const double d=cityDistanceKm(lat,lon,p.latitude,p.longitude);
    if (d<best) { best=d; selected=i; }
  }
  if (distance) *distance=best;
  return selected;
}
inline int forwardFlightPlace(double lat,double lon,double track,const bool* used) {
  int selected=-1; double best=5000;
  for (unsigned i=0;i<kFlightPlaceCount;++i) {
    const auto& p=kFlightPlaces[i];
    const double d=cityDistanceKm(lat,lon,p.latitude,p.longitude);
    if (!used[i] && d>5 && d<best && fabs(angleDifference(cityBearing(lat,lon,p.latitude,p.longitude),track))<50) {
      best=d; selected=i;
    }
  }
  return selected;
}
} }
