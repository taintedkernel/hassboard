#ifndef DISPLAY_H
#define DISPLAY_H

#include <graphics.h>
#include <string.h>

#include "font.h"
#include "smartgirder.h"


#define DISPLAY_WIDTH               128 + 2
#define DISPLAY_HEIGHT              64 + 2

#define CONFIG_MULTI_PANEL_COUNT    4

#define SIM_PIXEL_SIZE          8
#define SIM_GRID_WIDTH          0
#define SIM_PIXEL_TOTAL         (SIM_PIXEL_SIZE + SIM_GRID_WIDTH)
#define SIM_DISPLAY_WIDTH       ((DISPLAY_WIDTH) * SIM_PIXEL_TOTAL)
#define SIM_DISPLAY_HEIGHT      ((DISPLAY_HEIGHT) * SIM_PIXEL_TOTAL)


#ifndef _SIMULATE
bool setupDisplay(uint8_t configNum);
#else
class Matrix;
bool setupSimulatedDisplay(Matrix *sMatrix);
#endif
void shutdownDisplay();
void setBrightness(uint8_t brightness);
void drawRect(uint16_t, uint16_t, uint16_t, uint16_t, Color);
void drawIcon(int, int, int, int, const uint8_t *);
void displayClock(bool = false);

#endif