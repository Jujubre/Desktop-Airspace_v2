#pragma once
#include "Arduino.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
using std::min;
using std::max;
#define PROGMEM
using esp_lcd_panel_handle_t = void*;
inline uint32_t micros() { return fakeNow * 1000; }
void esp_lcd_panel_draw_bitmap(esp_lcd_panel_handle_t, int, int, int, int, const void*);
