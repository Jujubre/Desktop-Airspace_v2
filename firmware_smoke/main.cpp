#include "../firmware/include/flight/AirportTimes.h"
#ifdef MICRO_RADAR_NATIVE_RENDER
#include "../firmware/tests/native/RendererHardware.h"
#else
#include <Arduino.h>
#include <LittleFS.h>
#ifdef BOARD_WAVESHARE_S3_TOUCH_LCD_28C
#include <Wire.h>
#endif

#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_rgb.h"
#include "esp_system.h"
#include "esp_idf_version.h"
#endif

#include "../firmware/include/display/SpotpearSmokeDisplay.h"
#include "AircraftSprite.inc"
#include "../firmware/include/aircraft/AircraftHighlight.h"
#include "../firmware/include/weather/WeatherFormat.h"
#include "../firmware/include/briefing/BriefingFormat.h"
#include "../firmware/include/map/MapRaster.h"
#include "../firmware/include/flight/FlightGeometry.h"
#include "../firmware/include/flight/FlightPlaces.h"
#include "../firmware/include/flight/FlightAtlas.h"
#include "third_party/qrcodegen/qrcodegen.inc"

#include <string.h>
#include "../firmware/include/text/Utf8.h"

namespace {
constexpr int kWidth = 480;
constexpr int kHeight = 480;
constexpr int kScopeRadius = 236;
constexpr int kScopeEdgeRadius = 235;
constexpr int kProjectionRadius = 232;
constexpr const char* kRendererRevision = "layered-r53-settings-assistant";

#ifndef MICRO_RADAR_NATIVE_RENDER
#ifndef BOARD_WAVESHARE_S3_TOUCH_LCD_28C
constexpr gpio_num_t kSpiCs = GPIO_NUM_42;
#endif
constexpr gpio_num_t kSpiSck = GPIO_NUM_2;
constexpr gpio_num_t kSpiSda = GPIO_NUM_1;
constexpr gpio_num_t kBacklight = GPIO_NUM_6;
constexpr ledc_channel_t kBacklightChannel = LEDC_CHANNEL_0;
constexpr ledc_timer_t kBacklightTimer = LEDC_TIMER_0;
#endif

esp_lcd_panel_handle_t panel = nullptr;
uint16_t* framebuffer = nullptr;
uint16_t* static_framebuffer = nullptr;
int16_t raster_source_x[kWidth] {};
int16_t raster_source_y[kHeight] {};
uint16_t* scene_framebuffer = nullptr;
uint16_t* scene_build_framebuffer = nullptr;
MicroRadarDisplayState* scene_build_state = nullptr;
bool scene_build_active = false;
bool scene_build_publishing = false;
bool scene_refresh_required = false;
uint16_t scene_publish_row = 0;
uint16_t scene_build_index = 0;
uint16_t scene_build_copy_row = 0;
uint32_t scene_build_hash = 0;
uint32_t scene_build_style_hash = 0;
uint32_t aircraft_steps = 0;
uint16_t* flush_stripe = nullptr;
uint16_t* dirty_framebuffer = nullptr;
float sweep_angle = 0.0f;
uint32_t last_sweep_ms = 0;
MicroRadarDisplayState display_state = {};
MicroRadarDisplayState* active_display_state = &display_state;
inline MicroRadarDisplayState& displayState() { return *active_display_state; }
bool output_rotation_enabled = true;
uint8_t applied_brightness = 0;
uint32_t frame_counter = 0;
uint32_t fps_window_ms = 0;
uint16_t measured_fps = 0;
bool static_cache_valid = false;
bool static_cache_available = false;
uint32_t static_cache_hits = 0;
uint32_t static_cache_misses = 0;
uint32_t static_cache_hash = 0;
bool scene_cache_valid = false;
uint32_t scene_cache_hash = 0;
uint32_t scene_style_hash = 0;
uint32_t last_scene_ms = 0;
uint32_t scene_redraws = 0;
volatile uint32_t lcd_frame_sequence = 0;
uint32_t consumed_lcd_frame = 0;
uint32_t last_frame_start_us = 0;
uint32_t max_frame_gap_us = 0;
uint32_t late_frames = 0;
uint32_t last_scene_render_us = 0;
uint32_t last_sweep_render_us = 0;
uint32_t last_flush_us = 0;
bool backlight_pwm_ready = false;
uint8_t output_brightness = 255;
bool detail_cache_valid = false;
uint32_t detail_cache_hash = 0;
bool setup_cache_valid = false;
uint32_t setup_cache_hash = 0;
float previous_sweep_angle = 0.0f;
bool previous_sweep_valid = false;
uint32_t partial_flushes = 0;
uint32_t full_flushes = 0;
uint32_t packed_flushes = 0;
uint32_t stripe_flushes = 0;
constexpr int kDirtyBufferMaxPixels = 260 * 260;

struct LcdCommand {
  uint8_t command;
  const uint8_t* data;
  uint8_t data_size;
  uint16_t delay_ms;
};

uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

uint16_t rgb888To565(uint32_t rgb) {
  return rgb565((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
}

uint16_t blend565(uint16_t bg, uint16_t fg, uint8_t alpha) {
  if (alpha == 0) return bg;
  if (alpha == 255) return fg;
  // Separate red/blue by 16 bits so their weighted sums cannot overlap.
  // 0..256 weights avoid six channel conversions and divisions per pixel.
  const uint32_t weight = alpha + (alpha >> 7);
  const uint32_t inverse = 256 - weight;
  const uint32_t bgRB = (static_cast<uint32_t>(bg & 0xF800) << 5) | (bg & 0x001F);
  const uint32_t fgRB = (static_cast<uint32_t>(fg & 0xF800) << 5) | (fg & 0x001F);
  const uint32_t rb = (bgRB * inverse + fgRB * weight) >> 8;
  const uint32_t green = ((bg & 0x07E0) * inverse + (fg & 0x07E0) * weight) >> 8;
  return static_cast<uint16_t>(((rb >> 5) & 0xF800) | (green & 0x07E0) | (rb & 0x001F));
}

uint16_t boost565(uint16_t color, uint8_t percent) {
  const uint8_t r = min(255, ((((color >> 11) & 0x1F) << 3) * percent) / 100);
  const uint8_t g = min(255, ((((color >> 5) & 0x3F) << 2) * percent) / 100);
  const uint8_t b = min(255, (((color & 0x1F) << 3) * percent) / 100);
  return rgb565(r, g, b);
}

uint16_t tint565PreserveLight(uint16_t src, uint16_t tint) {
  const uint8_t sr = ((src >> 11) & 0x1F) << 3;
  const uint8_t sg = ((src >> 5) & 0x3F) << 2;
  const uint8_t sb = (src & 0x1F) << 3;
  const uint8_t tr = ((tint >> 11) & 0x1F) << 3;
  const uint8_t tg = ((tint >> 5) & 0x3F) << 2;
  const uint8_t tb = (tint & 0x1F) << 3;
  const uint16_t luma = (static_cast<uint16_t>(sr) * 77 + static_cast<uint16_t>(sg) * 150 + static_cast<uint16_t>(sb) * 29) >> 8;
  const uint16_t shade = max<uint16_t>(54, min<uint16_t>(255, luma + 28));
  uint8_t r = min<uint16_t>(255, (static_cast<uint16_t>(tr) * shade) / 190);
  uint8_t g = min<uint16_t>(255, (static_cast<uint16_t>(tg) * shade) / 190);
  uint8_t b = min<uint16_t>(255, (static_cast<uint16_t>(tb) * shade) / 190);
  if (luma > 210) {
    const uint8_t hi = min<uint16_t>(150, (luma - 210) * 3);
    r = (r * (255 - hi) + 255 * hi) / 255;
    g = (g * (255 - hi) + 255 * hi) / 255;
    b = (b * (255 - hi) + 255 * hi) / 255;
  }
  return rgb565(r, g, b);
}

uint32_t hashByte(uint32_t h, uint8_t value) {
  h ^= value;
  return h * 16777619UL;
}

uint32_t hashBytes(uint32_t h, const void* data, size_t len) {
  const uint8_t* bytes = static_cast<const uint8_t*>(data);
  for (size_t i = 0; i < len; ++i) h = hashByte(h, bytes[i]);
  return h;
}

uint32_t staticLayerHash() {
  uint32_t h = 2166136261UL;
  const uint16_t mapCount = displayState().mapSegmentCount > MICRO_RADAR_MAX_DISPLAY_MAP_SEGMENTS ? MICRO_RADAR_MAX_DISPLAY_MAP_SEGMENTS : displayState().mapSegmentCount;
  const uint8_t pointCount = displayState().mapPointCount > MICRO_RADAR_MAX_DISPLAY_MAP_POINTS ? MICRO_RADAR_MAX_DISPLAY_MAP_POINTS : displayState().mapPointCount;
  h = hashBytes(h, &displayState().rangeNm, sizeof(displayState().rangeNm));
  h = hashBytes(h, &displayState().mapEnabled, sizeof(displayState().mapEnabled));
  h = hashBytes(h, &displayState().airportsEnabled, sizeof(displayState().airportsEnabled));
  h = hashBytes(h, &displayState().airportLabelsEnabled, sizeof(displayState().airportLabelsEnabled));
  h = hashBytes(h, &displayState().rangeRingsEnabled, sizeof(displayState().rangeRingsEnabled));
  h = hashBytes(h, &displayState().outerRangeRingEnabled, sizeof(displayState().outerRangeRingEnabled));
  h = hashBytes(h, &displayState().scopeEdgeEnabled, sizeof(displayState().scopeEdgeEnabled));
  h = hashBytes(h, &displayState().cardinalLabelsEnabled, sizeof(displayState().cardinalLabelsEnabled));
  h = hashBytes(h, &displayState().ordinalLabelsEnabled, sizeof(displayState().ordinalLabelsEnabled));
  h = hashBytes(h, &displayState().rangeRingLabelsEnabled, sizeof(displayState().rangeRingLabelsEnabled));
  h = hashBytes(h, &displayState().crosshairEnabled, sizeof(displayState().crosshairEnabled));
  h = hashBytes(h, &displayState().metricUnits, sizeof(displayState().metricUnits));
  h = hashBytes(h, &displayState().lightTheme, sizeof(displayState().lightTheme));
  h = hashBytes(h, &displayState().fontStyle, sizeof(displayState().fontStyle));
  h = hashBytes(h, &displayState().displayRotation, sizeof(displayState().displayRotation));
  h = hashBytes(h, &displayState().airportIconType, sizeof(displayState().airportIconType));
  h = hashBytes(h, &displayState().airportLabelScale, sizeof(displayState().airportLabelScale));
  h = hashBytes(h, &displayState().aircraftLabelSpacing, sizeof(displayState().aircraftLabelSpacing));
  h = hashBytes(h, &displayState().rangeRingStyle, sizeof(displayState().rangeRingStyle));
  h = hashBytes(h, &displayState().rangeRingThickness, sizeof(displayState().rangeRingThickness));
  h = hashBytes(h, &displayState().scopeEdgeThickness, sizeof(displayState().scopeEdgeThickness));
  h = hashBytes(h, &displayState().crosshairStyle, sizeof(displayState().crosshairStyle));
  h = hashBytes(h, &displayState().crosshairThickness, sizeof(displayState().crosshairThickness));
  h = hashBytes(h, &displayState().landColor, sizeof(displayState().landColor));
  h = hashBytes(h, &displayState().waterColor, sizeof(displayState().waterColor));
  h = hashBytes(h, &displayState().airportColor, sizeof(displayState().airportColor));
  h = hashBytes(h, &displayState().airportLabelColor, sizeof(displayState().airportLabelColor));
  h = hashBytes(h, &displayState().scopeBackgroundColor, sizeof(displayState().scopeBackgroundColor));
  h = hashBytes(h, &displayState().scopeOutsideColor, sizeof(displayState().scopeOutsideColor));
  h = hashBytes(h, &displayState().mapCoastColor, sizeof(displayState().mapCoastColor));
  h = hashBytes(h, &displayState().mapBorderColor, sizeof(displayState().mapBorderColor));
  h = hashBytes(h, &displayState().mapWaterLineColor, sizeof(displayState().mapWaterLineColor));
  h = hashBytes(h, &displayState().rasterBackgroundReady, sizeof(displayState().rasterBackgroundReady));
  h = hashBytes(h, &displayState().rasterBackgroundHash, sizeof(displayState().rasterBackgroundHash));
  h = hashBytes(h, &displayState().rasterRangeNm, sizeof(displayState().rasterRangeNm));
  h = hashBytes(h, &displayState().mapBrightness, sizeof(displayState().mapBrightness));
  h = hashBytes(h, &displayState().rangeRingColor, sizeof(displayState().rangeRingColor));
  h = hashBytes(h, &displayState().crosshairColor, sizeof(displayState().crosshairColor));
  h = hashBytes(h, &displayState().labelColor, sizeof(displayState().labelColor));
  h = hashBytes(h, &displayState().cardinalLabelColor, sizeof(displayState().cardinalLabelColor));
  h = hashBytes(h, &displayState().ordinalLabelColor, sizeof(displayState().ordinalLabelColor));
  h = hashBytes(h, &mapCount, sizeof(mapCount));
  h = hashBytes(h, displayState().mapSegments, sizeof(MicroRadarDisplaySegment) * mapCount);
  h = hashBytes(h, &pointCount, sizeof(pointCount));
  h = hashBytes(h, displayState().mapPoints, sizeof(MicroRadarDisplayMapPoint) * pointCount);
  return h;
}

uint32_t aircraftLayerHash() {
  uint32_t h = 2166136261UL;
  const uint16_t count = min<uint16_t>(displayState().aircraftRendered, MICRO_RADAR_MAX_DISPLAY_AIRCRAFT);
  h = hashBytes(h, &count, sizeof(count));
  h = hashBytes(h, displayState().aircraft, sizeof(MicroRadarDisplayAircraft) * count);
  h = hashBytes(h, &displayState().labelDensity, sizeof(displayState().labelDensity));
  h = hashBytes(h, &displayState().aircraftLabelMode, sizeof(displayState().aircraftLabelMode));
  h = hashBytes(h, &displayState().uiScale, sizeof(displayState().uiScale));
  h = hashBytes(h, &displayState().aircraftIconScale, sizeof(displayState().aircraftIconScale));
  h = hashBytes(h, &displayState().aircraftTextScale, sizeof(displayState().aircraftTextScale));
  h = hashBytes(h, &displayState().labelBackplateOpacity, sizeof(displayState().labelBackplateOpacity));
  h = hashBytes(h, &displayState().aircraftColor, sizeof(displayState().aircraftColor));
  h = hashBytes(h, &displayState().highlightColor, sizeof(displayState().highlightColor));
  h = hashBytes(h, displayState().highlightCallsign, sizeof(displayState().highlightCallsign));
  h = hashBytes(h, &displayState().detailLabelColor, sizeof(displayState().detailLabelColor));
  h = hashBytes(h, &displayState().altitudeLabelColor, sizeof(displayState().altitudeLabelColor));
  h = hashBytes(h, &displayState().speedLabelColor, sizeof(displayState().speedLabelColor));
  h = hashBytes(h, &displayState().trailColor, sizeof(displayState().trailColor));
  h = hashBytes(h, &displayState().trailsEnabled, sizeof(displayState().trailsEnabled));
  return h;
}

uint32_t detailLayerHash() {
  uint32_t h = 2166136261UL;
  h = hashBytes(h, &displayState().detailOpen, sizeof(displayState().detailOpen));
  h = hashBytes(h, &displayState().displayRotation, sizeof(displayState().displayRotation));
  h = hashBytes(h, &displayState().fontStyle, sizeof(displayState().fontStyle));
  h = hashBytes(h, &displayState().brightness, sizeof(displayState().brightness));
  h = hashBytes(h, &displayState().scopeOutsideColor, sizeof(displayState().scopeOutsideColor));
  h = hashBytes(h, &displayState().waterColor, sizeof(displayState().waterColor));
  h = hashBytes(h, &displayState().labelColor, sizeof(displayState().labelColor));
  h = hashBytes(h, &displayState().detailLabelColor, sizeof(displayState().detailLabelColor));
  h = hashBytes(h, &displayState().detailBackgroundColor, sizeof(displayState().detailBackgroundColor));
  h = hashBytes(h, &displayState().aircraftRendered, sizeof(displayState().aircraftRendered));
  const uint16_t rendered = displayState().aircraftRendered > MICRO_RADAR_MAX_DISPLAY_AIRCRAFT ? MICRO_RADAR_MAX_DISPLAY_AIRCRAFT : displayState().aircraftRendered;
  for (uint16_t i = 0; i < rendered; ++i) {
    if (!displayState().aircraft[i].selected) continue;
    h = hashBytes(h, &displayState().aircraft[i], sizeof(displayState().aircraft[i]));
    h = hashBytes(h, &displayState().selectedDetails, sizeof(displayState().selectedDetails));
    const bool lookupExpired=displayState().aircraft[i].routeLookupState==micro_radar::RouteLookupState::Loading &&
      millis()-displayState().aircraft[i].routeLookupChangedMs>=8000;
    h = hashBytes(h,&lookupExpired,sizeof(lookupExpired));
    h = hashBytes(h,&displayState().wifiConnected,sizeof(displayState().wifiConnected));
    return h;
  }
  return h;
}

struct DirtyRect {
  int x0 {kWidth};
  int y0 {kHeight};
  int x1 {0};
  int y1 {0};
  bool valid {false};
};

DirtyRect publication_rect;
DirtyRect previous_scene_rect;
DirtyRect previous_dynamic_rect;
bool previous_dynamic_rect_valid = false;

void includeRect(DirtyRect* r, int x0, int y0, int x1, int y1) {
  if (!r) return;
  x0 = max(0, min(kWidth, x0));
  y0 = max(0, min(kHeight, y0));
  x1 = max(0, min(kWidth, x1));
  y1 = max(0, min(kHeight, y1));
  if (x1 <= x0 || y1 <= y0) return;
  if (!r->valid) {
    r->x0 = x0;
    r->y0 = y0;
    r->x1 = x1;
    r->y1 = y1;
    r->valid = true;
    return;
  }
  r->x0 = min(r->x0, x0);
  r->y0 = min(r->y0, y0);
  r->x1 = max(r->x1, x1);
  r->y1 = max(r->y1, y1);
}

void includeSweepRect(DirtyRect* r, float angleDeg, uint8_t widthDeg) {
  const uint8_t width = max<uint8_t>(6, min<uint8_t>(90, widthDeg));
  int minX = 240;
  int minY = 240;
  int maxX = 240;
  int maxY = 240;
  for (uint8_t i = 0; i <= 8; ++i) {
    const float sampleDeg = angleDeg - (static_cast<float>(width) * static_cast<float>(i) / 8.0f);
    const float a = sampleDeg * 0.01745329252f;
    const int x2 = 240 + static_cast<int>(cosf(a) * kProjectionRadius);
    const int y2 = 240 + static_cast<int>(sinf(a) * kProjectionRadius);
    minX = min(minX, x2);
    minY = min(minY, y2);
    maxX = max(maxX, x2);
    maxY = max(maxY, y2);
  }
  const int pad = 18;
  includeRect(r, minX - pad, minY - pad, maxX + pad + 1, maxY + pad + 1);
}

void includeDynamicRect(DirtyRect* r, bool includeAircraft) {
  if (displayState().pinchActive) includeRect(r, 104, 78, 376, 138);
  else if (!displayState().wifiConnected || displayState().mapLoading) includeRect(r, 112, 82, 368, 126);
  if (displayState().sweepLineEnabled) {
    const uint8_t width = displayState().sweepFadeWidthDeg ? displayState().sweepFadeWidthDeg : 24;
    includeSweepRect(r, sweep_angle, width);
    if (previous_sweep_valid) includeSweepRect(r, previous_sweep_angle, width);
  }
  if (!includeAircraft) return;
  const uint16_t rendered = displayState().aircraftRendered > MICRO_RADAR_MAX_DISPLAY_AIRCRAFT ? MICRO_RADAR_MAX_DISPLAY_AIRCRAFT : displayState().aircraftRendered;
  for (uint16_t i = 0; i < rendered; ++i) {
    const int cx = 240 + displayState().aircraft[i].x;
    const int cy = 240 + displayState().aircraft[i].y;
    const int textScale = max(70, min(220, displayState().aircraftTextScale ? static_cast<int>(displayState().aircraftTextScale) : 100));
    const int labelHeight = max(28, (36 * textScale + 50) / 100);
    includeRect(r, cx - 70, cy - 70, cx + 225, cy + 70 + labelHeight);
    if (displayState().trailsEnabled) {
      const uint8_t trailCount = displayState().aircraft[i].trailCount > 8 ? 8 : displayState().aircraft[i].trailCount;
      for (uint8_t j = 0; j < trailCount; ++j) {
        const int tx = 240 + displayState().aircraft[i].trailX[j];
        const int ty = 240 + displayState().aircraft[i].trailY[j];
        includeRect(r, tx - 8, ty - 8, tx + 9, ty + 9);
      }
    }
  }
}

// Damage is measured in screen coordinates, while both cached images are stored
// in physical framebuffer coordinates after putPixel applies display rotation.
DirtyRect physicalRect(const DirtyRect& logical) {
  DirtyRect r = logical;
  if (!r.valid) return r;
  switch (displayState().displayRotation & 3) {
    case 1:
      r.x0 = kWidth - logical.y1; r.y0 = logical.x0;
      r.x1 = kWidth - logical.y0; r.y1 = logical.x1;
      break;
    case 2:
      r.x0 = kWidth - logical.x1; r.y0 = kHeight - logical.y1;
      r.x1 = kWidth - logical.x0; r.y1 = kHeight - logical.y0;
      break;
    case 3:
      r.x0 = logical.y0; r.y0 = kHeight - logical.x1;
      r.x1 = logical.y1; r.y1 = kHeight - logical.x0;
      break;
  }
  return r;
}

uint16_t scale565(uint16_t color, uint8_t brightness);

void copyOutputPixels(uint16_t* out, const uint16_t* source, size_t count) {
  if (output_brightness >= 250) {
    memcpy(out, source, count * sizeof(uint16_t));
  } else {
    for (size_t i = 0; i < count; ++i) out[i] = scale565(source[i], output_brightness);
  }
}

void flushRect(const DirtyRect& logical) {
  DirtyRect rect = physicalRect(logical);
  if (!rect.valid) includeRect(&rect, 0, 0, kWidth, kHeight);
  // RGB panels keep their own framebuffer. Passing complete contiguous rows
  // avoids packing into a second PSRAM buffer and the repeated stripe calls.
  if (output_brightness >= 250 && (rect.x1 - rect.x0 >= kWidth / 2 ||
      (rect.x1 - rect.x0) * (rect.y1 - rect.y0) > kDirtyBufferMaxPixels)) {
    esp_lcd_panel_draw_bitmap(panel, 0, rect.y0, kWidth, rect.y1, framebuffer + rect.y0 * kWidth);
    if (rect.y0 == 0 && rect.y1 == kHeight) ++full_flushes;
    else ++partial_flushes;
    return;
  }
  const int x0 = max(0, min(kWidth, rect.x0));
  const int y0 = max(0, min(kHeight, rect.y0));
  const int x1 = max(0, min(kWidth, rect.x1));
  const int y1 = max(0, min(kHeight, rect.y1));
  const int w = x1 - x0;
  if (w <= 0 || y1 <= y0) return;
  const int h = y1 - y0;
  const size_t pixels = static_cast<size_t>(w) * static_cast<size_t>(h);
  if (dirty_framebuffer && pixels <= kDirtyBufferMaxPixels) {
    for (int row = 0; row < h; ++row) {
      copyOutputPixels(dirty_framebuffer + row * w, framebuffer + (y0 + row) * kWidth + x0, w);
    }
    esp_lcd_panel_draw_bitmap(panel, x0, y0, x1, y1, dirty_framebuffer);
    ++partial_flushes;
    ++packed_flushes;
    return;
  }
  if (!flush_stripe) {
    esp_lcd_panel_draw_bitmap(panel, 0, 0, kWidth, kHeight, framebuffer);
    ++full_flushes;
    return;
  }
  constexpr int kStripeRows = 12;
  for (int y = y0; y < y1; y += kStripeRows) {
    const int rows = min(kStripeRows, y1 - y);
    for (int row = 0; row < rows; ++row) {
      copyOutputPixels(flush_stripe + row * w, framebuffer + (y + row) * kWidth + x0, w);
    }
    esp_lcd_panel_draw_bitmap(panel, x0, y, x1, y + rows, flush_stripe);
  }
  ++partial_flushes;
  ++stripe_flushes;
}

void restoreRectFromCache(const DirtyRect& logical, const uint16_t* cache) {
  if (!cache || !logical.valid) return;
  const DirtyRect rect = physicalRect(logical);
  const int x0 = max(0, min(kWidth, rect.x0));
  const int y0 = max(0, min(kHeight, rect.y0));
  const int x1 = max(0, min(kWidth, rect.x1));
  const int y1 = max(0, min(kHeight, rect.y1));
  const int w = x1 - x0;
  if (w <= 0 || y1 <= y0) return;
  for (int row = y0; row < y1; ++row) {
    memcpy(framebuffer + row * kWidth + x0, cache + row * kWidth + x0, w * sizeof(uint16_t));
  }
}

#ifndef MICRO_RADAR_NATIVE_RENDER
void initBacklight() {
  ledc_timer_config_t timer = {};
  timer.speed_mode = LEDC_LOW_SPEED_MODE;
  timer.duty_resolution = LEDC_TIMER_8_BIT;
  timer.timer_num = kBacklightTimer;
  timer.freq_hz = 20000;
  timer.clk_cfg = LEDC_AUTO_CLK;
  const esp_err_t timerResult = ledc_timer_config(&timer);

  ledc_channel_config_t channel = {};
  channel.gpio_num = kBacklight;
  channel.speed_mode = LEDC_LOW_SPEED_MODE;
  channel.channel = kBacklightChannel;
  channel.intr_type = LEDC_INTR_DISABLE;
  channel.timer_sel = kBacklightTimer;
  channel.duty = 255;
  channel.hpoint = 0;
  backlight_pwm_ready = timerResult == ESP_OK && ledc_channel_config(&channel) == ESP_OK;
  applied_brightness = 255;
}

void applyBacklightBrightness(uint8_t brightness) {
  const uint8_t duty = brightness == 0 ? 1 : brightness;
  if (duty == applied_brightness) return;
  applied_brightness = duty;
  ledc_set_duty(LEDC_LOW_SPEED_MODE, kBacklightChannel, duty);
  ledc_update_duty(LEDC_LOW_SPEED_MODE, kBacklightChannel);
}

#else
void applyBacklightBrightness(uint8_t) {}
#endif

uint16_t scale565(uint16_t color, uint8_t brightness) {
  if (brightness >= 250) return color;
  const uint8_t r = ((color >> 11) & 0x1F) << 3;
  const uint8_t g = ((color >> 5) & 0x3F) << 2;
  const uint8_t b = (color & 0x1F) << 3;
  return rgb565((r * brightness) / 255, (g * brightness) / 255, (b * brightness) / 255);
}

void setOutputBrightness(uint8_t brightness) {
  // PWM is the normal brightness control on this board. If it is unavailable,
  // scale transfer pixels only; cached/working images always stay unmodified.
  output_brightness = backlight_pwm_ready ? 255 : brightness;
}

void flushFullFrame() {
  DirtyRect rect;
  includeRect(&rect, 0, 0, kWidth, kHeight);
  flushRect(rect);
}

#ifndef MICRO_RADAR_NATIVE_RENDER
void write9(bool data_bit, uint8_t value) {
#ifndef BOARD_WAVESHARE_S3_TOUCH_LCD_28C
  gpio_set_level(kSpiCs, 0);
#endif
  gpio_set_level(kSpiSck, 0);

  gpio_set_level(kSpiSda, data_bit ? 1 : 0);
  gpio_set_level(kSpiSck, 1);
  gpio_set_level(kSpiSck, 0);

  for (int bit = 7; bit >= 0; --bit) {
    gpio_set_level(kSpiSda, (value >> bit) & 0x01);
    gpio_set_level(kSpiSck, 1);
    gpio_set_level(kSpiSck, 0);
  }

#ifndef BOARD_WAVESHARE_S3_TOUCH_LCD_28C
  gpio_set_level(kSpiCs, 1);
#endif
}

void sendCommand(uint8_t command) {
  write9(false, command);
}

void sendData(uint8_t data) {
  write9(true, data);
}

void sendCommandData(uint8_t command, const uint8_t* data, uint8_t data_size, uint16_t delay_ms) {
  sendCommand(command);
  for (uint8_t i = 0; i < data_size; ++i) {
    sendData(data[i]);
  }
  if (delay_ms > 0) {
    delay(delay_ms);
  }
}

#ifdef BOARD_WAVESHARE_S3_TOUCH_LCD_28C
bool writeExpander(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(0x20);
  Wire.write(reg);
  Wire.write(value);
  if (Wire.endTransmission() == 0) return true;
  Serial.println("TCA9554 write failed");
  return false;
}
#endif

void init3WireSpi() {
  gpio_config_t io_conf = {};
  io_conf.mode = GPIO_MODE_OUTPUT;
  io_conf.pin_bit_mask = (1ULL << kSpiSck) | (1ULL << kSpiSda);
#ifndef BOARD_WAVESHARE_S3_TOUCH_LCD_28C
  io_conf.pin_bit_mask |= 1ULL << kSpiCs;
#endif
  gpio_config(&io_conf);
#ifndef BOARD_WAVESHARE_S3_TOUCH_LCD_28C
  gpio_set_level(kSpiCs, 1);
#endif
  gpio_set_level(kSpiSck, 0);
  gpio_set_level(kSpiSda, 0);
}

void initSt7701() {
  static const uint8_t c_ff_13[] = {0x77, 0x01, 0x00, 0x00, 0x13};
  static const uint8_t c_ef_08[] = {0x08};
  static const uint8_t c_ff_10[] = {0x77, 0x01, 0x00, 0x00, 0x10};
  static const uint8_t c_c0[] = {0x3B, 0x00};
  static const uint8_t c_c1[] = {0x10, 0x0C};
  static const uint8_t c_c2[] = {0x07, 0x0A};
  static const uint8_t c_c7[] = {0x00};
  static const uint8_t c_cc[] = {0x10};
  static const uint8_t c_cd[] = {0x08};
  static const uint8_t c_b0[] = {0x05, 0x12, 0x98, 0x0E, 0x0F, 0x07, 0x07, 0x09, 0x09, 0x23, 0x05, 0x52, 0x0F, 0x67, 0x2C, 0x11};
  static const uint8_t c_b1[] = {0x0B, 0x11, 0x97, 0x0C, 0x12, 0x06, 0x06, 0x08, 0x08, 0x22, 0x03, 0x51, 0x11, 0x66, 0x2B, 0x0F};
  static const uint8_t c_ff_11[] = {0x77, 0x01, 0x00, 0x00, 0x11};
  static const uint8_t c_b0_11[] = {0x5D};
  static const uint8_t c_b1_11[] = {0x3E};
  static const uint8_t c_b2_11[] = {0x81};
  static const uint8_t c_b3_11[] = {0x80};
  static const uint8_t c_b5_11[] = {0x4E};
  static const uint8_t c_b7_11[] = {0x85};
  static const uint8_t c_b8_11[] = {0x20};
  static const uint8_t c_c1_11[] = {0x78};
  static const uint8_t c_c2_11[] = {0x78};
  static const uint8_t c_d0_11[] = {0x88};
  static const uint8_t c_e0[] = {0x00, 0x00, 0x02};
  static const uint8_t c_e1[] = {0x06, 0x30, 0x08, 0x30, 0x05, 0x30, 0x07, 0x30, 0x00, 0x33, 0x33};
  static const uint8_t c_e2[] = {0x11, 0x11, 0x33, 0x33, 0xF4, 0x00, 0x00, 0x00, 0xF4, 0x00, 0x00, 0x00};
  static const uint8_t c_e3[] = {0x00, 0x00, 0x11, 0x11};
  static const uint8_t c_e4[] = {0x44, 0x44};
  static const uint8_t c_e5[] = {0x0D, 0xF5, 0x30, 0xF0, 0x0F, 0xF7, 0x30, 0xF0, 0x09, 0xF1, 0x30, 0xF0, 0x0B, 0xF3, 0x30, 0xF0};
  static const uint8_t c_e6[] = {0x00, 0x00, 0x11, 0x11};
  static const uint8_t c_e7[] = {0x44, 0x44};
  static const uint8_t c_e8[] = {0x0C, 0xF4, 0x30, 0xF0, 0x0E, 0xF6, 0x30, 0xF0, 0x08, 0xF0, 0x30, 0xF0, 0x0A, 0xF2, 0x30, 0xF0};
  static const uint8_t c_e9[] = {0x36, 0x01};
  static const uint8_t c_eb[] = {0x00, 0x01, 0xE4, 0xE4, 0x44, 0x88, 0x40};
  static const uint8_t c_ed[] = {0xFF, 0x10, 0xAF, 0x76, 0x54, 0x2B, 0xCF, 0xFF, 0xFF, 0xFC, 0xB2, 0x45, 0x67, 0xFA, 0x01, 0xFF};
  static const uint8_t c_ef[] = {0x08, 0x08, 0x08, 0x45, 0x3F, 0x54};
  static const uint8_t c_ff_00[] = {0x77, 0x01, 0x00, 0x00, 0x00};
  static const uint8_t c_3a[] = {0x66};
  static const uint8_t c_36[] = {0x00};
  static const uint8_t c_00[] = {0x00};

  const LcdCommand commands[] = {
      {0xFF, c_ff_13, sizeof(c_ff_13), 0}, {0xEF, c_ef_08, sizeof(c_ef_08), 0},
      {0xFF, c_ff_10, sizeof(c_ff_10), 0}, {0xC0, c_c0, sizeof(c_c0), 0},
      {0xC1, c_c1, sizeof(c_c1), 0},       {0xC2, c_c2, sizeof(c_c2), 0},
      {0xC7, c_c7, sizeof(c_c7), 0},       {0xCC, c_cc, sizeof(c_cc), 0},
      {0xCD, c_cd, sizeof(c_cd), 0},       {0xB0, c_b0, sizeof(c_b0), 0},
      {0xB1, c_b1, sizeof(c_b1), 0},       {0xFF, c_ff_11, sizeof(c_ff_11), 0},
      {0xB0, c_b0_11, sizeof(c_b0_11), 0}, {0xB1, c_b1_11, sizeof(c_b1_11), 0},
      {0xB2, c_b2_11, sizeof(c_b2_11), 0}, {0xB3, c_b3_11, sizeof(c_b3_11), 0},
      {0xB5, c_b5_11, sizeof(c_b5_11), 0}, {0xB7, c_b7_11, sizeof(c_b7_11), 0},
      {0xB8, c_b8_11, sizeof(c_b8_11), 0}, {0xC1, c_c1_11, sizeof(c_c1_11), 0},
      {0xC2, c_c2_11, sizeof(c_c2_11), 0}, {0xD0, c_d0_11, sizeof(c_d0_11), 0},
      {0xE0, c_e0, sizeof(c_e0), 0},       {0xE1, c_e1, sizeof(c_e1), 0},
      {0xE2, c_e2, sizeof(c_e2), 0},       {0xE3, c_e3, sizeof(c_e3), 0},
      {0xE4, c_e4, sizeof(c_e4), 0},       {0xE5, c_e5, sizeof(c_e5), 0},
      {0xE6, c_e6, sizeof(c_e6), 0},       {0xE7, c_e7, sizeof(c_e7), 0},
      {0xE8, c_e8, sizeof(c_e8), 0},       {0xE9, c_e9, sizeof(c_e9), 0},
      {0xEB, c_eb, sizeof(c_eb), 0},       {0xED, c_ed, sizeof(c_ed), 0},
      {0xEF, c_ef, sizeof(c_ef), 0},       {0xFF, c_ff_00, sizeof(c_ff_00), 0},
      {0x11, c_00, 0, 120},                {0x3A, c_3a, sizeof(c_3a), 0},
      {0x36, c_36, sizeof(c_36), 0},       {0x35, c_00, 0, 0},
      {0x20, c_00, 0, 120},                {0x29, c_00, 0, 0},
  };

  for (const auto& cmd : commands) {
    sendCommandData(cmd.command, cmd.data, cmd.data_size, cmd.delay_ms);
  }
}

#if ESP_IDF_VERSION_MAJOR >= 5
bool IRAM_ATTR onLcdFrameDone(esp_lcd_panel_handle_t, const esp_lcd_rgb_panel_event_data_t*, void*) {
#else
bool IRAM_ATTR onLcdFrameDone(esp_lcd_panel_handle_t, esp_lcd_rgb_panel_event_data_t*, void*) {
#endif
  lcd_frame_sequence = lcd_frame_sequence + 1;
  return false;
}

bool initRgbPanel() {
  esp_lcd_rgb_panel_config_t config = {};
  config.clk_src = LCD_CLK_SRC_PLL160M;
  config.timings.pclk_hz = 12 * 1000 * 1000;
  config.timings.h_res = kWidth;
  config.timings.v_res = kHeight;
  config.timings.hsync_pulse_width = 8;
  config.timings.hsync_back_porch = 10;
  config.timings.hsync_front_porch = 50;
  config.timings.vsync_pulse_width = 2;
  config.timings.vsync_back_porch = 18;
  config.timings.vsync_front_porch = 8;
  config.timings.flags.pclk_active_neg = 0;
  config.data_width = 16;
#if ESP_IDF_VERSION_MAJOR >= 5
  config.dma_burst_size = 64;
#else
  config.sram_trans_align = 4;
  config.psram_trans_align = 64;
#endif
  config.hsync_gpio_num = 38;
  config.vsync_gpio_num = 39;
  config.de_gpio_num = 40;
  config.pclk_gpio_num = 41;
  config.disp_gpio_num = -1;
  const int pins[16] = {5, 45, 48, 47, 21, 14, 13, 12, 11, 10, 9, 46, 3, 8, 18, 17};
  for (int i = 0; i < 16; ++i) {
    config.data_gpio_nums[i] = pins[i];
  }
  config.flags.fb_in_psram = 1;
#if ESP_IDF_VERSION_MAJOR >= 5
  // Internal DMA buffers decouple scanout from map decoding/PSRAM traffic.
  // The matching high-performance SDK keeps PSRAM available during flash writes.
#if !CONFIG_SPIRAM_FETCH_INSTRUCTIONS || !CONFIG_SPIRAM_RODATA || !CONFIG_ESP32S3_DATA_CACHE_LINE_64B
#error "RGB stability requires the pinned high-performance SDK with PSRAM XIP and 64-byte cache lines"
#endif
  config.bounce_buffer_size_px = kWidth * 10;
#else
  config.on_frame_trans_done = onLcdFrameDone;
#endif

  esp_err_t err = esp_lcd_new_rgb_panel(&config, &panel);
  Serial.printf("esp_lcd_new_rgb_panel: %s\n", esp_err_to_name(err));
  if (err != ESP_OK) return false;
#if ESP_IDF_VERSION_MAJOR >= 5
  esp_lcd_rgb_panel_event_callbacks_t callbacks = {};
  callbacks.on_vsync = onLcdFrameDone;
  err = esp_lcd_rgb_panel_register_event_callbacks(panel, &callbacks, nullptr);
  if (err != ESP_OK) return false;
  Serial.printf("RGB scanout: bounce_lines=10 XIP=enabled cache_line=64 pclk=%u\n", config.timings.pclk_hz);
#endif
  err = esp_lcd_panel_reset(panel);
  Serial.printf("esp_lcd_panel_reset: %s\n", esp_err_to_name(err));
  if (err != ESP_OK) return false;
  err = esp_lcd_panel_init(panel);
  Serial.printf("esp_lcd_panel_init: %s\n", esp_err_to_name(err));
  return err == ESP_OK;
}

#endif

void putPixel(int x, int y, uint16_t color) {
  if (x < 0 || x >= kWidth || y < 0 || y >= kHeight) return;
  const int ox = x;
  const int oy = y;
  if (output_rotation_enabled) {
    switch (displayState().displayRotation & 0x03) {
      case 1:
        x = kWidth - 1 - oy;
        y = ox;
        break;
      case 2:
        x = kWidth - 1 - ox;
        y = kHeight - 1 - oy;
        break;
      case 3:
        x = oy;
        y = kHeight - 1 - ox;
        break;
      default:
        break;
    }
  }
  framebuffer[y * kWidth + x] = color;
}

void blendPixel(int x, int y, uint16_t color, uint8_t alpha) {
  if (x < 0 || x >= kWidth || y < 0 || y >= kHeight) return;
  const int ox = x;
  const int oy = y;
  if (output_rotation_enabled) {
    switch (displayState().displayRotation & 0x03) {
      case 1:
        x = kWidth - 1 - oy;
        y = ox;
        break;
      case 2:
        x = kWidth - 1 - ox;
        y = kHeight - 1 - oy;
        break;
      case 3:
        x = oy;
        y = kHeight - 1 - ox;
        break;
      default:
        break;
    }
  }
  uint16_t& dst = framebuffer[y * kWidth + x];
  dst = blend565(dst, color, alpha);
}

void drawLine(int x0, int y0, int x1, int y1, uint16_t color) {
  int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
  int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;
  while (true) {
    putPixel(x0, y0, color);
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * err;
    if (e2 >= dy) {
      err += dy;
      x0 += sx;
    }
    if (e2 <= dx) {
      err += dx;
      y0 += sy;
    }
  }
}

void drawLineAlpha(int x0, int y0, int x1, int y1, uint16_t color, uint8_t alpha) {
  int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
  int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;
  while (true) {
    blendPixel(x0, y0, color, alpha);
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * err;
    if (e2 >= dy) {
      err += dy;
      x0 += sx;
    }
    if (e2 <= dx) {
      err += dx;
      y0 += sy;
    }
  }
}

void drawWideLineAlpha(int x0, int y0, int x1, int y1, uint16_t color, uint8_t alpha, uint8_t width) {
  const int dx = x1 - x0;
  const int dy = y1 - y0;
  const float len = sqrtf(static_cast<float>(dx * dx + dy * dy));
  if (len < 1.0f) {
    blendPixel(x0, y0, color, alpha);
    return;
  }
  const float nx = -dy / len;
  const float ny = dx / len;
  const int half = width / 2;
  for (int o = -half; o <= half; ++o) {
    const uint8_t lineAlpha = o == 0 ? alpha : static_cast<uint8_t>(alpha / (abs(o) + 1));
    drawLineAlpha(x0 + static_cast<int>(roundf(nx * o)), y0 + static_cast<int>(roundf(ny * o)),
                  x1 + static_cast<int>(roundf(nx * o)), y1 + static_cast<int>(roundf(ny * o)), color, lineAlpha);
  }
}

void drawDashedLineAlpha(int x0, int y0, int x1, int y1, uint16_t color, uint8_t alpha, uint8_t dash = 7, uint8_t gap = 5) {
  const int dx = x1 - x0;
  const int dy = y1 - y0;
  const float len = sqrtf(static_cast<float>(dx * dx + dy * dy));
  if (len < 1.0f) return;
  const float ux = dx / len;
  const float uy = dy / len;
  for (float d = 0; d < len; d += dash + gap) {
    const float e = min(len, d + dash);
    drawLineAlpha(x0 + static_cast<int>(roundf(ux * d)), y0 + static_cast<int>(roundf(uy * d)),
                  x0 + static_cast<int>(roundf(ux * e)), y0 + static_cast<int>(roundf(uy * e)), color, alpha);
  }
}

void markCoastRows(int x0, int y0, int x1, int y1, int* coastXByRow) {
  if (abs(y1 - y0) < 2) return;
  if (y0 > y1) {
    const int tx = x0; x0 = x1; x1 = tx;
    const int ty = y0; y0 = y1; y1 = ty;
  }
  y0 = max(12, min(468, y0));
  y1 = max(12, min(468, y1));
  for (int y = y0; y <= y1; ++y) {
    const float t = static_cast<float>(y - y0) / static_cast<float>(max(1, y1 - y0));
    const int x = x0 + static_cast<int>((x1 - x0) * t);
    const int coastX = max(12, min(468, x));
    if (coastXByRow[y] < 0 || coastX < coastXByRow[y]) coastXByRow[y] = coastX;
  }
}

void fillLandFromCoastRows(const int* coastXByRow, uint16_t land) {
  int lastCoastX = -1;
  for (int y = 12; y <= 468; ++y) {
    int coastX = coastXByRow[y];
    if (coastX < 0) coastX = lastCoastX;
    if (coastX < 0) continue;
    lastCoastX = coastX;
    for (int xx = coastX; xx < 468; ++xx) {
      const int dx = xx - 240;
      const int dy = y - 240;
      if (dx * dx + dy * dy <= kScopeRadius * kScopeRadius) putPixel(xx, y, land);
    }
  }
}

void drawCircle(int cx, int cy, int r, uint16_t color) {
  int x = -r, y = 0, err = 2 - 2 * r;
  do {
    putPixel(cx - x, cy + y, color);
    putPixel(cx - y, cy - x, color);
    putPixel(cx + x, cy - y, color);
    putPixel(cx + y, cy + x, color);
    int e2 = err;
    if (e2 <= y) err += ++y * 2 + 1;
    if (e2 > x || err > y) err += ++x * 2 + 1;
  } while (x < 0);
}

void drawCircleAlpha(int cx, int cy, int r, uint16_t color, uint8_t alpha) {
  int x = -r, y = 0, err = 2 - 2 * r;
  do {
    blendPixel(cx - x, cy + y, color, alpha);
    blendPixel(cx - y, cy - x, color, alpha);
    blendPixel(cx + x, cy - y, color, alpha);
    blendPixel(cx + y, cy + x, color, alpha);
    int e2 = err;
    if (e2 <= y) err += ++y * 2 + 1;
    if (e2 > x || err > y) err += ++x * 2 + 1;
  } while (x < 0);
}

void drawThickCircleAlpha(int cx, int cy, int r, uint16_t color, uint8_t alpha, uint8_t thickness) {
  const int half = max(0, static_cast<int>(thickness) / 2);
  for (int o = -half; o <= half; ++o) {
    if (r + o > 0) drawCircleAlpha(cx, cy, r + o, color, alpha);
  }
}

void drawDashedCircleAlpha(int cx, int cy, int r, uint16_t color, uint8_t alpha, uint8_t thickness) {
  constexpr float degToRad = 0.01745329252f;
  for (int deg = 0; deg < 360; deg += 18) {
    const float a0 = deg * degToRad;
    const float a1 = (deg + 10) * degToRad;
    drawWideLineAlpha(cx + static_cast<int>(cosf(a0) * r), cy + static_cast<int>(sinf(a0) * r),
                      cx + static_cast<int>(cosf(a1) * r), cy + static_cast<int>(sinf(a1) * r), color, alpha, thickness);
  }
}

void fillRect(int x, int y, int w, int h, uint16_t color) {
  for (int yy = y; yy < y + h; ++yy) {
    for (int xx = x; xx < x + w; ++xx) {
      putPixel(xx, yy, color);
    }
  }
}

void fillRectAlpha(int x, int y, int w, int h, uint16_t color, uint8_t alpha) {
  for (int yy = y; yy < y + h; ++yy) {
    for (int xx = x; xx < x + w; ++xx) {
      blendPixel(xx, yy, color, alpha);
    }
  }
}

void fillRoundRectAlpha(int x, int y, int w, int h, int r, uint16_t color, uint8_t alpha) {
  fillRectAlpha(x + r, y, w - 2 * r, h, color, alpha);
  fillRectAlpha(x, y + r, w, h - 2 * r, color, alpha);
  for (int yy = -r; yy <= r; ++yy) {
    for (int xx = -r; xx <= r; ++xx) {
      if (xx * xx + yy * yy <= r * r) {
        blendPixel(x + r + xx, y + r + yy, color, alpha);
        blendPixel(x + w - r - 1 + xx, y + r + yy, color, alpha);
        blendPixel(x + r + xx, y + h - r - 1 + yy, color, alpha);
        blendPixel(x + w - r - 1 + xx, y + h - r - 1 + yy, color, alpha);
      }
    }
  }
}

void drawFilledCircle(int cx, int cy, int r, uint16_t color) {
  for (int y = -r; y <= r; ++y) {
    for (int x = -r; x <= r; ++x) {
      if (x * x + y * y <= r * r) putPixel(cx + x, cy + y, color);
    }
  }
}

void drawFilledCircleAlpha(int cx, int cy, int r, uint16_t color, uint8_t alpha) {
  for (int y = -r; y <= r; ++y) {
    for (int x = -r; x <= r; ++x) {
      if (x * x + y * y <= r * r) blendPixel(cx + x, cy + y, color, alpha);
    }
  }
}

int edge(int ax, int ay, int bx, int by, int px, int py) {
  return (px - ax) * (by - ay) - (py - ay) * (bx - ax);
}

void drawFilledTriangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t color) {
  const int minX = max(0, min(x0, min(x1, x2)));
  const int maxX = min(kWidth - 1, max(x0, max(x1, x2)));
  const int minY = max(0, min(y0, min(y1, y2)));
  const int maxY = min(kHeight - 1, max(y0, max(y1, y2)));
  for (int y = minY; y <= maxY; ++y) {
    for (int x = minX; x <= maxX; ++x) {
      const int e0 = edge(x0, y0, x1, y1, x, y);
      const int e1 = edge(x1, y1, x2, y2, x, y);
      const int e2 = edge(x2, y2, x0, y0, x, y);
      if ((e0 >= 0 && e1 >= 0 && e2 >= 0) || (e0 <= 0 && e1 <= 0 && e2 <= 0)) putPixel(x, y, color);
    }
  }
}

void drawFilledTriangleAlpha(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t color, uint8_t alpha) {
  if (edge(x0, y0, x1, y1, x2, y2) == 0 || alpha == 0) return;
  const int xs[] = {x0, x1, x2};
  const int ys[] = {y0, y1, y2};
  const int minY = max(0, min(y0, min(y1, y2)));
  const int maxY = min(kHeight - 1, max(y0, max(y1, y2)));
  // Intersect each scanline with the triangle. Only covered pixels are visited;
  // the old bounding-box rasterizer scanned mostly empty space for radar rays.
  for (int y = minY; y <= maxY; ++y) {
    int minNum = 0, maxNum = 0, minDen = 1, maxDen = 1;
    bool found = false;
    const auto include = [&](int num, int den) {
      if (den < 0) { num = -num; den = -den; }
      if (!found || static_cast<int64_t>(num) * minDen < static_cast<int64_t>(minNum) * den) {
        minNum = num; minDen = den;
      }
      if (!found || static_cast<int64_t>(num) * maxDen > static_cast<int64_t>(maxNum) * den) {
        maxNum = num; maxDen = den;
      }
      found = true;
    };
    for (int i = 0; i < 3; ++i) {
      const int j = (i + 1) % 3;
      if (y < min(ys[i], ys[j]) || y > max(ys[i], ys[j])) continue;
      const int dy = ys[j] - ys[i];
      if (dy == 0) {
        include(xs[i], 1); include(xs[j], 1);
      } else {
        include(xs[i] * dy + (y - ys[i]) * (xs[j] - xs[i]), dy);
      }
    }
    if (!found) continue;
    const int first = max(0, minNum >= 0 ? (minNum + minDen - 1) / minDen : minNum / minDen);
    const int last = min(kWidth - 1, maxNum >= 0 ? maxNum / maxDen : (maxNum - maxDen + 1) / maxDen);
    for (int x = first; x <= last; ++x) blendPixel(x, y, color, alpha);
  }
}

void drawFilledQuadAlpha(int x0, int y0, int x1, int y1, int x2, int y2, int x3, int y3, uint16_t color, uint8_t alpha) {
  drawFilledTriangleAlpha(x0, y0, x1, y1, x2, y2, color, alpha);
  drawFilledTriangleAlpha(x0, y0, x2, y2, x3, y3, color, alpha);
}

void drawSweepWedge(float angle, uint16_t color, uint8_t widthDeg) {
  const int cx = 240;
  const int cy = 240;
  const uint8_t width = max(8, min(90, static_cast<int>(widthDeg)));
  const int steps = max(6, min(18, static_cast<int>(width / 3)));
  for (int step = 0; step < steps; ++step) {
    const float segment = static_cast<float>(width) / static_cast<float>(steps);
    const float a0 = (angle - width + step * segment) * 0.01745329252f;
    const float a1 = (angle - width + (step + 1) * segment) * 0.01745329252f;
    const int r0 = 16;
    const int r1 = kProjectionRadius;
    const float t = static_cast<float>(step + 1) / static_cast<float>(steps);
    const uint8_t alpha = static_cast<uint8_t>(min(42, 4 + static_cast<int>(t * t * 38)));
    const int x00 = cx + static_cast<int>(cosf(a0) * r0);
    const int y00 = cy + static_cast<int>(sinf(a0) * r0);
    const int x01 = cx + static_cast<int>(cosf(a1) * r0);
    const int y01 = cy + static_cast<int>(sinf(a1) * r0);
    const int x10 = cx + static_cast<int>(cosf(a0) * r1);
    const int y10 = cy + static_cast<int>(sinf(a0) * r1);
    const int x11 = cx + static_cast<int>(cosf(a1) * r1);
    const int y11 = cy + static_cast<int>(sinf(a1) * r1);
    drawFilledQuadAlpha(x00, y00, x10, y10, x11, y11, x01, y01, color, alpha);
  }
}

void drawSweepTrail(float angle, uint16_t color, uint8_t widthDeg) {
  const uint8_t width = max<uint8_t>(8, min<uint8_t>(90, widthDeg));
  const uint8_t bands = 5;
  const float step = static_cast<float>(width) / static_cast<float>(bands);
  const int inner = 0;
  for (uint8_t i = 0; i < bands; ++i) {
    const float nearOffset = step * static_cast<float>(i);
    const float farOffset = step * static_cast<float>(i + 1);
    const float aNear = (angle - nearOffset) * 0.01745329252f;
    const float aFar = (angle - farOffset) * 0.01745329252f;
    const int outer = kProjectionRadius;
    const int x00 = 240 + static_cast<int>(cosf(aFar) * inner);
    const int y00 = 240 + static_cast<int>(sinf(aFar) * inner);
    const int x01 = 240 + static_cast<int>(cosf(aNear) * inner);
    const int y01 = 240 + static_cast<int>(sinf(aNear) * inner);
    const int x10 = 240 + static_cast<int>(cosf(aFar) * outer);
    const int y10 = 240 + static_cast<int>(sinf(aFar) * outer);
    const int x11 = 240 + static_cast<int>(cosf(aNear) * outer);
    const int y11 = 240 + static_cast<int>(sinf(aNear) * outer);
    const uint8_t alpha = static_cast<uint8_t>(52 - i * 9);
    drawFilledQuadAlpha(x00, y00, x10, y10, x11, y11, x01, y01, color, alpha);
  }
  const float a = angle * 0.01745329252f;
  const float ux = cosf(a);
  const float uy = sinf(a);
  const float nx = -uy;
  const float ny = ux;
  const int x1 = 240;
  const int y1 = 240;
  const int x2 = 240 + static_cast<int>(ux * kProjectionRadius);
  const int y2 = 240 + static_cast<int>(uy * kProjectionRadius);
  drawLineAlpha(x1, y1, x2, y2, color, 225);
  drawLineAlpha(x1 + static_cast<int>(nx), y1 + static_cast<int>(ny),
                x2 + static_cast<int>(nx), y2 + static_cast<int>(ny), color, 75);
  drawLineAlpha(x1 - static_cast<int>(nx), y1 - static_cast<int>(ny),
                x2 - static_cast<int>(nx), y2 - static_cast<int>(ny), color, 55);
}

void drawCrosshair(uint16_t color) {
  const uint8_t thickness = max(1, min(5, static_cast<int>(displayState().crosshairThickness)));
  if (displayState().crosshairStyle == 1) {
    drawDashedLineAlpha(240, 14, 240, 466, color, 100, 10, 10);
    drawDashedLineAlpha(14, 240, 466, 240, color, 100, 10, 10);
    if (thickness > 1) {
      drawDashedLineAlpha(239, 14, 239, 466, color, 65, 10, 10);
      drawDashedLineAlpha(241, 14, 241, 466, color, 65, 10, 10);
      drawDashedLineAlpha(14, 239, 466, 239, color, 65, 10, 10);
      drawDashedLineAlpha(14, 241, 466, 241, color, 65, 10, 10);
    }
  } else {
    drawWideLineAlpha(240, 14, 240, 466, color, 90, thickness);
    drawWideLineAlpha(14, 240, 466, 240, color, 90, thickness);
  }
}

void drawDigit(int x, int y, int digit, uint16_t color, int scale = 3) {
  static const uint8_t font[10][5] = {
      {0b111, 0b101, 0b101, 0b101, 0b111},
      {0b010, 0b110, 0b010, 0b010, 0b111},
      {0b111, 0b001, 0b111, 0b100, 0b111},
      {0b111, 0b001, 0b111, 0b001, 0b111},
      {0b101, 0b101, 0b111, 0b001, 0b001},
      {0b111, 0b100, 0b111, 0b001, 0b111},
      {0b111, 0b100, 0b111, 0b101, 0b111},
      {0b111, 0b001, 0b010, 0b010, 0b010},
      {0b111, 0b101, 0b111, 0b101, 0b111},
      {0b111, 0b101, 0b111, 0b001, 0b111},
  };
  if (digit < 0 || digit > 9) return;
  for (int row = 0; row < 5; ++row) {
    for (int col = 0; col < 3; ++col) {
      if (font[digit][row] & (1 << (2 - col))) {
        fillRect(x + col * scale, y + row * scale, scale, scale, color);
      }
    }
  }
}

uint8_t glyphRow(char c, int row) {
  c = c >= 'a' && c <= 'z' ? c - 32 : c;
  switch (c) {
    case 'A': { static const uint8_t g[] = {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}; return g[row]; }
    case 'B': { static const uint8_t g[] = {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}; return g[row]; }
    case 'C': { static const uint8_t g[] = {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}; return g[row]; }
    case 'D': { static const uint8_t g[] = {0x1E,0x11,0x11,0x11,0x11,0x11,0x1E}; return g[row]; }
    case 'E': { static const uint8_t g[] = {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}; return g[row]; }
    case 'F': { static const uint8_t g[] = {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}; return g[row]; }
    case 'G': { static const uint8_t g[] = {0x0E,0x11,0x10,0x17,0x11,0x11,0x0E}; return g[row]; }
    case 'H': { static const uint8_t g[] = {0x11,0x11,0x11,0x1F,0x11,0x11,0x11}; return g[row]; }
    case 'I': { static const uint8_t g[] = {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}; return g[row]; }
    case 'J': { static const uint8_t g[] = {0x07,0x02,0x02,0x02,0x12,0x12,0x0C}; return g[row]; }
    case 'K': { static const uint8_t g[] = {0x11,0x12,0x14,0x18,0x14,0x12,0x11}; return g[row]; }
    case 'L': { static const uint8_t g[] = {0x10,0x10,0x10,0x10,0x10,0x10,0x1F}; return g[row]; }
    case 'M': { static const uint8_t g[] = {0x11,0x1B,0x15,0x15,0x11,0x11,0x11}; return g[row]; }
    case 'N': { static const uint8_t g[] = {0x11,0x19,0x15,0x13,0x11,0x11,0x11}; return g[row]; }
    case 'O': { static const uint8_t g[] = {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}; return g[row]; }
    case 'P': { static const uint8_t g[] = {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}; return g[row]; }
    case 'Q': { static const uint8_t g[] = {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}; return g[row]; }
    case 'R': { static const uint8_t g[] = {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}; return g[row]; }
    case 'S': { static const uint8_t g[] = {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}; return g[row]; }
    case 'T': { static const uint8_t g[] = {0x1F,0x04,0x04,0x04,0x04,0x04,0x04}; return g[row]; }
    case 'U': { static const uint8_t g[] = {0x11,0x11,0x11,0x11,0x11,0x11,0x0E}; return g[row]; }
    case 'V': { static const uint8_t g[] = {0x11,0x11,0x11,0x11,0x0A,0x0A,0x04}; return g[row]; }
    case 'W': { static const uint8_t g[] = {0x11,0x11,0x11,0x15,0x15,0x1B,0x11}; return g[row]; }
    case 'X': { static const uint8_t g[] = {0x11,0x0A,0x04,0x04,0x04,0x0A,0x11}; return g[row]; }
    case 'Y': { static const uint8_t g[] = {0x11,0x0A,0x04,0x04,0x04,0x04,0x04}; return g[row]; }
    case 'Z': { static const uint8_t g[] = {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}; return g[row]; }
    case '0': { static const uint8_t g[] = {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}; return g[row]; }
    case '1': { static const uint8_t g[] = {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}; return g[row]; }
    case '2': { static const uint8_t g[] = {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F}; return g[row]; }
    case '3': { static const uint8_t g[] = {0x1E,0x01,0x01,0x0E,0x01,0x01,0x1E}; return g[row]; }
    case '4': { static const uint8_t g[] = {0x12,0x12,0x12,0x1F,0x02,0x02,0x02}; return g[row]; }
    case '5': { static const uint8_t g[] = {0x1F,0x10,0x10,0x1E,0x01,0x01,0x1E}; return g[row]; }
    case '6': { static const uint8_t g[] = {0x0E,0x10,0x10,0x1E,0x11,0x11,0x0E}; return g[row]; }
    case '7': { static const uint8_t g[] = {0x1F,0x01,0x02,0x04,0x08,0x08,0x08}; return g[row]; }
    case '8': { static const uint8_t g[] = {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}; return g[row]; }
    case '9': { static const uint8_t g[] = {0x0E,0x11,0x11,0x0F,0x01,0x01,0x0E}; return g[row]; }
    case '+': { static const uint8_t g[] = {0x00,0x04,0x04,0x1F,0x04,0x04,0x00}; return g[row]; }
    case '=': { static const uint8_t g[] = {0x00,0x00,0x1F,0x00,0x1F,0x00,0x00}; return g[row]; }
    case '%': { static const uint8_t g[] = {0x19,0x1A,0x02,0x04,0x08,0x0B,0x13}; return g[row]; }
    case '?': { static const uint8_t g[] = {0x0E,0x11,0x01,0x02,0x04,0x00,0x04}; return g[row]; }
    case '-': { static const uint8_t g[] = {0x00,0x00,0x00,0x1F,0x00,0x00,0x00}; return g[row]; }
    case '.': { static const uint8_t g[] = {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C}; return g[row]; }
    case '/': { static const uint8_t g[] = {0x01,0x02,0x02,0x04,0x08,0x08,0x10}; return g[row]; }
    case ':': { static const uint8_t g[] = {0x00,0x0C,0x0C,0x00,0x0C,0x0C,0x00}; return g[row]; }
    case '"': { static const uint8_t g[] = {0x0A,0x0A,0x0A,0x00,0x00,0x00,0x00}; return g[row]; }
    case '\'': { static const uint8_t g[] = {0x04,0x04,0x08,0x00,0x00,0x00,0x00}; return g[row]; }
    case '_': { static const uint8_t g[] = {0x00,0x00,0x00,0x00,0x00,0x00,0x1F}; return g[row]; }
    case '(': { static const uint8_t g[] = {0x02,0x04,0x08,0x08,0x08,0x04,0x02}; return g[row]; }
    case ')': { static const uint8_t g[] = {0x08,0x04,0x02,0x02,0x02,0x04,0x08}; return g[row]; }
    case '>': { static const uint8_t g[] = {0x10,0x08,0x04,0x02,0x04,0x08,0x10}; return g[row]; }
    case '<': { static const uint8_t g[] = {0x01,0x02,0x04,0x08,0x04,0x02,0x01}; return g[row]; }
    default: return 0;
  }
}

uint8_t styledGlyphRow(char c, int row) {
  c = c >= 'a' && c <= 'z' ? c - 32 : c;
  const uint8_t style = displayState().fontStyle > 2 ? 0 : displayState().fontStyle;
  if (style == 1) {
    switch (c) {
      case 'A': { static const uint8_t g[] = {0x04,0x0A,0x11,0x1F,0x11,0x11,0x11}; return g[row]; }
      case 'B': { static const uint8_t g[] = {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}; return g[row]; }
      case 'C': { static const uint8_t g[] = {0x0F,0x10,0x10,0x10,0x10,0x10,0x0F}; return g[row]; }
      case 'D': { static const uint8_t g[] = {0x1E,0x11,0x11,0x11,0x11,0x11,0x1E}; return g[row]; }
      case 'E': { static const uint8_t g[] = {0x1F,0x10,0x10,0x1C,0x10,0x10,0x1F}; return g[row]; }
      case 'F': { static const uint8_t g[] = {0x1F,0x10,0x10,0x1C,0x10,0x10,0x10}; return g[row]; }
      case 'G': { static const uint8_t g[] = {0x0F,0x10,0x10,0x13,0x11,0x11,0x0F}; return g[row]; }
      case 'H': { static const uint8_t g[] = {0x11,0x11,0x11,0x1F,0x11,0x11,0x11}; return g[row]; }
      case 'I': { static const uint8_t g[] = {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}; return g[row]; }
      case 'J': { static const uint8_t g[] = {0x07,0x02,0x02,0x02,0x12,0x12,0x0C}; return g[row]; }
      case 'K': { static const uint8_t g[] = {0x11,0x12,0x14,0x18,0x14,0x12,0x11}; return g[row]; }
      case 'L': { static const uint8_t g[] = {0x10,0x10,0x10,0x10,0x10,0x10,0x1F}; return g[row]; }
      case 'M': { static const uint8_t g[] = {0x11,0x1B,0x15,0x11,0x11,0x11,0x11}; return g[row]; }
      case 'N': { static const uint8_t g[] = {0x11,0x19,0x15,0x13,0x11,0x11,0x11}; return g[row]; }
      case 'O': { static const uint8_t g[] = {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}; return g[row]; }
      case 'P': { static const uint8_t g[] = {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}; return g[row]; }
      case 'Q': { static const uint8_t g[] = {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}; return g[row]; }
      case 'R': { static const uint8_t g[] = {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}; return g[row]; }
      case 'S': { static const uint8_t g[] = {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}; return g[row]; }
      case 'T': { static const uint8_t g[] = {0x1F,0x04,0x04,0x04,0x04,0x04,0x04}; return g[row]; }
      case 'U': { static const uint8_t g[] = {0x11,0x11,0x11,0x11,0x11,0x11,0x0E}; return g[row]; }
      case 'V': { static const uint8_t g[] = {0x11,0x11,0x11,0x0A,0x0A,0x0A,0x04}; return g[row]; }
      case 'W': { static const uint8_t g[] = {0x11,0x11,0x11,0x15,0x15,0x15,0x0A}; return g[row]; }
      case 'X': { static const uint8_t g[] = {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}; return g[row]; }
      case 'Y': { static const uint8_t g[] = {0x11,0x11,0x0A,0x04,0x04,0x04,0x04}; return g[row]; }
      case 'Z': { static const uint8_t g[] = {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}; return g[row]; }
      case '0': { static const uint8_t g[] = {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}; return g[row]; }
      case '1': { static const uint8_t g[] = {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}; return g[row]; }
      case '2': { static const uint8_t g[] = {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F}; return g[row]; }
      case '3': { static const uint8_t g[] = {0x1E,0x01,0x01,0x0E,0x01,0x01,0x1E}; return g[row]; }
      case '4': { static const uint8_t g[] = {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}; return g[row]; }
      case '5': { static const uint8_t g[] = {0x1F,0x10,0x10,0x1E,0x01,0x11,0x0E}; return g[row]; }
      case '6': { static const uint8_t g[] = {0x07,0x08,0x10,0x1E,0x11,0x11,0x0E}; return g[row]; }
      case '7': { static const uint8_t g[] = {0x1F,0x01,0x02,0x04,0x08,0x08,0x08}; return g[row]; }
      case '8': { static const uint8_t g[] = {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}; return g[row]; }
      case '9': { static const uint8_t g[] = {0x0E,0x11,0x11,0x0F,0x01,0x02,0x1C}; return g[row]; }
      default: return glyphRow(c, row);
    }
  }
  if (style == 2) {
    switch (c) {
      case 'A': { static const uint8_t g[] = {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}; return g[row]; }
      case 'B': { static const uint8_t g[] = {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}; return g[row]; }
      case 'C': { static const uint8_t g[] = {0x0F,0x10,0x10,0x10,0x10,0x10,0x0F}; return g[row]; }
      case 'D': { static const uint8_t g[] = {0x1E,0x11,0x11,0x11,0x11,0x11,0x1E}; return g[row]; }
      case 'E': { static const uint8_t g[] = {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}; return g[row]; }
      case 'F': { static const uint8_t g[] = {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}; return g[row]; }
      case 'G': { static const uint8_t g[] = {0x0F,0x10,0x10,0x13,0x11,0x11,0x0F}; return g[row]; }
      case 'H': { static const uint8_t g[] = {0x11,0x11,0x11,0x1F,0x11,0x11,0x11}; return g[row]; }
      case 'I': { static const uint8_t g[] = {0x1F,0x04,0x04,0x04,0x04,0x04,0x1F}; return g[row]; }
      case 'J': { static const uint8_t g[] = {0x07,0x02,0x02,0x02,0x12,0x12,0x0C}; return g[row]; }
      case 'K': { static const uint8_t g[] = {0x11,0x12,0x14,0x18,0x14,0x12,0x11}; return g[row]; }
      case 'L': { static const uint8_t g[] = {0x10,0x10,0x10,0x10,0x10,0x10,0x1F}; return g[row]; }
      case 'M': { static const uint8_t g[] = {0x11,0x1B,0x15,0x15,0x11,0x11,0x11}; return g[row]; }
      case 'N': { static const uint8_t g[] = {0x11,0x19,0x15,0x13,0x11,0x11,0x11}; return g[row]; }
      case 'O': { static const uint8_t g[] = {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}; return g[row]; }
      case 'P': { static const uint8_t g[] = {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}; return g[row]; }
      case 'Q': { static const uint8_t g[] = {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}; return g[row]; }
      case 'R': { static const uint8_t g[] = {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}; return g[row]; }
      case 'S': { static const uint8_t g[] = {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}; return g[row]; }
      case 'T': { static const uint8_t g[] = {0x1F,0x04,0x04,0x04,0x04,0x04,0x04}; return g[row]; }
      case 'U': { static const uint8_t g[] = {0x11,0x11,0x11,0x11,0x11,0x11,0x0E}; return g[row]; }
      case 'V': { static const uint8_t g[] = {0x11,0x11,0x11,0x11,0x0A,0x0A,0x04}; return g[row]; }
      case 'W': { static const uint8_t g[] = {0x11,0x11,0x11,0x15,0x15,0x1B,0x11}; return g[row]; }
      case 'X': { static const uint8_t g[] = {0x11,0x0A,0x04,0x04,0x04,0x0A,0x11}; return g[row]; }
      case 'Y': { static const uint8_t g[] = {0x11,0x0A,0x04,0x04,0x04,0x04,0x04}; return g[row]; }
      case 'Z': { static const uint8_t g[] = {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}; return g[row]; }
      case '0': { static const uint8_t g[] = {0x1F,0x11,0x13,0x15,0x19,0x11,0x1F}; return g[row]; }
      case '1': { static const uint8_t g[] = {0x04,0x0C,0x14,0x04,0x04,0x04,0x1F}; return g[row]; }
      case '2': { static const uint8_t g[] = {0x1F,0x01,0x01,0x1F,0x10,0x10,0x1F}; return g[row]; }
      case '3': { static const uint8_t g[] = {0x1F,0x01,0x01,0x0F,0x01,0x01,0x1F}; return g[row]; }
      case '4': { static const uint8_t g[] = {0x11,0x11,0x11,0x1F,0x01,0x01,0x01}; return g[row]; }
      case '5': { static const uint8_t g[] = {0x1F,0x10,0x10,0x1F,0x01,0x01,0x1F}; return g[row]; }
      case '6': { static const uint8_t g[] = {0x1F,0x10,0x10,0x1F,0x11,0x11,0x1F}; return g[row]; }
      case '7': { static const uint8_t g[] = {0x1F,0x01,0x02,0x04,0x08,0x08,0x08}; return g[row]; }
      case '8': { static const uint8_t g[] = {0x1F,0x11,0x11,0x1F,0x11,0x11,0x1F}; return g[row]; }
      case '9': { static const uint8_t g[] = {0x1F,0x11,0x11,0x1F,0x01,0x01,0x1F}; return g[row]; }
      default: return glyphRow(c, row);
    }
  }
  return glyphRow(c, row);
}

uint8_t glyphPixelWidth(char c) {
  c = c >= 'a' && c <= 'z' ? c - 32 : c;
  const uint8_t style = displayState().fontStyle > 2 ? 0 : displayState().fontStyle;
  if (style != 1) return 5;
  switch (c) {
    case 'I':
    case '1':
    case '.':
      return 3;
    case 'J':
    case 'L':
    case 'T':
    case '/':
    case '-':
      return 4;
    case 'M':
    case 'W':
      return 5;
    default:
      return 5;
  }
}

uint8_t textAdvance(char c) {
  const uint8_t style = displayState().fontStyle > 2 ? 0 : displayState().fontStyle;
  return glyphPixelWidth(c) + (style == 1 ? 1 : 1);
}

void drawGlyphCell(int x, int y, int w, int h, uint16_t color, uint8_t style) {
  if (style == 1) {
    fillRectAlpha(x, y, w, h, color, 235);
  } else if (style == 2) {
    fillRectAlpha(x, y, w, h, color, 230);
    if (w > 1 && h > 1) {
      blendPixel(x, y, color, 120);
      blendPixel(x + w - 1, y, color, 120);
      blendPixel(x, y + h - 1, color, 120);
      blendPixel(x + w - 1, y + h - 1, color, 120);
    }
  } else {
    fillRect(x, y, w, h, color);
  }
}

void drawChar(int x, int y, micro_radar::text::Glyph glyph, uint16_t color, int scale = 1,
              int clipLeft = 0, int clipRight = kWidth, int clipTop = 0, int clipBottom = kHeight) {
  const char c = static_cast<char>(glyph.base);
  const uint8_t style = displayState().fontStyle > 2 ? 0 : displayState().fontStyle;
  const uint8_t width = glyphPixelWidth(c);
  const int firstRow = glyph.accent != micro_radar::text::None && glyph.accent != micro_radar::text::Cedilla ? -3 : 0;
  const int lastRow = glyph.accent == micro_radar::text::Cedilla ? 9 : 7;
  for (int row = firstRow; row < lastRow; ++row) {
    const uint8_t bits = row >= 0 && row < 7 ? styledGlyphRow(c, row) : micro_radar::text::accentRow(glyph.accent, row);
    for (int col = 0; col < width; ++col) {
      if (bits & (1 << (4 - col))) {
        const int left = max(clipLeft, x + col * scale);
        const int right = min(clipRight, x + (col + 1) * scale);
        const int top = max(clipTop, y + row * scale);
        const int bottom = min(clipBottom, y + (row + 1) * scale);
        if (right > left && bottom > top) drawGlyphCell(left, top, right - left, bottom - top, color, style);
      }
    }
  }
}

void drawText(int x, int y, const char* text, uint16_t color, int scale = 1) {
  int cursor = x;
  while (text && *text) {
    const auto glyph = micro_radar::text::nextGlyph(text);
    if (glyph.base != ' ') drawChar(cursor, y, glyph, color, scale);
    cursor += textAdvance(static_cast<char>(glyph.base)) * scale;
  }
}

int textWidth(const char* text, int scale = 1) {
  int w = 0;
  while (text && *text) {
    const auto glyph = micro_radar::text::nextGlyph(text);
    w += textAdvance(static_cast<char>(glyph.base)) * scale;
  }
  return w;
}

int textWidthPercent(const char* text, uint8_t scalePercent) {
  int w = 0;
  while (text && *text) {
    const auto glyph = micro_radar::text::nextGlyph(text);
    w += max(3, (textAdvance(static_cast<char>(glyph.base)) * static_cast<int>(scalePercent) + 50) / 100);
  }
  return w;
}

void drawTextSoft(int x, int y, const char* value, uint16_t color, int scale = 1) {
  drawText(x + 1, y + 1, value, rgb565(0, 0, 0), scale);
  drawText(x, y, value, color, scale);
}

void drawCharPercent(int x, int y, micro_radar::text::Glyph glyph, uint16_t color, uint8_t scalePercent) {
  const char c = static_cast<char>(glyph.base);
  const int glyphW = glyphPixelWidth(c);
  const int sx = max(1, (glyphW * static_cast<int>(scalePercent) + 50) / 100);
  const int sy = max(1, (7 * static_cast<int>(scalePercent) + 50) / 100);
  const uint8_t style = displayState().fontStyle > 2 ? 0 : displayState().fontStyle;
  const int accentTop = glyph.accent != micro_radar::text::None && glyph.accent != micro_radar::text::Cedilla ? (3 * sy + 6) / 7 : 0;
  const int accentBottom = glyph.accent == micro_radar::text::Cedilla ? (2 * sy + 6) / 7 : 0;
  for (int yy = -accentTop; yy < sy + accentBottom; ++yy) {
    const int srcRow = yy < 0 ? -((-yy * 7 + sy - 1) / sy) : yy * 7 / sy;
    const uint8_t bits = srcRow >= 0 && srcRow < 7 ? styledGlyphRow(c, srcRow) : micro_radar::text::accentRow(glyph.accent, srcRow);
    for (int xx = 0; xx < sx; ++xx) {
      const int srcCol = min(4, xx * 5 / sx);
      if (bits & (1 << (4 - srcCol))) {
        if (style == 2) {
          blendPixel(x + xx, y + yy, color, 220);
        } else {
          putPixel(x + xx, y + yy, color);
        }
      }
    }
  }
}

void drawTextPercent(int x, int y, const char* text, uint16_t color, uint8_t scalePercent) {
  int cursor = x;
  while (text && *text) {
    const auto glyph = micro_radar::text::nextGlyph(text);
    if (glyph.base != ' ') drawCharPercent(cursor, y, glyph, color, scalePercent);
    cursor += max(3, (textAdvance(static_cast<char>(glyph.base)) * static_cast<int>(scalePercent) + 50) / 100);
  }
}

void drawTextSoftPercent(int x, int y, const char* value, uint16_t color, uint8_t scalePercent) {
  drawTextPercent(x + 1, y + 1, value, rgb565(0, 0, 0), scalePercent);
  drawTextPercent(x, y, value, color, scalePercent);
}

void drawLabelBackplate(int x, int y, const char* value, uint8_t scalePercent, int detailLines, bool selected, bool light, uint8_t opacityPercent) {
  const int w = textWidthPercent(value, scalePercent) + 10;
  const int lineStep = max(8, (10 * static_cast<int>(scalePercent) + 50) / 100);
  const int glyphHeight = max(7, (7 * static_cast<int>(scalePercent) + 50) / 100);
  const int h = glyphHeight + 6 + detailLines * lineStep;
  const uint16_t fill = light ? rgb565(8, 22, 20) : rgb565(2, 11, 10);
  const uint16_t edge = light ? rgb565(42, 98, 80) : rgb565(16, 54, 42);
  const uint8_t alpha = selected ? 205 : static_cast<uint8_t>(min(145, max(0, static_cast<int>(opacityPercent)) * 145 / 100));
  const int bw = max(w, 50);
  if (alpha > 0) {
    fillRectAlpha(x - 5, y - 3, bw, h, rgb565(0, 0, 0), min(160, alpha + 35));
    fillRectAlpha(x - 4, y - 4, bw, h, fill, alpha);
    drawLineAlpha(x - 2, y - 4, x + bw - 8, y - 4, edge, selected ? 210 : 95);
    drawLineAlpha(x - 2, y + h - 4, x + bw - 8, y + h - 4, edge, selected ? 135 : 45);
  }
  if (selected) drawLineAlpha(x - 1, y - 6, x + bw - 12, y - 6, rgb565(40, 242, 110), 190);
}

void drawNumber(int x, int y, uint16_t number, uint16_t color, int scale = 3) {
  char buf[8] = {};
  snprintf(buf, sizeof(buf), "%u", number);
  int cursor = x;
  for (const char* p = buf; *p; ++p) {
    drawDigit(cursor, y, *p - '0', color, scale);
    cursor += 4 * scale;
  }
}

void drawNumberSoft(int x, int y, uint16_t number, uint16_t color, int scale = 3) {
  drawNumber(x + 1, y + 1, number, rgb565(0, 0, 0), scale);
  drawNumber(x, y, number, color, scale);
}

void drawScopeText(int x, int y, const char* value, uint16_t color, int scale = 2) {
  drawTextSoft(x + 1, y + 1, value, rgb565(0, 25, 11), scale);
  drawTextSoft(x, y, value, color, scale);
}

void drawStatusOverlay() {
  if (displayState().pinchActive) {
    char label[28] {};
    const unsigned range=displayState().metricUnits ? displayState().pinchRangeNm*1852/1000 : displayState().pinchRangeNm;
    snprintf(label,sizeof(label),"ZOOM %u %s",range,displayState().metricUnits ? "KM" : "NM");
    const uint16_t color=rgb565(104,236,215);
    fillRectAlpha(112,84,256,47,rgb565(0,12,18),255);
    drawTextSoft(240-textWidth(label,2)/2,91,label,color,2);
    drawTextSoft(240-textWidth("RELEASE TO APPLY")/2,116,"RELEASE TO APPLY",rgb565(193,223,224),1);
    return;
  }
  const char* value = nullptr;
  uint16_t color = rgb565(255, 34, 34);
  if (!displayState().wifiConnected) {
    value = "NO WIFI";
  } else if (displayState().mapLoading) {
    value = "MAP LOADING";
    color = rgb565(255, 214, 48);
  }
  if (!value) return;
  const int scale = 2;
  const int w = textWidth(value, scale) + 24;
  const int x = max(16, 240 - w / 2);
  const int y = 92;
  fillRectAlpha(x, y - 5, w, 28, rgb565(0, 0, 0), 255);
  drawTextSoft(x + 12, y, value, color, scale);
}

void drawCenteredScopeText(int y, const char* value, uint16_t color, int scale = 2) {
  const int w = textWidth(value, scale);
  drawScopeText(max(8, 240 - w / 2), y, value, color, scale);
}

void drawPill(int x, int y, int w, int h, uint16_t border, uint16_t fill) {
  const int r = h / 2;
  fillRect(x + r, y, w - h, h, fill);
  drawFilledCircle(x + r, y + r, r, fill);
  drawFilledCircle(x + w - r, y + r, r, fill);
  drawCircle(x + r, y + r, r, border);
  drawCircle(x + w - r, y + r, r, border);
  fillRect(x + r, y, w - h, 2, border);
  fillRect(x + r, y + h - 2, w - h, 2, border);
}

void drawAircraftMarker(const MicroRadarDisplayAircraft& ac, uint16_t color) {
  const int cx = 240 + ac.x;
  const int cy = 240 + ac.y;
  if (cx < -42 || cx >= kWidth + 42 || cy < -42 || cy >= kHeight + 42) return;
  const float scale = max(0.70f, min(1.60f, displayState().aircraftIconScale ? displayState().aircraftIconScale / 100.0f : displayState().uiScale / 100.0f));

  const uint8_t iconType = ac.iconType < (sizeof(kAircraftSprites) / sizeof(kAircraftSprites[0])) ? ac.iconType : AIRCRAFT_ICON_NARROW_JET;
  const AircraftSpriteDef& sprite = kAircraftSprites[iconType];
  int heading = ac.headingDeg % 360;
  if (heading < 0) heading += 360;
  const uint8_t rotationIndex = static_cast<uint8_t>(((heading * sprite.rotations) + 180) / 360) % sprite.rotations;
  const int halfW = static_cast<int>(ceilf(sprite.w * scale * 0.5f));
  const int halfH = static_cast<int>(ceilf(sprite.h * scale * 0.5f));
  const float invScale = 1.0f / scale;

  for (int dy = -halfH; dy <= halfH; ++dy) {
    const int py = cy + dy;
    if (py < 0 || py >= kHeight) continue;
    const float sy = dy * invScale + (sprite.h - 1) * 0.5f;
    const int iy = static_cast<int>(sy + 0.5f);
    if (iy < 0 || iy >= sprite.h) continue;
    const AircraftSpriteRow& row = sprite.rows[rotationIndex * sprite.h + iy];
    for (int dx = -halfW; dx <= halfW; ++dx) {
      const int px = cx + dx;
      if (px < 0 || px >= kWidth) continue;
      const float sx = dx * invScale + (sprite.w - 1) * 0.5f;
      const int ix = static_cast<int>(sx + 0.5f);
      if (ix < row.first || ix >= row.first + row.count) continue;
      const uint32_t idx = row.offset + ix - row.first;
      const uint8_t alpha = sprite.alpha[idx];
      if (alpha < 18) continue;
      uint16_t pixel = sprite.rgb[idx];
      if (ac.emergencyActive) pixel = blend565(pixel, rgb565(255, 24, 24), 185);
      else if (ac.stale) pixel = blend565(pixel, rgb565(95, 100, 96), 165);
      else if (color != rgb888To565(0xF5EC00)) pixel = tint565PreserveLight(pixel, color);
      blendPixel(px + 2, py + 2, rgb565(0, 0, 0), static_cast<uint8_t>(alpha / 3));
      blendPixel(px, py, pixel, alpha);
    }
  }
  if (ac.selected) {
    drawCircleAlpha(cx, cy, static_cast<int>(22 * scale), rgb565(255, 184, 77), 210);
    drawCircleAlpha(cx, cy, static_cast<int>(26 * scale), rgb565(255, 184, 77), 90);
  }
  if (ac.tracked) {
    drawCircleAlpha(cx, cy, static_cast<int>(30 * scale), rgb565(255, 244, 168), 140);
  }
}

void drawCenteredText(int y, const char* textValue, uint16_t color, int scale = 1) {
  const int w = textWidth(textValue, scale);
  drawTextSoft(max(8, 240 - w / 2), y, textValue, color, scale);
}

void drawCenteredTextOffset(int y, const char* textValue, uint16_t color, int scale, int xOffset) {
  const int w = textWidth(textValue, scale);
  drawTextSoft(max(8, 240 - w / 2 + xOffset), y, textValue, color, scale);
}

constexpr int kDetailValueLeft = 200;
constexpr int kDetailValueRight = 418;
constexpr int kDetailScrollRows[] = {128, 164};
struct DetailScroll {
  uint32_t key = 0;
  uint32_t startedMs = 0;
  int offset = 0;
};
DetailScroll detail_scroll[2];

const MicroRadarDisplayAircraft* selectedDetailAircraft() {
  for (uint16_t i = 0; i < displayState().aircraftRendered && i < MICRO_RADAR_MAX_DISPLAY_AIRCRAFT; ++i) {
    if (displayState().aircraft[i].selected) return &displayState().aircraft[i];
  }
  return nullptr;
}

const MicroRadarDisplayDetails* selectedFullDetails(const MicroRadarDisplayAircraft& selected) {
  const auto& details = displayState().selectedDetails;
  return details.icao[0] && !strcmp(details.icao, selected.icao) ? &details : nullptr;
}

const char* detailAirline(const MicroRadarDisplayAircraft& selected) {
  if (const auto* details = selectedFullDetails(selected)) {
    if (details->airline[0]) return details->airline;
    if (details->operatorName[0]) return details->operatorName;
  }
  if (selected.airline[0]) return selected.airline;
  if (selected.operatorName[0]) return selected.operatorName;
  if (selected.routeLookupState == micro_radar::RouteLookupState::Ready) return "NOT REPORTED";
  return micro_radar::routeLookupLabel(selected.routeLookupState, selected.routeLookupChangedMs,
                                      millis(), displayState().wifiConnected, selected.routeCallsignValid);
}

const char* detailScrollValue(const MicroRadarDisplayAircraft& selected, int row) {
  if (row == 0) return detailAirline(selected);
  if (const auto* details = selectedFullDetails(selected)) {
    if (details->modelName[0]) return details->modelName;
  }
  return selected.modelName[0] ? selected.modelName : selected.typeCode;
}

uint8_t updateDetailScroll(bool reset) {
  const auto* selected = selectedDetailAircraft();
  uint8_t changed = 0;
  const uint32_t now = millis();
  for (int row = 0; row < 2; ++row) {
    auto& scroll = detail_scroll[row];
    const char* value = selected ? detailScrollValue(*selected, row) : "";
    uint32_t key = hashBytes(2166136261UL, value, strlen(value));
    if (selected) key = hashBytes(key, selected->icao, sizeof(selected->icao));
    key = hashByte(key, displayState().fontStyle);
    if (reset || key != scroll.key) { scroll.key = key; scroll.startedMs = now; }
    const int overflow = max(0, textWidth(value, 2) + 1 - (kDetailValueRight - kDetailValueLeft));
    int offset = 0;
    if (overflow) {
      // Millisecond-based motion is independent of frame rate. Pause at both
      // ends, then return at the same 36 pixels/second without a wrap jump.
      constexpr uint32_t pauseMs = 1200;
      const uint32_t travelMs = (overflow * 1000UL + 35) / 36;
      const uint32_t phase = (now - scroll.startedMs) % (2 * (pauseMs + travelMs));
      if (phase < pauseMs) offset = 0;
      else if (phase < pauseMs + travelMs) offset = (phase - pauseMs) * overflow / travelMs;
      else if (phase < 2 * pauseMs + travelMs) offset = overflow;
      else offset = overflow - (phase - 2 * pauseMs - travelMs) * overflow / travelMs;
    }
    if (offset != scroll.offset) changed |= 1 << row;
    scroll.offset = offset;
  }
  return changed;
}

void drawDetailValue(int y, const char* value, uint16_t color, int offset) {
  if (!value || !value[0]) value = "-";
  for (int shadow = 1; shadow >= 0; --shadow) {
    const char* cursor = value;
    int x = kDetailValueLeft - offset + shadow;
    while (*cursor && x < kDetailValueRight) {
      const auto glyph = micro_radar::text::nextGlyph(cursor);
      if (x + 10 > kDetailValueLeft) {
        drawChar(x, y + shadow, glyph, shadow ? rgb565(0, 0, 0) : color, 2,
                 kDetailValueLeft, kDetailValueRight);
      }
      x += textAdvance(static_cast<char>(glyph.base)) * 2;
    }
  }
}

void drawDetailRow(int y, const char* label, const char* value, uint16_t labelColor, uint16_t valueColor, int offset = 0) {
  constexpr int kScale = 2;
  drawTextSoft(72, y, label, labelColor, kScale);
  drawDetailValue(y, value, valueColor, offset);
}

void drawDetailMetricBox(int x, int y, int w, const char* label, const char* value, uint16_t accent, uint16_t valueColor) {
  fillRoundRectAlpha(x, y, w, 52, 7, rgb565(3, 16, 15), 178);
  drawLineAlpha(x + 8, y + 5, x + w - 10, y + 5, boost565(accent, 80), 120);
  drawTextSoft(x + 10, y + 10, label, boost565(accent, 72), 1);
  drawTextSoft(x + 10, y + 28, value && value[0] ? value : "-", valueColor, 2);
}

void drawDetailTextLine(int x, int y, const char* label, const char* value, uint16_t labelColor, uint16_t valueColor) {
  drawTextSoft(x, y, label, labelColor, 1);
  drawTextSoft(x + 94, y - 3, value && value[0] ? value : "-", valueColor, 2);
}

void drawAircraftDetailPage() {
  const uint16_t bg = rgb888To565(displayState().scopeOutsideColor);
  const uint16_t panelBg = rgb888To565(displayState().detailBackgroundColor);
  const uint16_t accent = rgb888To565(displayState().labelColor);
  const uint16_t detail = rgb888To565(displayState().detailLabelColor);
  const uint16_t emergencyRed = rgb565(255, 32, 32);
  const uint16_t muted = rgb565(118, 146, 136);
  for (int y = 0; y < kHeight; ++y) {
    for (int x = 0; x < kWidth; ++x) {
      const int dx = x - 240;
      const int dy = y - 240;
      putPixel(x, y, (dx * dx + dy * dy <= kScopeRadius * kScopeRadius) ? panelBg : bg);
    }
  }
  for (int r = kScopeEdgeRadius - 10; r <= kScopeEdgeRadius; r += 5) drawCircleAlpha(240, 240, r, accent, r == kScopeEdgeRadius ? 135 : 35);
  drawCircleAlpha(240, 240, 176, detail, 22);
  drawCircleAlpha(240, 240, 118, detail, 18);
  const auto* selected = selectedDetailAircraft();
  if (!selected) {
    drawCenteredText(190, "NO AIRCRAFT SELECTED", muted, 1);
  } else {
    const uint16_t activeAccent = selected->emergencyActive ? emergencyRed : detail;
    const uint16_t valueColor = accent;
    drawCenteredText(44, selected->emergencyActive ? "EMERGENCY" : "AIRCRAFT", selected->emergencyActive ? emergencyRed : detail, 1);
    drawCenteredTextOffset(64, selected->label[0] ? selected->label : selected->icao, activeAccent, 3, 3);

    char altitude[18] = {};
    char speed[18] = {};
    char heading[18] = {};
    char squawk[18] = {};
    char route[24] = {};
    char identity[32] = {};
    if (selected->altitudeFt > 0) snprintf(altitude, sizeof(altitude), "FL%ld", static_cast<long>(selected->altitudeFt / 100));
    if (selected->speedKt > 0) snprintf(speed, sizeof(speed), "%u KT", static_cast<unsigned>(selected->speedKt));
    snprintf(heading, sizeof(heading), "%d DEG", static_cast<int>(selected->headingDeg));
    if (selected->squawk[0] != '\0') snprintf(squawk, sizeof(squawk), "%s", selected->squawk);
    if (selected->routeOrigin[0] != '\0' || selected->routeDestination[0] != '\0') {
      snprintf(route, sizeof(route), "%s > %s", selected->routeOrigin[0] ? selected->routeOrigin : "?", selected->routeDestination[0] ? selected->routeDestination : "?");
    } else {
      snprintf(route,sizeof(route),"%s",micro_radar::routeLookupLabel(selected->routeLookupState,selected->routeLookupChangedMs,millis(),displayState().wifiConnected,selected->routeCallsignValid));
    }
    snprintf(identity, sizeof(identity), "%s", selected->registration[0] ? selected->registration : selected->icao);

    drawLineAlpha(72, 104, 408, 104, activeAccent, 105);
    // Keep a clean backdrop for the two animated value strips. The radar
    // invalidates its static cache when leaving this page.
    if (static_framebuffer) memcpy(static_framebuffer, framebuffer, kWidth * kHeight * sizeof(uint16_t));
    drawDetailRow(128, "AIRLINE", detailAirline(*selected), detail, valueColor, detail_scroll[0].offset);
    drawDetailRow(164, "MODEL", detailScrollValue(*selected, 1), detail, valueColor, detail_scroll[1].offset);
    drawDetailRow(200, "ROUTE", route, detail, valueColor);
    drawDetailRow(236, "ID", identity, detail, valueColor);
    drawDetailRow(272, "ALT", altitude, detail, valueColor);
    drawDetailRow(308, "SPD", speed, detail, valueColor);
    drawDetailRow(344, "HDG", heading, detail, valueColor);
    drawDetailRow(380, "SQUAWK", squawk, detail, selected->emergencyActive ? emergencyRed : valueColor);
    if (selected->emergencyActive) {
      drawDetailRow(406, "STATUS", selected->emergency[0] ? selected->emergency : "EMERGENCY", detail, emergencyRed);
    }
  }
  drawLineAlpha(174, 421, 306, 421, accent, 85);
  drawCenteredText(430, "DISMISS", accent, 2);
}

void drawScopeBezel(uint16_t edge, uint16_t dim, uint16_t text, bool showOuterRangeRing, bool showScopeEdge) {
  if (!showScopeEdge) return;
  const uint8_t thickness = max<uint8_t>(1, min<uint8_t>(5, displayState().scopeEdgeThickness ? displayState().scopeEdgeThickness : 1));
  drawThickCircleAlpha(240, 240, kScopeEdgeRadius, rgb565(0, 0, 0), 170, thickness + 1);
  drawThickCircleAlpha(240, 240, kScopeEdgeRadius - 1, edge, 150, thickness);
  if (showOuterRangeRing) drawCircleAlpha(240, 240, kProjectionRadius, edge, 65);
  for (int deg = 0; deg < 360; deg += 10) {
    const float a = deg * 0.01745329252f;
    const int outer = kScopeEdgeRadius - 4;
    const int inner = outer - (deg % 30 == 0 ? 10 : 5);
    const uint8_t alpha = deg % 30 == 0 ? 110 : 55;
    drawLineAlpha(240 + static_cast<int>(cosf(a) * inner), 240 + static_cast<int>(sinf(a) * inner),
                  240 + static_cast<int>(cosf(a) * outer), 240 + static_cast<int>(sinf(a) * outer), deg % 90 == 0 ? text : dim, alpha);
  }
}

constexpr int kMaxQrVersion=13;
uint8_t qrModules[qrcodegen_BUFFER_LEN_FOR_VERSION(kMaxQrVersion)] {};
char qrPayload[320] {};
bool qrValid=false;
void prepareQr(const char* url) {
  if(!strcmp(url,qrPayload))return;
  snprintf(qrPayload,sizeof(qrPayload),"%s",url);
  uint8_t scratch[qrcodegen_BUFFER_LEN_FOR_VERSION(kMaxQrVersion)] {};
  qrValid=url[0]&&qrcodegen_encodeText(url,scratch,qrModules,qrcodegen_Ecc_MEDIUM,1,kMaxQrVersion,qrcodegen_Mask_AUTO,true);
}
void drawQr(int left, int top, int module) {
  const int modules = qrcodegen_getSize(qrModules);
  const int side = (modules + 8) * module;
  fillRect(left, top, side, side, 0xffff);
  for (int y = 0; y < modules; ++y)
    for (int x = 0; x < modules; ++x)
      if (qrcodegen_getModule(qrModules, x, y))
        fillRect(left + (x + 4) * module, top + (y + 4) * module, module, module, 0);
}

void drawInitialSetup(uint16_t text, uint16_t accent, uint16_t muted) {
  const auto& s = displayState();
  const bool home = s.wifiConnected && s.stationIp[0] && strcmp(s.stationIp, "0.0.0.0");
  const bool phone = s.setupApReady && s.setupPhoneConnected && s.setupIp[0] && strcmp(s.setupIp, "0.0.0.0");
  const bool panel = home || phone;
  drawCenteredText(39, panel ? "ÉTAPE 2 / 2" : "ÉTAPE 1 / 2", accent, 2);
  if (!home && !s.setupApReady) {
    drawCenteredText(100, s.savedWifiAvailable ? "WI-FI MAISON" : "BIENVENUE", text, 3);
    if (s.savedWifiAvailable) {
      drawCenteredText(156, s.wifiSsid, accent, textWidth(s.wifiSsid, 2) <= 410 ? 2 : 1);
      drawCenteredText(201, s.wifiConnecting ? "CONNEXION EN COURS..." : "RÉSEAU INDISPONIBLE", text, 2);
    } else {
      drawCenteredText(166, "PRENEZ VOTRE TÉLÉPHONE", text, 2);
      drawCenteredText(203, "POUR CONFIGURER LE RADAR", text, 2);
    }
    drawCenteredText(261, "WI-FI DU RADAR OUVERT PENDANT 5 MIN", muted, 1);
    fillRoundRectAlpha(100, 302, 280, 48, 12, accent, 255);
    drawCenteredText(319, s.setupActive ? "ARRÊTER" : "ACTIVER WI-FI RADAR", rgb565(3,16,20), 2);
    if (s.setupActive) drawCenteredText(377, "NOUVEL ESSAI EN COURS", muted, 2);
    else if (s.savedWifiAvailable) drawCenteredText(377, "RÉESSAYER MAISON", text, 2);
    return;
  }

  drawCenteredText(73, home ? "SCANNEZ POUR CONFIGURER" : phone ? "FERMEZ LA CAMÉRA" : "SCANNEZ POUR REJOINDRE", text, 2);
  char url[32];
  snprintf(url, sizeof(url), "http://%s/", home ? s.stationIp : s.setupIp);
  prepareQr(panel ? url : "WIFI:T:nopass;S:DesktopAirspace-Setup;;");
  if (qrValid) {
    const int side = (qrcodegen_getSize(qrModules) + 8) * 5;
    drawQr(240 - side / 2, 196 - side / 2, 5);
  }
  drawCenteredText(302, panel ? url : "DesktopAirspace-Setup", accent, 2);
  if (home) {
    drawCenteredText(335, "TÉLÉPHONE SUR LE MÊME WI-FI", text, 2);
    drawCenteredText(367, s.wifiSsid, muted, textWidth(s.wifiSsid, 2) <= 342 ? 2 : 1);
  } else {
    char remaining[40];
    snprintf(remaining, sizeof(remaining), "WI-FI RADAR  %u:%02u", s.setupSecondsRemaining / 60, s.setupSecondsRemaining % 60);
    if (panel && s.savedWifiAvailable && !s.wifiConnecting) {
      drawCenteredText(335, remaining, muted, 1);
      drawCenteredText(377, "RÉESSAYER MAISON", text, 2);
    } else {
      drawCenteredText(335, s.wifiConnecting ? "CONNEXION AU WI-FI MAISON..." :
                     panel ? "ATTENDEZ LE PORTAIL OU SCANNEZ CE CODE" : "RESTEZ CONNECTÉ SANS INTERNET", text, 1);
      drawCenteredText(365, remaining, muted, 2);
    }
  }
  drawCenteredText(431, home ? "CHANGER WI-FI" : "ARRÊTER", muted, 2);
}

void drawSetupPage() {
  // Use readable fixed colors even if the user's radar palette is very dim.
  const uint16_t bg = rgb565(3, 16, 20);
  const uint16_t text = rgb565(229, 245, 240);
  const uint16_t accent = rgb565(66, 225, 166);
  const uint16_t muted = rgb565(152, 180, 182);
  for (int y = 0; y < kHeight; ++y) {
    for (int x = 0; x < kWidth; ++x) putPixel(x, y, bg);
  }
  drawCircleAlpha(240, 240, 234, accent, 150);
  if (displayState().initialSetup) {
    drawInitialSetup(text, accent, muted);
    return;
  }
  drawCenteredText(48, "SETUP", accent, 3);
  char connection[80] = {};
  if (displayState().wifiConnected) {
    snprintf(connection, sizeof(connection), "CONNECTE A \"%s\"", displayState().wifiSsid);
  } else if (displayState().wifiConnecting) {
    snprintf(connection, sizeof(connection), "CONNEXION A \"%s\" EN COURS", displayState().wifiSsid);
  } else {
    snprintf(connection, sizeof(connection), "MODE CONFIGURATION");
  }
  drawCenteredText(90, connection, muted, 1);
  drawCenteredText(120, displayState().setupActive ? "CONNECT PHONE TO" : "SETUP HOTSPOT IS OFF", text, 1);
  drawCenteredText(144, displayState().setupActive ? "DesktopAirspace-Setup" : "ACTIVATE ON THIS SCREEN", accent, 2);
  char hotspotStatus[64] = {};
  if (displayState().setupApReady) {
    snprintf(hotspotStatus, sizeof(hotspotStatus), "CLOSES IN %u:%02u / NO PASSWORD", displayState().setupSecondsRemaining / 60, displayState().setupSecondsRemaining % 60);
  } else {
    snprintf(hotspotStatus, sizeof(hotspotStatus), "%s", displayState().setupActive ? "HOTSPOT FAILED - RETRYING" : "TAP START FOR A 5-MINUTE SESSION");
  }
  drawCenteredText(175, hotspotStatus, muted, 1);
  drawCenteredText(204, displayState().setupApReady ? "OPEN IN YOUR BROWSER" : "HOTSPOT CLOSES WHEN WI-FI CONNECTS", text, 1);
  char url[32] = {};
  snprintf(url, sizeof(url), "http://%s", displayState().setupIp);
  drawCenteredText(226, displayState().setupApReady ? url : "HOTSPOT OFF", accent, 2);
  if (displayState().wifiConnected) {
    snprintf(url, sizeof(url), "ON YOUR WI-FI: %s", displayState().stationIp);
    drawCenteredText(263, url, muted, 1);
  } else {
    drawCenteredText(263, displayState().setupApReady ? "SETUP TAB: SAVE NEW WI-FI" : "START HOTSPOT TO CONFIGURE WI-FI", muted, 1);
  }
  drawCenteredText(279, "POWERED BY GEOAPIFY / (C) OPENMAPTILES", muted, 1);
  drawCenteredText(291, "(C) OPENSTREETMAP CONTRIBUTORS", muted, 1);
  fillRoundRectAlpha(100, 302, 280, 48, 12, rgb565(16, 68, 59), 255);
  drawCenteredText(319, displayState().setupActive ? "STOP SETUP WI-FI" : "START SETUP WI-FI", text, 2);
  fillRoundRectAlpha(100, 360, 280, 48, 12, rgb565(23, 43, 51), 255);
  drawCenteredText(377, displayState().savedWifiAvailable ? "RETRY SAVED WI-FI" : "NO SAVED WI-FI", muted, 2);
  drawCenteredText(430, "BACK", accent, 2);
}

#include "WeatherPage.inc"
#include "BriefingPage.inc"
#include "FlightPage.inc"

void drawAircraftLayer(uint16_t first, uint16_t last) {
  const bool light = displayState().lightTheme;
  const uint16_t aircraftYellow = rgb888To565(displayState().aircraftColor);
  const uint16_t stale = rgb565(120, 125, 120);
  const uint16_t trail = rgb888To565(displayState().trailColor);
  const uint16_t text = rgb888To565(displayState().labelColor);
  const uint16_t amber = text;
  const uint16_t altitudeText = rgb888To565(displayState().altitudeLabelColor);
  const uint16_t speedText = rgb888To565(displayState().speedLabelColor);
  for (uint16_t i = first; i < last; ++i) {
      if (displayState().trailsEnabled) {
        const uint8_t trailCount = displayState().aircraft[i].trailCount > 8 ? 8 : displayState().aircraft[i].trailCount;
        for (uint8_t j = 0; j < trailCount; ++j) {
          const int tx = 240 + displayState().aircraft[i].trailX[j];
          const int ty = 240 + displayState().aircraft[i].trailY[j];
          if (tx > 20 && tx < 460 && ty > 20 && ty < 460) {
            drawFilledCircleAlpha(tx, ty, j < 3 ? 3 : 2, trail, j < 3 ? 130 : 80);
            if (j < 2) drawCircleAlpha(tx, ty, 4 - j, trail, 80);
          }
        }
      }
      const auto& aircraft = displayState().aircraft[i];
      const bool highlighted = micro_radar::aircraftMatchesHighlight(displayState().highlightCallsign, aircraft.label, aircraft.icao, aircraft.registration);
      const uint16_t aircraftColor = aircraft.emergencyActive ? rgb565(255, 32, 32)
                                      : aircraft.stale ? stale
                                      : highlighted ? rgb888To565(displayState().highlightColor) : aircraftYellow;
      drawAircraftMarker(displayState().aircraft[i], aircraftColor);
      const bool labelsOff = displayState().aircraftLabelMode == 3;
      const bool showLabel = !labelsOff && (displayState().aircraft[i].selected || (displayState().labelDensity > 0 && i < displayState().labelDensity * 4));
      if (showLabel && displayState().aircraft[i].label[0] != '\0') {
        const float iconScale = max(0.70f, min(1.60f, displayState().aircraftIconScale ? displayState().aircraftIconScale / 100.0f : displayState().uiScale / 100.0f));
        const uint8_t textScale = max(70, min(220, displayState().aircraftTextScale ? static_cast<int>(displayState().aircraftTextScale) : 100));
        const int lineStep = max(8, (10 * static_cast<int>(textScale) + 50) / 100);
        const int iconX = 240 + displayState().aircraft[i].x;
        const int iconY = 240 + displayState().aircraft[i].y;
        const int labelAnchorOffsetPx = max(12, min(60, static_cast<int>(displayState().aircraftLabelSpacing ? displayState().aircraftLabelSpacing : 28)));
        int lx = iconX + static_cast<int>(labelAnchorOffsetPx * iconScale);
        int ly = iconY - 16;
        ly = max(34, min(418, ly));
        if (lx > 36 && lx < 468 && ly > 36 && ly < 420) {
          const bool fullLabels = displayState().aircraftLabelMode == 2;
          const bool basicLabels = displayState().aircraftLabelMode == 1 || displayState().aircraft[i].selected;
          const int detailLines = (basicLabels || fullLabels)
                                      ? (displayState().aircraft[i].altitudeFt > 0 && displayState().aircraft[i].speedKt > 0 ? 2 : 1)
                                      : 0;
          drawLabelBackplate(lx, ly, displayState().aircraft[i].label, textScale, detailLines, displayState().aircraft[i].selected, light,
                             displayState().labelBackplateOpacity);
          drawLineAlpha(iconX + static_cast<int>(24 * iconScale), iconY, lx - 7, ly + 6,
                        displayState().aircraft[i].emergencyActive ? rgb565(255, 32, 32) : (displayState().aircraft[i].selected ? amber : text), displayState().aircraft[i].selected ? 135 : 70);
          const uint16_t primaryLabelColor = displayState().aircraft[i].emergencyActive ? rgb565(255, 32, 32) : (displayState().aircraft[i].selected ? amber : text);
          drawTextSoftPercent(lx, ly, displayState().aircraft[i].label, primaryLabelColor, textScale);
          if (basicLabels || fullLabels) {
            char altitude[10] = {};
            char speed[10] = {};
            if (displayState().aircraft[i].altitudeFt > 0) snprintf(altitude, sizeof(altitude), "FL%u", static_cast<unsigned>(displayState().aircraft[i].altitudeFt / 100));
            if (displayState().aircraft[i].speedKt > 0) snprintf(speed, sizeof(speed), "%uKT", static_cast<unsigned>(displayState().aircraft[i].speedKt));
            const uint16_t emergencyText = rgb565(255, 32, 32);
            if (altitude[0] != '\0') drawTextSoftPercent(lx, ly + lineStep, altitude,
                                                          displayState().aircraft[i].emergencyActive ? emergencyText : (displayState().aircraft[i].selected ? amber : altitudeText),
                                                          textScale);
            if (speed[0] != '\0') drawTextSoftPercent(lx, ly + lineStep * 2, speed,
                                                       displayState().aircraft[i].emergencyActive ? emergencyText : (displayState().aircraft[i].selected ? amber : speedText),
                                                       textScale);
          }
        }
      }
    }

}

DirtyRect logicalBand(uint16_t y0, uint16_t y1) {
  DirtyRect r;
  switch (displayState().displayRotation & 3) {
    case 1: includeRect(&r, y0, 0, y1, kHeight); break;
    case 2: includeRect(&r, 0, kHeight - y1, kWidth, kHeight - y0); break;
    case 3: includeRect(&r, kWidth - y1, 0, kWidth - y0, kHeight); break;
    default: includeRect(&r, 0, y0, kWidth, y1); break;
  }
  return r;
}

bool stepAircraftScene(uint32_t backgroundHash, uint32_t aircraftHash, uint32_t now) {
  const uint32_t start = micros();
  publication_rect = DirtyRect{};
  if (scene_build_active && (scene_build_style_hash != backgroundHash ||
      scene_build_state->highlightColor != displayState().highlightColor ||
      strcmp(scene_build_state->highlightCallsign, displayState().highlightCallsign) != 0)) {
    // A partly published scene no longer corresponds to its last completed hash.
    // Reverting to that old setting must still repair the published bands.
    if (scene_build_publishing && scene_publish_row > 0) scene_refresh_required = true;
    scene_build_active = false;
  }
  if (!scene_build_active && (!scene_cache_valid || scene_refresh_required ||
      (scene_cache_hash != aircraftHash && now - last_scene_ms >= 100))) {
    *scene_build_state = display_state;
    scene_build_copy_row = 0;
    scene_build_index = 0;
    scene_build_hash = aircraftHash;
    scene_build_style_hash = backgroundHash;
    scene_build_publishing = false;
    scene_build_active = true;
  }
  if (!scene_build_active) return false;
  if (scene_build_copy_row < kHeight) {
    const uint16_t rows = min<uint16_t>(64, kHeight - scene_build_copy_row);
    const size_t offset = scene_build_copy_row * kWidth;
    memcpy(scene_build_framebuffer + offset, static_framebuffer + offset, rows * kWidth * sizeof(uint16_t));
    if (!scene_cache_valid) {
      memcpy(scene_framebuffer + offset, static_framebuffer + offset, rows * kWidth * sizeof(uint16_t));
    }
    scene_build_copy_row += rows;
    if (scene_build_copy_row == kHeight) scene_cache_valid = true;
    last_scene_render_us = micros() - start;
    return false;
  }
  if (scene_build_publishing) {
    // Publish only one short band per frame. A complete sky update must never
    // force a full-screen copy/transfer in the same frame as the radar sweep.
    const uint16_t rows = min<uint16_t>(32, kHeight - scene_publish_row);
    const size_t offset = scene_publish_row * kWidth;
    const size_t bytes = rows * kWidth * sizeof(uint16_t);
    const bool changed = memcmp(scene_framebuffer + offset, scene_build_framebuffer + offset, bytes) != 0;
    if (changed) {
      memcpy(scene_framebuffer + offset, scene_build_framebuffer + offset, bytes);
      publication_rect = logicalBand(scene_publish_row, scene_publish_row + rows);
    }
    scene_publish_row += rows;
    if (scene_publish_row == kHeight) {
      scene_cache_hash = scene_build_hash;
      scene_style_hash = scene_build_style_hash;
      scene_build_active = scene_build_publishing = false;
      scene_refresh_required = false;
      last_scene_ms = millis();
      ++scene_redraws;
    }
    last_scene_render_us = micros() - start;
    return changed;
  }
  uint16_t* liveBuffer = framebuffer;
  framebuffer = scene_build_framebuffer;
  active_display_state = scene_build_state;
  const uint16_t count = min<uint16_t>(displayState().aircraftRendered, MICRO_RADAR_MAX_DISPLAY_AIRCRAFT);
  if (scene_build_index < count) {
    drawAircraftLayer(scene_build_index, scene_build_index + 1);
    ++scene_build_index;
    ++aircraft_steps;
  }
  framebuffer = liveBuffer;
  active_display_state = &display_state;
  last_scene_render_us = micros() - start;
  if (scene_build_index == count) {
    scene_build_publishing = true;
    scene_publish_row = 0;
  }
  return false;
}

void drawFrame() {
  if (displayState().flightOpen && !displayState().setupOpen) {
    const bool idle=micro_radar::flight::idleDisplay(displayState().followedFlight);
    if(idle!=flight_idle_active){resetFlightGlobe();flight_idle_active=idle;flight_cache_valid=false;}
    const bool globeChanged=!idle && !displayState().flightView && prepareFlightGlobe(displayState().followedFlight);
    uint32_t h=2166136261UL;
    if(idle)h=hashBytes(h,displayState().followedFlight.target.name,strlen(displayState().followedFlight.target.name));
    else h=hashBytes(h,&displayState().followedFlight,sizeof(displayState().followedFlight));
    h=hashBytes(h,&displayState().flightView,sizeof(displayState().flightView));
    h=hashBytes(h,&displayState().flightZoomPermille,sizeof(displayState().flightZoomPermille));
    h=hashBytes(h,&displayState().displayRotation,sizeof(displayState().displayRotation));
    h=hashBytes(h,&displayState().wifiConnected,sizeof(displayState().wifiConnected));
    h=hashBytes(h,&displayState().brightness,sizeof(displayState().brightness));
    const uint32_t age=micro_radar::flight::positionAge(displayState().followedFlight,millis());
    if(!idle)h=hashBytes(h,&age,sizeof(age));
    if(idle){const uint32_t tick=millis()/100;h=hashBytes(h,&tick,sizeof(tick));}
    applyBacklightBrightness(displayState().brightness);
    if (!flight_cache_valid || flight_cache_hash!=h || globeChanged) {
      drawFlightPage();
      setOutputBrightness(displayState().brightness);
      flushFullFrame();
      flight_cache_hash=h;
      flight_cache_valid=true;
    }
    setup_cache_valid=weather_cache_valid=briefing_cache_valid=detail_cache_valid=false;
    scene_cache_valid=scene_build_active=scene_build_publishing=previous_dynamic_rect_valid=false;
    return;
  }
  if (flight_cache_valid) { flight_cache_valid=false; static_cache_valid=false; resetFlightGlobe();flight_idle_active=false; }
  if (displayState().setupOpen) {
    uint32_t h = 2166136261UL;
    h = hashBytes(h, &displayState().initialSetup, sizeof(displayState().initialSetup));
    h = hashBytes(h, &displayState().setupPhoneConnected, sizeof(displayState().setupPhoneConnected));
    h = hashBytes(h, &displayState().setupActive, sizeof(displayState().setupActive));
    h = hashBytes(h, &displayState().setupSecondsRemaining, sizeof(displayState().setupSecondsRemaining));
    h = hashBytes(h, &displayState().setupApReady, sizeof(displayState().setupApReady));
    h = hashBytes(h, &displayState().savedWifiAvailable, sizeof(displayState().savedWifiAvailable));
    h = hashBytes(h, &displayState().wifiConnected, sizeof(displayState().wifiConnected));
    h = hashBytes(h, &displayState().wifiConnecting, sizeof(displayState().wifiConnecting));
    h = hashBytes(h, displayState().wifiSsid, sizeof(displayState().wifiSsid));
    h = hashBytes(h, &displayState().displayRotation, sizeof(displayState().displayRotation));
    h = hashBytes(h, displayState().stationIp, sizeof(displayState().stationIp));
    h = hashBytes(h, displayState().setupIp, sizeof(displayState().setupIp));
    h = hashBytes(h, &displayState().brightness, sizeof(displayState().brightness));
    const uint8_t brightness = max<uint8_t>(80, displayState().brightness);
    applyBacklightBrightness(brightness);
    if (!setup_cache_valid || setup_cache_hash != h) {
      drawSetupPage();
      setOutputBrightness(brightness);
      flushFullFrame();
      setup_cache_hash = h;
      setup_cache_valid = true;
    }
    detail_cache_valid = false;
    weather_cache_valid = false;
    briefing_cache_valid = false;
    scene_cache_valid = false;
    scene_build_active = false;
    previous_dynamic_rect_valid = false;
    return;
  }
  if (setup_cache_valid) {
    setup_cache_valid = false;
    static_cache_valid = false;
  }
  if (displayState().briefingOpen) {
    uint32_t h=2166136261U;
    const uint32_t revision=displayState().briefing?displayState().briefing->revision:0;
    const uint32_t minute=displayState().briefing?micro_radar::briefing::currentEpoch(*displayState().briefing,millis())/60:0;
    h=hashBytes(h,&revision,sizeof(revision));h=hashBytes(h,&minute,sizeof(minute));
    h=hashBytes(h,&displayState().briefingRaw,sizeof(displayState().briefingRaw));
    h=hashBytes(h,&displayState().briefingType,sizeof(displayState().briefingType));
    h=hashBytes(h,&displayState().briefingPage,sizeof(displayState().briefingPage));
    h=hashBytes(h,&displayState().briefingSelected,sizeof(displayState().briefingSelected));
    h=hashBytes(h,&displayState().weatherLocalTime,sizeof(displayState().weatherLocalTime));
    h=hashBytes(h,displayState().weatherTimeZone,sizeof(displayState().weatherTimeZone));
    h=hashBytes(h,&displayState().wifiConnected,sizeof(displayState().wifiConnected));
    h=hashBytes(h,&displayState().displayRotation,sizeof(displayState().displayRotation));
    h=hashBytes(h,&displayState().brightness,sizeof(displayState().brightness));
    const uint8_t brightness=max<uint8_t>(80,displayState().brightness);
    applyBacklightBrightness(brightness);
    if(!briefing_cache_valid||briefing_cache_hash!=h) {
      drawBriefingPage();setOutputBrightness(brightness);flushFullFrame();
      briefing_cache_hash=h;briefing_cache_valid=true;
    }
    weather_cache_valid=detail_cache_valid=false;
    scene_cache_valid=scene_build_active=previous_dynamic_rect_valid=false;
    return;
  }
  if(briefing_cache_valid){briefing_cache_valid=false;static_cache_valid=false;}
  if (displayState().weatherOpen) {
    uint32_t h = hashBytes(2166136261UL, &displayState().weather, sizeof(displayState().weather));
    h = hashBytes(h, displayState().weatherTimeZone, sizeof(displayState().weatherTimeZone));
    h = hashBytes(h, &displayState().weatherLocalTime, sizeof(displayState().weatherLocalTime));
    h = hashBytes(h, &displayState().weatherView, sizeof(displayState().weatherView));
    h = hashBytes(h, &displayState().weatherPage, sizeof(displayState().weatherPage));
    h = hashBytes(h, &displayState().weatherScrollOffset, sizeof(displayState().weatherScrollOffset));
    h = hashBytes(h, &displayState().displayRotation, sizeof(displayState().displayRotation));
    h = hashBytes(h, &displayState().brightness, sizeof(displayState().brightness));
    h = hashBytes(h, &displayState().wifiConnected, sizeof(displayState().wifiConnected));
    const uint32_t minute = micro_radar::weather::currentEpoch(displayState().weather, millis()) / 60;
    h = hashBytes(h, &minute, sizeof(minute));
    const uint8_t brightness = max<uint8_t>(80, displayState().brightness);
    applyBacklightBrightness(brightness);
    if (!weather_cache_valid || weather_cache_hash != h) {
      drawWeatherPage();
      setOutputBrightness(brightness);
      flushFullFrame();
      weather_cache_hash = h;
      weather_cache_valid = true;
    }
    detail_cache_valid = false;
    scene_cache_valid = scene_build_active = previous_dynamic_rect_valid = false;
    return;
  }
  if (weather_cache_valid) {
    weather_cache_valid = false;
    static_cache_valid = false;
  }
  if (displayState().detailOpen) {
    const uint32_t currentDetailHash = detailLayerHash();
    const uint8_t scrollChanged = updateDetailScroll(!detail_cache_valid);
    applyBacklightBrightness(displayState().brightness ? displayState().brightness : 255);
    if (!detail_cache_valid || detail_cache_hash != currentDetailHash || (scrollChanged && !static_framebuffer)) {
      drawAircraftDetailPage();
      setOutputBrightness(displayState().brightness ? displayState().brightness : 255);
      flushFullFrame();
      detail_cache_hash = currentDetailHash;
      detail_cache_valid = true;
    } else if (scrollChanged) {
      const auto* selected = selectedDetailAircraft();
      for (int row = 0; selected && row < 2; ++row) {
        if (!(scrollChanged & (1 << row))) continue;
        DirtyRect dirty;
        includeRect(&dirty, kDetailValueLeft, kDetailScrollRows[row] - 6,
                    kDetailValueRight, kDetailScrollRows[row] + 19);
        restoreRectFromCache(dirty, static_framebuffer);
        drawDetailValue(kDetailScrollRows[row], detailScrollValue(*selected, row),
                        rgb888To565(displayState().labelColor), detail_scroll[row].offset);
        flushRect(dirty);
      }
    }
    previous_dynamic_rect_valid = false;
    scene_cache_valid = false;
    scene_build_active = false;
    return;
  }
  if (detail_cache_valid) static_cache_valid = false;
  detail_cache_valid = false;
  const bool light = displayState().lightTheme;
  const uint32_t sweepRgb = displayState().sweepColor;
  const uint32_t aircraftRgb = displayState().aircraftColor;
  const uint32_t labelRgb = displayState().labelColor;
  const uint32_t detailLabelRgb = displayState().detailLabelColor;
  const uint32_t altitudeLabelRgb = displayState().altitudeLabelColor;
  const uint32_t speedLabelRgb = displayState().speedLabelColor;
  const uint32_t airportRgb = displayState().airportColor;
  const uint32_t airportLabelRgb = displayState().airportLabelColor;
  const uint16_t water = rgb888To565(displayState().waterColor);
  const uint16_t land = rgb888To565(displayState().landColor);
  const uint16_t scopeBg = water;
  const uint16_t outerBg = rgb888To565(displayState().scopeOutsideColor);
  const uint16_t bg = displayState().mapEnabled ? scopeBg : scopeBg;
  const uint16_t scopeColor = rgb888To565(displayState().scopeBackgroundColor);
  const uint16_t grid = scopeColor;
  const uint16_t sweep = rgb888To565(sweepRgb);
  const uint16_t aircraftYellow = rgb888To565(aircraftRgb);
  const uint16_t text = rgb888To565(labelRgb);
  const uint16_t detailText = rgb888To565(detailLabelRgb);
  const uint16_t altitudeText = rgb888To565(altitudeLabelRgb);
  const uint16_t speedText = rgb888To565(speedLabelRgb);
  const uint16_t airportLabel = rgb888To565(airportLabelRgb);
  const uint16_t amber = text;
  const uint16_t dim = scopeColor;
  const uint16_t trail = rgb888To565(displayState().trailColor);
  const uint16_t stale = rgb565(120, 125, 120);
  const uint16_t mapCoast = rgb888To565(displayState().mapCoastColor);
  const uint16_t mapBorder = rgb888To565(displayState().mapBorderColor);
  const uint16_t mapWaterLine = rgb888To565(displayState().mapWaterLineColor);
  const uint16_t crosshair = scopeColor;

  const uint32_t currentStaticHash = staticLayerHash();
  const uint32_t currentAircraftHash = aircraftLayerHash();
  const uint32_t now = millis();
  const bool cacheHit = static_cache_available && static_cache_valid && static_cache_hash == currentStaticHash;
  DirtyRect dirty;
  DirtyRect currentDynamic;
  includeDynamicRect(&currentDynamic, false);
  dirty = currentDynamic;
  if (previous_dynamic_rect_valid) {
    includeRect(&dirty, previous_dynamic_rect.x0, previous_dynamic_rect.y0, previous_dynamic_rect.x1, previous_dynamic_rect.y1);
  }
  if (cacheHit) {
    ++static_cache_hits;
  } else {
    scene_cache_valid = false;
    scene_build_active = false;
    ++static_cache_misses;
    const uint16_t sourceRange=displayState().rasterRangeNm ? displayState().rasterRangeNm : displayState().rangeNm;
    for (int x=0;x<kWidth;++x)
      raster_source_x[x]=micro_radar::map_raster::scaledCoordinate(x,displayState().rangeNm,sourceRange);
    for (int y=0;y<kHeight;++y)
      raster_source_y[y]=micro_radar::map_raster::scaledCoordinate(y,displayState().rangeNm,sourceRange);
    for (int y = 0; y < kHeight; ++y) {
      for (int x = 0; x < kWidth; ++x) {
        int dx = x - 240;
        int dy = y - 240;
        int d2 = dx * dx + dy * dy;
        if (d2 <= kScopeRadius * kScopeRadius) {
          uint16_t base = bg;
          if (displayState().mapEnabled && displayState().rasterBackgroundReady && displayState().rasterBackground) {
            const int sx=raster_source_x[x], sy=raster_source_y[y];
            if (sx>=0 && sy>=0) base = displayState().rasterBackground[sy*kWidth+sx];
            const uint8_t mapBrightness = displayState().mapBrightness > 100 ? 100 : displayState().mapBrightness;
            if (mapBrightness < 100) base = blend565(base, rgb565(0, 0, 0), 255 - static_cast<uint8_t>((mapBrightness * 255) / 100));
          }
          if (displayState().scopeEdgeEnabled && d2 > kProjectionRadius * kProjectionRadius) base = blend565(base, scopeColor, 48);
          else if (displayState().scopeEdgeEnabled && d2 > 206 * 206) base = blend565(base, rgb565(0, 0, 0), 26);
          putPixel(x, y, base);
        } else {
          putPixel(x, y, outerBg);
        }
      }
    }

    if (displayState().mapEnabled && displayState().mapSegmentCount > 0) {
      const uint16_t count = displayState().mapSegmentCount > MICRO_RADAR_MAX_DISPLAY_MAP_SEGMENTS ? MICRO_RADAR_MAX_DISPLAY_MAP_SEGMENTS : displayState().mapSegmentCount;
      int coastXByRow[kHeight];
      for (int i = 0; i < kHeight; ++i) coastXByRow[i] = -1;
      for (uint16_t i = 0; i < count; ++i) {
        const auto& s = displayState().mapSegments[i];
        if (s.kind == 1) markCoastRows(240 + s.x0, 240 + s.y0, 240 + s.x1, 240 + s.y1, coastXByRow);
      }
      fillLandFromCoastRows(coastXByRow, blend565(land, bg, 28));
      for (uint16_t i = 0; i < count; ++i) {
        const auto& s = displayState().mapSegments[i];
        if (s.kind != 1 && s.kind != 2) continue;
        const int x0 = 240 + s.x0;
        const int y0 = 240 + s.y0;
        const int x1 = 240 + s.x1;
        const int y1 = 240 + s.y1;
        if (s.kind == 1) {
          drawWideLineAlpha(x0, y0, x1, y1, rgb565(3, 8, 10), 105, 2);
          drawLineAlpha(x0, y0, x1, y1, mapCoast, 210);
        } else if (s.kind == 2) {
          drawDashedLineAlpha(x0, y0, x1, y1, mapBorder, 105, 8, 6);
        }
      }
    }
    if (displayState().mapEnabled && displayState().airportsEnabled && displayState().mapPointCount > 0) {
      const uint16_t airport = rgb888To565(airportRgb);
      const uint8_t count = displayState().mapPointCount > MICRO_RADAR_MAX_DISPLAY_MAP_POINTS ? MICRO_RADAR_MAX_DISPLAY_MAP_POINTS : displayState().mapPointCount;
      for (uint8_t i = 0; i < count; ++i) {
        const int px = 240 + displayState().mapPoints[i].x;
        const int py = 240 + displayState().mapPoints[i].y;
        if (px < 24 || px > 456 || py < 24 || py > 456) continue;
        if (displayState().airportIconType == 1) {
          drawFilledCircleAlpha(px, py, 4, airport, 210);
          drawCircleAlpha(px, py, 7, airport, 80);
        } else {
          if (displayState().airportIconType == 0) {
            drawFilledCircleAlpha(px, py, 11, bg, 205);
            drawCircleAlpha(px, py, 11, airport, 180);
          }
          drawWideLineAlpha(px - 8, py + 3, px + 8, py - 3, airport, 230, 2);
          drawLineAlpha(px - 3, py - 7, px + 3, py + 7, airport, 205);
          drawLineAlpha(px - 7, py - 3, px + 7, py + 3, airport, 150);
          drawFilledCircle(px, py, 2, airport);
        }
        if (displayState().airportLabelsEnabled && displayState().mapPoints[i].label[0] != '\0') {
          const uint8_t airportTextScale = max(70, min(160, displayState().airportLabelScale ? static_cast<int>(displayState().airportLabelScale) : 100));
          const int airportGlyphHeight = max(7, (7 * static_cast<int>(airportTextScale) + 50) / 100);
          const int tx = min(414, px + 14);
          const int ty = max(24, min(448, py - airportGlyphHeight / 2));
          drawTextSoftPercent(tx, ty, displayState().mapPoints[i].label, airportLabel, airportTextScale);
        }
      }
    }

    drawScopeBezel(grid, dim, text, displayState().rangeRingsEnabled && displayState().outerRangeRingEnabled, displayState().scopeEdgeEnabled);
    if (displayState().rangeRingsEnabled) {
      const int rings[] = {58, 116, 174, kProjectionRadius};
      const uint8_t thickness = max(1, min(5, static_cast<int>(displayState().rangeRingThickness)));
      for (uint8_t i = 0; i < 4; ++i) {
        if (i == 3 && (!displayState().outerRangeRingEnabled || !displayState().scopeEdgeEnabled)) continue;
        const int r = rings[i];
        if (displayState().rangeRingStyle == 1) {
        drawDashedCircleAlpha(240, 240, r, rgb565(0, 0, 0), 58, thickness + 1);
        drawDashedCircleAlpha(240, 240, r, grid, 112, thickness);
      } else {
        drawThickCircleAlpha(240, 240, r, rgb565(0, 0, 0), 58, thickness + 1);
        drawThickCircleAlpha(240, 240, r, grid, 112, thickness);
      }
        if (displayState().rangeRingLabelsEnabled) {
          const uint16_t value = displayState().metricUnits
                                     ? static_cast<uint16_t>((displayState().rangeNm * (i + 1) * 1852UL / 4UL + 500) / 1000)
                                     : static_cast<uint16_t>(displayState().rangeNm * (i + 1) / 4);
          char ringLabel[12] = {};
          snprintf(ringLabel, sizeof(ringLabel), "%u%s", value, displayState().metricUnits ? "km" : "nm");
          drawTextSoft(min(417, 247 + r), 228, ringLabel, grid, 1);
        }
      }
    }
    if (displayState().crosshairEnabled) {
      drawCrosshair(crosshair);
    }
    const uint16_t rangeValue = displayState().metricUnits ? static_cast<uint16_t>(displayState().rangeNm * 1852 / 1000) : displayState().rangeNm;
    char bottomRange[18] = {};
    snprintf(bottomRange, sizeof(bottomRange), "%u%s", rangeValue, displayState().metricUnits ? "km" : "nm");
    drawCenteredScopeText(424, bottomRange, text, 2);
    const uint16_t cardinalText = rgb888To565(displayState().cardinalLabelColor ? displayState().cardinalLabelColor : displayState().labelColor);
    const uint16_t ordinalText = rgb888To565(displayState().ordinalLabelColor ? displayState().ordinalLabelColor : displayState().labelColor);
    if (displayState().cardinalLabelsEnabled) {
      drawScopeText(235, 16, "N", cardinalText, 2);
      drawScopeText(235, 450, "S", cardinalText, 2);
      drawScopeText(18, 238, "W", cardinalText, 2);
      drawScopeText(438, 238, "E", cardinalText, 2);
    }
    if (displayState().ordinalLabelsEnabled) {
      drawScopeText(83, 78, "NW", ordinalText, 1);
      drawScopeText(382, 78, "NE", ordinalText, 1);
      drawScopeText(83, 393, "SW", ordinalText, 1);
      drawScopeText(382, 393, "SE", ordinalText, 1);
    }
    if (static_cache_available) {
      memcpy(static_framebuffer, framebuffer, kWidth * kHeight * sizeof(uint16_t));
      static_cache_hash = currentStaticHash;
      static_cache_valid = true;
    }
    includeRect(&dirty, 0, 0, kWidth, kHeight);
  }


  const bool slicedScene = static_framebuffer && scene_framebuffer && scene_build_framebuffer && scene_build_state;
  if (slicedScene) {
    const bool changedBand = stepAircraftScene(currentStaticHash, currentAircraftHash, now);
    if (changedBand) restoreRectFromCache(publication_rect, scene_framebuffer);
    restoreRectFromCache(dirty, scene_cache_valid ? scene_framebuffer : static_framebuffer);
  } else {
    // Low-memory fallback remains correct, even if its refresh rate is lower.
    if (cacheHit) memcpy(framebuffer, static_framebuffer, kWidth * kHeight * sizeof(uint16_t));
    includeRect(&dirty, 0, 0, kWidth, kHeight);
    drawAircraftLayer(0, min<uint16_t>(displayState().aircraftRendered, MICRO_RADAR_MAX_DISPLAY_AIRCRAFT));
  }

  const uint32_t sweepStartUs = micros();
  if (displayState().sweepLineEnabled) {
    drawSweepTrail(sweep_angle, sweep, displayState().sweepFadeWidthDeg ? displayState().sweepFadeWidthDeg : 24);
  }
  drawStatusOverlay();
  last_sweep_render_us = micros() - sweepStartUs;

  applyBacklightBrightness(displayState().brightness ? displayState().brightness : 255);
  const uint8_t previousOutputBrightness = output_brightness;
  setOutputBrightness(displayState().brightness ? displayState().brightness : 255);
  if (previousOutputBrightness != output_brightness) includeRect(&dirty, 0, 0, kWidth, kHeight);
  const uint32_t flushStartUs = micros();
  flushRect(dirty);
  if (slicedScene && publication_rect.valid) flushRect(publication_rect);
  last_flush_us = micros() - flushStartUs;
  previous_sweep_angle = sweep_angle;
  previous_sweep_valid = true;
  previous_dynamic_rect = DirtyRect{};
  includeDynamicRect(&previous_dynamic_rect, false);
  previous_dynamic_rect_valid = previous_dynamic_rect.valid;
}
}  // namespace

const char* microRadarSmokeRendererRevision() { return kRendererRevision; }
bool flightReliefLoaded() {return flight_atlas.relief!=nullptr;}
bool microRadarSmokeAtlasReady() { return flight_atlas.ready(); }
uint32_t microRadarSmokeGlobePreviewMicros() { return flight_globe_preview_us; }
uint32_t microRadarSmokeIdleFrames() { return flight_idle_frames; }
uint32_t microRadarSmokeIdleMicros() { return flight_idle_render_us; }

#ifndef MICRO_RADAR_NATIVE_RENDER
bool microRadarSmokeLoadAtlas() {
  if(flight_atlas.ready())return true;
  // Immutable PSRAM texture: no filesystem access or allocation during zoom.
  File atlasFile=LittleFS.open(micro_radar::flight::kAtlasPath,"r");
  const size_t atlasLength=atlasFile.size();
  if(atlasFile && micro_radar::flight::atlasSize(atlasLength)) {
    auto* bytes=static_cast<uint8_t*>(heap_caps_malloc(atlasLength,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    if(bytes && (atlasFile.read(bytes,atlasLength)!=atlasLength || !flight_atlas.open(bytes,atlasLength,[](){vTaskDelay(1);}))) {heap_caps_free(bytes);bytes=nullptr;}
    Serial.printf("Natural atlas: %s\n",flight_atlas.ready()?"loaded in PSRAM":"fallback");
  }
  atlasFile.close();
  if(flight_atlas.ready() && LittleFS.exists(micro_radar::flight::kReliefPath)) {
    File relief=LittleFS.open(micro_radar::flight::kReliefPath,"r");
    const size_t size=micro_radar::flight::kReliefBytes;
    if(relief && relief.size()==size) {
      auto* layer=static_cast<uint8_t*>(heap_caps_malloc(size,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
      if(layer && relief.read(layer,size)==size && micro_radar::flight::validRelief(layer,size,[](){vTaskDelay(1);}))
        flight_atlas.relief=layer+16;
      else heap_caps_free(layer);
    }
  }
  return flight_atlas.ready();
}

bool microRadarSmokeBegin() {
  if (panel && framebuffer) {
    Serial.println("Desktop Airspace display already initialized");
    return true;
  }
  Serial.println();
  Serial.println("Desktop Airspace display smoke test");
  Serial.printf("Renderer: %s\n", kRendererRevision);
  Serial.printf("Reset reason: %d\n", static_cast<int>(esp_reset_reason()));
  Serial.printf("PSRAM: %s, free=%u\n", psramFound() ? "yes" : "no", ESP.getFreePsram());

  framebuffer = static_cast<uint16_t*>(heap_caps_malloc(kWidth * kHeight * sizeof(uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (!framebuffer) {
    Serial.println("PSRAM framebuffer allocation failed, trying internal memory");
    framebuffer = static_cast<uint16_t*>(heap_caps_malloc(kWidth * kHeight * sizeof(uint16_t), MALLOC_CAP_8BIT));
  }
  if (!framebuffer) {
    Serial.println("Framebuffer allocation failed");
    return false;
  }
  static_framebuffer = static_cast<uint16_t*>(heap_caps_malloc(kWidth * kHeight * sizeof(uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  static_cache_available = static_framebuffer != nullptr;
  scene_framebuffer = static_cast<uint16_t*>(heap_caps_malloc(kWidth * kHeight * sizeof(uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  scene_build_framebuffer = static_cast<uint16_t*>(heap_caps_malloc(kWidth * kHeight * sizeof(uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  scene_build_state = static_cast<MicroRadarDisplayState*>(heap_caps_malloc(sizeof(MicroRadarDisplayState), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  Serial.printf("Aircraft scene cache: %s\n", scene_framebuffer && scene_build_framebuffer && scene_build_state ? "enabled" : "unavailable");
  static_cache_valid = false;
  Serial.printf("Static layer cache: %s\n", static_cache_available ? "enabled" : "unavailable");
  flush_stripe = static_cast<uint16_t*>(heap_caps_malloc(kWidth * 12 * sizeof(uint16_t), MALLOC_CAP_DMA | MALLOC_CAP_8BIT));
  if (!flush_stripe) flush_stripe = static_cast<uint16_t*>(heap_caps_malloc(kWidth * 12 * sizeof(uint16_t), MALLOC_CAP_8BIT));
  Serial.printf("Partial flush stripe: %s\n", flush_stripe ? "enabled" : "unavailable");

  dirty_framebuffer = static_cast<uint16_t*>(heap_caps_malloc(kDirtyBufferMaxPixels * sizeof(uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  Serial.printf("Packed dirty buffer: %s\n", dirty_framebuffer ? "enabled" : "unavailable");

  Serial.println("Initialize ST7701 command interface");
  initBacklight();
  init3WireSpi();
#ifdef BOARD_WAVESHARE_S3_TOUCH_LCD_28C
  // TCA9554 bits 0..3 drive LCD reset, touch reset, LCD CS and SD CS. GPIO42 is SD MISO.
  if (!Wire.begin(15, 7)) return false;
  pinMode(16, OUTPUT);
  digitalWrite(16, LOW);
  if (!writeExpander(1, 0x0c) || !writeExpander(3, 0x70)) return false;
  delay(10);
  if (!writeExpander(1, 0x0f)) return false;
  delay(200);
  pinMode(16, INPUT_PULLUP);
  if (!writeExpander(1, 0x0b)) return false;
  delay(10);
#endif
  initSt7701();
#ifdef BOARD_WAVESHARE_S3_TOUCH_LCD_28C
  if (!writeExpander(1, 0x0f)) return false;
  Serial.println("Waveshare 2.8C TCA9554 ready");
#endif

  Serial.println("Initialize RGB panel");
  if (!initRgbPanel()) {
    Serial.println("RGB panel init failed");
    return false;
  }

  Serial.println("Drawing Desktop Airspace smoke screen");
  drawFrame();
  return true;
}

bool microRadarSmokeFrameReady() {
  const uint32_t sequence = lcd_frame_sequence;
  if (sequence == 0) return true;
  if (sequence == consumed_lcd_frame) return false;
  consumed_lcd_frame = sequence;
  return true;
}

void microRadarSmokeTick() {
  if (panel && framebuffer) {
    const uint32_t now = millis();
    if (fps_window_ms == 0) fps_window_ms = now;
    if (last_sweep_ms == 0) last_sweep_ms = now;
    const uint32_t elapsed = now - last_sweep_ms;
    last_sweep_ms = now;
    const uint8_t seconds = displayState().sweepSecondsPerRotation < 1 ? 1 : displayState().sweepSecondsPerRotation > 10 ? 10 : displayState().sweepSecondsPerRotation;
    sweep_angle += 360.0f * static_cast<float>(elapsed) / (static_cast<float>(seconds) * 1000.0f);
    while (sweep_angle >= 360.0f) sweep_angle -= 360.0f;
    const uint32_t frameStartUs = micros();
    if (last_frame_start_us != 0) {
      const uint32_t gap = frameStartUs - last_frame_start_us;
      max_frame_gap_us = max(max_frame_gap_us, gap);
      if (gap > 35000) ++late_frames;
    }
    last_frame_start_us = frameStartUs;
    drawFrame();
    ++frame_counter;
    if (now - fps_window_ms >= 5000) {
      const uint32_t fpsWindow = now - fps_window_ms;
      measured_fps = static_cast<uint16_t>((frame_counter * 1000UL) / (fpsWindow == 0 ? 1UL : fpsWindow));
      Serial.printf("Render diag: fps=%u frame_us=%lu brightness=%u map_segments=%u map_points=%u aircraft=%u sweep_s=%u static_cache=%u hits=%lu misses=%lu partial=%lu full=%lu packed=%lu stripe=%lu scenes=%lu scene_us=%lu sweep_us=%lu flush_us=%lu max_gap_us=%lu late=%lu ui_us=%lu\n",
                    measured_fps, static_cast<unsigned long>(micros() - frameStartUs),
                    displayState().brightness ? displayState().brightness : 255,
                    static_cast<unsigned>(displayState().mapSegmentCount),
                    static_cast<unsigned>(displayState().mapPointCount),
                    static_cast<unsigned>(displayState().aircraftRendered),
                    static_cast<unsigned>(seconds),
                    static_cache_available ? 1U : 0U,
                    static_cast<unsigned long>(static_cache_hits),
                    static_cast<unsigned long>(static_cache_misses),
                    static_cast<unsigned long>(partial_flushes),
                    static_cast<unsigned long>(full_flushes),
                    static_cast<unsigned long>(packed_flushes),
                    static_cast<unsigned long>(stripe_flushes),
                    static_cast<unsigned long>(scene_redraws),
                    static_cast<unsigned long>(last_scene_render_us),
                    static_cast<unsigned long>(last_sweep_render_us),
                    static_cast<unsigned long>(last_flush_us),
                    static_cast<unsigned long>(max_frame_gap_us),
                    static_cast<unsigned long>(late_frames),
                    static_cast<unsigned long>(displayState().preparationUs));
      frame_counter = 0;
      max_frame_gap_us = 0;
      late_frames = 0;
      fps_window_ms = now;
    }
  }
}

void microRadarSmokeSetState(const MicroRadarDisplayState& state) {
  display_state = state;
}

#ifndef MICRO_RADAR_SMOKE_AS_LIBRARY
void setup() {
  Serial.begin(115200);
  delay(1500);
  microRadarSmokeBegin();
}

void loop() {
  microRadarSmokeTick();
  delay(120);
}
#endif

#endif  // MICRO_RADAR_NATIVE_RENDER
