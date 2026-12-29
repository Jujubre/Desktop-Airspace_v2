// Idle Earth is decorative: its rotation does not represent an aircraft or a
// real-time day/night boundary. Reuse the inactive scene scratch buffer for a
// fixed projection, so animation samples only texture coordinates, not trig.
constexpr int kIdleStep=2,kIdleCells=480/kIdleStep;
bool flight_idle_projection_valid=false;
bool flight_idle_active=false;
uint32_t flight_idle_frames=0,flight_idle_render_us=0;
static_assert(kIdleCells*kIdleCells*3<=480*480,"Idle projection fits the existing scene buffer");

void prepareIdleProjection() {
  if(flight_idle_projection_valid || !scene_build_framebuffer)return;
  const micro_radar::flight::GlobeView view(20,0,1);
  for(int gy=0;gy<kIdleCells;++gy)for(int gx=0;gx<kIdleCells;++gx) {
    auto* cell=scene_build_framebuffer+(gy*kIdleCells+gx)*3;
    const float nx=(gx*kIdleStep+1-240)/237.f,ny=(240-gy*kIdleStep-1)/237.f;
    const float squared=nx*nx+ny*ny;
    cell[2]=0;if(squared>1)continue;
    const auto world=view.surface(nx,ny);
    const float lat=asinf(fmaxf(-1,fminf(1,world.z)))*57.2957795f;
    const float lon=atan2f(world.y,world.x)*57.2957795f;
    cell[0]=static_cast<int>(lroundf(((lon+180)*(1024.f/360)-.5f)*16))&16383;
    cell[1]=max(0,min(511*16,static_cast<int>(lroundf(((90-lat)*(512.f/180)-.5f)*16))));
    const float nz=sqrtf(fmaxf(0,1-squared)),rim=1-nz;
    const float light=(flight_atlas.ready()?.46f:.20f)+(flight_atlas.ready()?.54f:.80f)*fmaxf(0,-.40f*nx+.40f*ny+.78f*nz);
    const unsigned shade=min(255,static_cast<int>(light*255)),atmosphere=rim*rim*rim*.38f*255;
    cell[2]=shade|(atmosphere<<8);
  }
  flight_idle_projection_valid=true;
}
void drawIdleEarth(uint32_t now) {
  prepareIdleProjection();
  const unsigned offset=(15019U+(now%120000U)*16384U/120000U)&16383;
  const micro_radar::flight::GlobeView fallback(20,offset*(360.f/16384),1);
  for(int gy=0;gy<kIdleCells;++gy)for(int gx=0;gx<kIdleCells;++gx) {
    micro_radar::flight::AtlasChannels color {0,0,0};
    if(flight_idle_projection_valid) {
      const auto* cell=scene_build_framebuffer+(gy*kIdleCells+gx)*3;
      if(cell[2]&255) {
        const unsigned u=(cell[0]+offset)&16383;
        if(flight_atlas.ready())color=flight_atlas.sampleFixed(u,cell[1]);
        else {
          const float land=flightLandCoverage(90-(cell[1]/16.f+.5f)*(180.f/512),(u/16.f+.5f)*(360.f/1024)-180);
          const uint16_t surface=rgb565(9+66*land,66+68*land,104+10*land);
          color={static_cast<uint32_t>(((surface>>11)&31)<<8),static_cast<uint32_t>(((surface>>5)&63)<<8),static_cast<uint32_t>((surface&31)<<8)};
        }
        const unsigned shade=cell[2]&255,atmosphere=cell[2]>>8;
        color.red=color.red*shade/255+atmosphere*3/2;
        color.green=color.green*shade/255+atmosphere*22;
        color.blue=color.blue*shade/255+atmosphere*18;
      }
    }else {
      const uint16_t surface=flightGlobePixel(fallback,gx*kIdleStep+1,gy*kIdleStep+1);
      color={static_cast<uint32_t>(((surface>>11)&31)<<8),static_cast<uint32_t>(((surface>>5)&63)<<8),static_cast<uint32_t>((surface&31)<<8)};
    }
    // Quantize once, with a screen-fixed ordered dither; avoids large RGB565
    // illumination bands while the interpolated texture moves underneath.
    static const unsigned bias[]={32,160,224,96};
    for(int row=0;row<2;++row)for(int col=0;col<2;++col) {
      const unsigned d=bias[row*2+col];
      const uint16_t pixel=(min<uint32_t>(31U,(color.red+d)>>8)<<11)|(min<uint32_t>(63U,(color.green+d)>>8)<<5)|min<uint32_t>(31U,(color.blue+d)>>8);
      framebuffer[(gy*2+row)*480+gx*2+col]=pixel;
    }
  }
  drawCircleAlpha(240,240,237,rgb565(83,198,230),130);
  drawCircleAlpha(240,240,238,rgb565(74,183,219),55);
}

void drawFlightIdle(const micro_radar::flight::Snapshot& data) {
  const uint32_t started=micros();
  drawIdleEarth(millis());drawFlightGlobeHudShade();
  const uint16_t ink=rgb565(232,242,247),muted=rgb565(138,165,183),accent=rgb565(86,224,192);
  drawCenteredText(39,"WHERE IN THE AIR IS",muted);
  char title[56] {};snprintf(title,sizeof(title),"%s?",data.target.name[0]?data.target.name:"Phil");
  int scale=3;while(scale>1&&textWidth(title,scale)>300)--scale;
  drawCenteredText(58,title,ink,scale);
  drawCenteredText(369,"En attente du prochain vol",ink,2);
  drawCenteredText(427,"BACK TO RADAR",accent,1);
  for(int y=0;y<480;++y)for(int x=0;x<480;++x)
    if((x-240)*(x-240)+(y-240)*(y-240)>238*238)framebuffer[y*480+x]=0;
  ++flight_idle_frames;flight_idle_render_us=micros()-started;
}
