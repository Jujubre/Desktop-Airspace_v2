#pragma once
#include <math.h>
namespace micro_radar { namespace flight {
struct SphereVector { float x,y,z; };
struct GlobePoint { float x,y,depth; };
inline SphereVector sphereVector(float lat,float lon) {
  const float r=0.0174532925199433f;
  const float c=cosf(lat*r);
  return {c*cosf(lon*r),c*sinf(lon*r),sinf(lat*r)};
}
inline float sphereDot(SphereVector a,SphereVector b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
struct GlobeView {
  float latitude,longitude,zoom;
  SphereVector east,north,front;
  static constexpr int radius=222;
  GlobeView(float lat=20,float lon=-30,float magnification=1) : latitude(lat),longitude(lon),zoom(magnification<1 ? 1 : magnification>8 ? 8 : magnification) {
    const float r=0.0174532925199433f, s=sinf(lat*r), c=cosf(lat*r);
    const float sl=sinf(lon*r),cl=cosf(lon*r);
    east={-sl,cl,0}; north={-s*cl,-s*sl,c}; front={c*cl,c*sl,s};
  }
  GlobePoint project(SphereVector point) const {
    return {240+radius*zoom*sphereDot(point,east),240-radius*zoom*sphereDot(point,north),sphereDot(point,front)};
  }
  GlobePoint project(float lat,float lon) const { return project(sphereVector(lat,lon)); }
  SphereVector surface(float x,float y) const {
    const float z=sqrtf(fmaxf(0,1-x*x-y*y));
    return {east.x*x+north.x*y+front.x*z,east.y*x+north.y*y+front.y*z,east.z*x+north.z*y+front.z*z};
  }
};
inline bool clipGlobeSegment(GlobePoint& a,GlobePoint& b,float zoom=1) {
  if (a.depth<0 && b.depth<0) return false;
  if ((a.depth<0)!=(b.depth<0)) {
    const float t=a.depth/(a.depth-b.depth);
    const float x=a.x+(b.x-a.x)*t-240, y=a.y+(b.y-a.y)*t-240;
    const float length=sqrtf(x*x+y*y);
    if (length<0.00001f) return false; // Antipodal ambiguity: no invented arc.
    const GlobePoint horizon={240+GlobeView::radius*zoom*x/length,240+GlobeView::radius*zoom*y/length,0};
    if (a.depth<0) a=horizon; else b=horizon;
  }
  return true;
}
inline bool clipGlobeViewport(GlobePoint& a,GlobePoint& b) {
  const float dx=b.x-a.x,dy=b.y-a.y;
  const float p[]={-dx,dx,-dy,dy},q[]={a.x,479-a.x,a.y,479-a.y};
  float first=0,last=1;
  for (int i=0;i<4;++i) {
    if (fabsf(p[i])<0.00001f) { if(q[i]<0)return false; continue; }
    const float t=q[i]/p[i];
    if (p[i]<0) { if(t>last)return false; if(t>first)first=t; }
    else { if(t<first)return false; if(t<last)last=t; }
  }
  b.x=a.x+last*dx; b.y=a.y+last*dy;
  a.x+=first*dx; a.y+=first*dy;
  a.x=fmaxf(0,fminf(479,a.x));a.y=fmaxf(0,fminf(479,a.y));
  b.x=fmaxf(0,fminf(479,b.x));b.y=fmaxf(0,fminf(479,b.y));
  return true;
}
inline bool sphereInterpolate(SphereVector a,SphereVector b,float t,SphereVector& out) {
  out={a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};
  const float norm=sqrtf(sphereDot(out,out));
  if (norm<0.00001f) return false;
  out={out.x/norm,out.y/norm,out.z/norm};
  return true;
}
inline double angleDifference(double target,double heading) {
  double result=fmod(target-heading+540,360);
  if (result<0) result+=360;
  return result-180;
}
inline double cityDistanceKm(double lat,double lon,double cityLat,double cityLon) {
  const double r=0.0174532925199433;
  const double a=sin((cityLat-lat)*r/2), b=sin((cityLon-lon)*r/2);
  const double h=a*a+cos(lat*r)*cos(cityLat*r)*b*b;
  return 12742*asin(sqrt(h<0 ? 0 : h>1 ? 1 : h));
}
inline double cityBearing(double lat,double lon,double cityLat,double cityLon) {
  const double r=0.0174532925199433, delta=(cityLon-lon)*r;
  const double angle=atan2(sin(delta)*cos(cityLat*r),cos(lat*r)*sin(cityLat*r)-sin(lat*r)*cos(cityLat*r)*cos(delta))/r;
  return fmod(angle+360,360);
}
} }
