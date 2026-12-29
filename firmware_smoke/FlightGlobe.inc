#include "../firmware/include/flight/WorldLandMask.inc"

micro_radar::flight::Atlas flight_atlas;
uint32_t flight_globe_preview_us=0;
extern bool flight_idle_projection_valid;

// Borrow the existing scene buffers while the radar scene is inactive. Build
// a few rows per UI tick; time/age overlays never rebuild the Earth's surface.
bool flight_globe_valid=false;
bool flight_globe_building=false;
uint16_t flight_globe_row=0;
micro_radar::flight::GlobeView flight_globe_view,flight_globe_build_view;
uint32_t flight_globe_builds=0;
float flightZoomFactor() {
  return fmaxf(1,fminf(8,displayState().flightZoomPermille/1000.0f));
}

micro_radar::flight::GlobeView flightGlobeTarget(const micro_radar::flight::Snapshot& data) {
  const auto displayed=micro_radar::flight::displayPosition(data,millis());
  const double lat=data.hasPosition ? displayed.position.latitude : data.hasRoute ? data.originLat : 20;
  const double lon=data.hasPosition ? displayed.position.longitude : data.hasRoute ? data.originLon : -30;
  // Less than one pixel at the center: avoids rebuilding for tiny movements.
  const float quantizer=4*flightZoomFactor();
  return micro_radar::flight::GlobeView(roundf(lat*quantizer)/quantizer,roundf(lon*quantizer)/quantizer,flightZoomFactor());
}
bool sameGlobeView(const micro_radar::flight::GlobeView& a,const micro_radar::flight::GlobeView& b) {
  return a.latitude==b.latitude && a.longitude==b.longitude && a.zoom==b.zoom;
}
float flightLandCell(int x,int y) {
  if (x<0) x+=720;
  if (x>=720) x-=720;
  y=max(0,min(359,y));
  const unsigned index=y*720+x;
  return (kFlightLandMask[index/8]>>(index%8))&1;
}
float flightLandCoverage(float latitude,float longitude) {
  const float u=(longitude+180)*2-0.5f,v=(90-latitude)*2-0.5f;
  const int x=static_cast<int>(floorf(u)),y=static_cast<int>(floorf(v));
  const float tx=u-x,ty=v-y;
  return (flightLandCell(x,y)*(1-tx)+flightLandCell(x+1,y)*tx)*(1-ty)+
    (flightLandCell(x,y+1)*(1-tx)+flightLandCell(x+1,y+1)*tx)*ty;
}
uint16_t flightGlobePixel(const micro_radar::flight::GlobeView& view,int x,int y) {
  using micro_radar::flight::GlobeView;
  const int dx=x-240,dy=y-240;
  if (dx*dx+dy*dy>238*238) return 0;
  const float nx=static_cast<float>(dx)/(GlobeView::radius*view.zoom),ny=static_cast<float>(-dy)/(GlobeView::radius*view.zoom);
  const float squared=nx*nx+ny*ny;
  if (squared>1) return dx*dx+dy*dy<=238*238 ? rgb565(6,15,25) : 0;
  const auto world=view.surface(nx,ny);
  const float latitude=asinf(fmaxf(-1,fminf(1,world.z)))*57.2957795131f;
  const float longitude=atan2f(world.y,world.x)*57.2957795131f;
  const bool atlas=flight_atlas.ready();
  const float land=atlas?0:flightLandCoverage(latitude,longitude);
  const auto terrain=atlas ? flight_atlas.sample(latitude,longitude) : micro_radar::flight::AtlasColor{9+66*land,66+68*land,104+10*land};
  const float nz=sqrtf(fmaxf(0,1-squared));
  // Decorative studio light, not a claimed real-time day/night terminator.
  const float relief=flight_atlas.relief && view.zoom>2 ? flight_atlas.detail(latitude,longitude)*fminf(1,(view.zoom-2)*.5f) : 0;
  const float light=.14f*relief+(atlas?.46f:.20f)+(atlas?.54f:.80f)*fmaxf(0,-0.40f*nx+0.40f*ny+0.78f*nz);
  const float rim=1-nz,atmosphere=rim*rim*rim*0.38f;
  // A small ordered dither avoids broad illumination bands on RGB565 panels.
  static const int8_t matrix[]={0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};
  const int noise=matrix[(y&3)*4+(x&3)]-7;
  const uint8_t red=max(0,min(255,static_cast<int>(terrain.red*light+12*atmosphere)+noise/2));
  const uint8_t green=max(0,min(255,static_cast<int>(terrain.green*light+90*atmosphere)+noise/4));
  const uint8_t blue=max(0,min(255,static_cast<int>(terrain.blue*light+145*atmosphere)+noise/2));
  return rgb565(red,green,blue);
}
void drawGlobeSegment(const micro_radar::flight::GlobeView& view,
                      micro_radar::flight::SphereVector first,micro_radar::flight::SphereVector last,
                      uint16_t color,uint8_t alpha=255,uint8_t width=1) {
  auto a=view.project(first),b=view.project(last);
  if (!micro_radar::flight::clipGlobeSegment(a,b,view.zoom)) return;
  if (!micro_radar::flight::clipGlobeViewport(a,b)) return;
  drawWideLineAlpha(lroundf(a.x),lroundf(a.y),lroundf(b.x),lroundf(b.y),color,alpha,width);
}
// Project the vector layer once per completed surface, outside the live HUD.
void drawAtlasLines(const micro_radar::flight::GlobeView& view,const uint8_t* cursor,const uint8_t* end,uint16_t color,uint8_t alpha) {
  using namespace micro_radar::flight;
  const float span=asinf(fminf(1,238.f/(GlobeView::radius*view.zoom)))*57.29578f+2;
  const float lonSpan=fabsf(view.latitude)+span>=90 ? 180 :
      asinf(fminf(1,sinf(span*.017453293f)/cosf(view.latitude*.017453293f)))*57.29578f;
  while(cursor<end) {
    const int count=atlasInt(cursor);
    const float south=atlasInt(cursor+2)*.01f,north=atlasInt(cursor+4)*.01f;
    const float west=atlasInt(cursor+6)*.01f,east=atlasInt(cursor+8)*.01f;
    cursor+=10;
    const float distance=fabsf(view.longitude-(east+west)*.5f);
    if(north<view.latitude-span || south>view.latitude+span ||
       fminf(distance,360-distance)>lonSpan+(east-west)*.5f) {
      cursor+=count*4;
      continue;
    }
    SphereVector prev {};
    for(int i=0;i<count;++i,cursor+=4) {
      const auto point=sphereVector(atlasInt(cursor)*.01f,atlasInt(cursor+2)*.01f);
      if(i) drawGlobeSegment(view,prev,point,color,alpha);
      prev=point;
    }
  }
}
bool prepareFlightGlobe(const micro_radar::flight::Snapshot& data) {
  if (!scene_framebuffer || !scene_build_framebuffer) return false;
  const auto desired=flightGlobeTarget(data);
  if (!flight_globe_building && flight_globe_valid && sameGlobeView(desired,flight_globe_view)) return false;
  // Finish a moving camera's in-progress surface; otherwise high zoom could
  // continually restart the build before any completed image is published.
  if (!flight_globe_building || desired.zoom!=flight_globe_build_view.zoom) {
    flight_globe_build_view=desired;
    flight_globe_row=0;
    flight_globe_building=true;
    if (!flight_globe_valid || desired.zoom!=flight_globe_view.zoom) {
      const uint32_t started=micros();
      // Publish correctly projected geography immediately, with 1/16 of the
      // expensive surface samples. Never stretch the old camera's picture.
      // Full-resolution detail is then built in the other existing buffer;
      // no partial rows or blank frame are sent to the LCD.
      for (int y=0;y<480;y+=4) for (int x=0;x<480;x+=4) {
        const uint16_t color=flightGlobePixel(desired,x+2,y+2);
        for (int row=0;row<4;++row) for (int col=0;col<4;++col)
          scene_framebuffer[(y+row)*480+x+col]=color;
      }
      flight_globe_view=desired;
      flight_globe_valid=true;
      flight_globe_preview_us=micros()-started;
      return true;
    }
  }
  const uint16_t end=min<uint16_t>(480,flight_globe_row+8);
  for (;flight_globe_row<end;++flight_globe_row)
    for (int x=0;x<480;++x)
      scene_build_framebuffer[flight_globe_row*480+x]=flightGlobePixel(flight_globe_build_view,x,flight_globe_row);
  if (flight_globe_row<480) return false;
  if(flight_atlas.shores) {
    auto* saved=framebuffer;
    framebuffer=scene_build_framebuffer;
    const auto& view=flight_globe_build_view;
    if(view.zoom>=2) drawAtlasLines(view,flight_atlas.shores,flight_atlas.borders,rgb565(5,53,78),140);
    drawAtlasLines(view,flight_atlas.borders,flight_atlas.towns,rgb565(65,44,48),view.zoom>=2?145:70);
    framebuffer=saved;
  }
  auto* previous=scene_framebuffer;
  scene_framebuffer=scene_build_framebuffer;
  scene_build_framebuffer=previous;
  flight_globe_view=flight_globe_build_view;
  flight_globe_valid=true;
  flight_globe_building=false;
  ++flight_globe_builds;
  return true;
}
void resetFlightGlobe() {
  flight_globe_valid=flight_globe_building=false;
  flight_globe_row=0;
  flight_idle_projection_valid=false;
}
void drawGlobeTrail(const micro_radar::flight::GlobeView& view,
                    const micro_radar::flight::TrailPoint& first,const micro_radar::flight::TrailPoint& last,uint16_t color) {
  using namespace micro_radar::flight;
  const auto a=sphereVector(first.latitude,first.longitude),b=sphereVector(last.latitude,last.longitude);
  const float dot=fmaxf(-1,fminf(1,sphereDot(a,b)));
  if (dot<-0.9999f) return;
  const int steps=max(1,min(120,static_cast<int>(ceilf(acosf(dot)*40))));
  auto previous=a;
  for (int i=1;i<=steps;++i) {
    SphereVector next;
    if (!sphereInterpolate(a,b,static_cast<float>(i)/steps,next)) return;
    drawGlobeSegment(view,previous,next,color,235,2);
    previous=next;
  }
}
void drawFlightGlobeHudShade() {
  const uint16_t shade=rgb565(3,10,18);
  for (int y=0;y<480;++y) {
    const int alpha=y<145 ? min(245,(145-y)*2) : y>324 ? min(245,(y-324)*2) : 0;
    if (!alpha) continue;
    const int dy=y-240,half=static_cast<int>(sqrtf(fmaxf(0,238*238-dy*dy)));
    if (abs(dy)<=238) fillRectAlpha(240-half,y,half*2+1,1,shade,alpha);
  }
}
