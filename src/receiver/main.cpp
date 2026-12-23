/*
  Rui Santos & Sara Santos - Random Nerd Tutorials
  Complete project details at https://RandomNerdTutorials.com/esp-now-esp32-arduino-ide/  
  Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files.
  The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.
*/

#include <esp_now.h>
#include <WiFi.h>
#include <Adafruit_GFX.h>    // Core graphics library
#include <Adafruit_ST7789.h> // Hardware-specific library for ST7789
#include <SPI.h>
#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold18pt7b.h>

#if defined(ARDUINO_FEATHER_ESP32) // Feather Huzzah32
  #define TFT_CS        14
  #define TFT_RST       15
  #define TFT_DC        32

#elif defined(ESP8266)
  #define TFT_CS         4
  #define TFT_RST       16
  #define TFT_DC         5

#else
  // For the breakout board, you can use any 2 or 3 pins.
  #define TFT_CS        10
  #define TFT_RST        7 // Or set to -1 and connect to Arduino RESET pin
  #define TFT_DC         6
#endif

// For 1.14", 1.3", 1.54", 1.69", and 2.0" TFT with ST7789:
Adafruit_ST7789 tft = Adafruit_ST7789(TFT_CS, TFT_DC, TFT_RST);

const int SCREEN_W = 320;
const int SCREEN_H = 240;
const unsigned long ESP_NOW_TIMEOUT = 10000; // 10 seconds


// ESP-NOW packet structure
// Must match the sender's structure
typedef struct {
    float temperature;
    float humidity;
    float heatIndexC;
} SensorData;

struct WeatherData {
  float temperatureC;          // Air temperature in degrees Celsius
  float humidity;              // Relative humidity in percent (0-100)
  float heatIndexC;            // Heat index / "feels like" in degrees Celsius
  bool  connected;             // true = ESP-NOW link is up
  bool  valid;                 // true = we have at least one reading
  unsigned long lastUpdatedMs; // millis() timestamp of the last reading
};

// Stores the packet received from the sender
SensorData myData;
WeatherData weather;

// Callback function that will be executed when data is received
void OnDataRecv(const uint8_t *mac,
                const uint8_t *incomingData,
                int len) {

    if (len != sizeof(myData)) {
        Serial.println("Invalid packet size");
        return;
    }

    memcpy(&myData, incomingData, sizeof(myData));

    weather.temperatureC = myData.temperature;
    weather.humidity = myData.humidity;
    weather.heatIndexC = myData.heatIndexC;

    weather.connected = true;
    weather.valid = true;
    weather.lastUpdatedMs = millis();
}

// =========================================================================
//  FRONTEND: COLORS
// =========================================================================

uint16_t COL_CYAN;         // Light cyan for glossy panel tint
uint16_t COL_WHITE;        // Soft white for panel bodies
uint16_t COL_GREEN;        // Fresh grass green (status + hills)
uint16_t COL_GREEN_LIGHT;  // Sunny grass highlight
uint16_t COL_GREEN_DARK;   // Deep grass foreground
uint16_t COL_HILL_FAR;     // Hazy distant hills
uint16_t COL_DEEP_BLUE;    // Borders, shadows, dark-on-light details
uint16_t COL_NAVY;         // Dark navy text on light areas
uint16_t COL_YELLOW;       // Warm sunlight
uint16_t COL_ORANGE;       // Sun outline and rays
uint16_t COL_CORAL;        // Temperature accent
uint16_t COL_WATER;        // Clean water blue (droplet + pond)
uint16_t COL_OFFLINE;      // Coral-red status when link is down
uint16_t COL_OFFLINE_SHEEN;

const uint8_t SKY_TOP_RGB[3]    = { 40, 135, 232 };
const uint8_t SKY_BOTTOM_RGB[3] = { 126, 208, 250 };

void setupColors() {
  COL_CYAN          = tft.color565(188, 240, 252);
  COL_WHITE         = tft.color565(244, 252, 255);
  COL_GREEN         = tft.color565(92, 198, 86);
  COL_GREEN_LIGHT   = tft.color565(168, 234, 112);
  COL_GREEN_DARK    = tft.color565(44, 138, 58);
  COL_HILL_FAR      = tft.color565(98, 190, 120);
  COL_DEEP_BLUE     = tft.color565(16, 64, 132);
  COL_NAVY          = tft.color565(12, 38, 74);
  COL_YELLOW        = tft.color565(255, 212, 72);
  COL_ORANGE        = tft.color565(244, 146, 42);
  COL_CORAL         = tft.color565(238, 92, 48);
  COL_WATER         = tft.color565(64, 178, 246);
  COL_OFFLINE       = tft.color565(232, 88, 72);
  COL_OFFLINE_SHEEN = tft.color565(255, 168, 140);
}

// =========================================================================
//  FRONTEND: LAYOUT CONSTANTS (320x240 landscape)
// =========================================================================

// Main temperature panel
const int TEMP_X = 74;
const int TEMP_Y = 40;
const int TEMP_W = 172;
const int TEMP_H = 72;

// Two smaller panels (humidity on the left, feels like on the right)
const int SMALL_Y = 122;
const int SMALL_W = 128;
const int SMALL_H = 66;
const int HUM_X   = 26;
const int FEEL_X  = 166;

// Top-right ESP-NOW status badge
const int BADGE_X = 204;
const int BADGE_Y = 2;
const int BADGE_W = 104;
const int BADGE_H = 32;

// Glossy strip at the top of every panel (see drawPanel)
const int PANEL_SHEEN_INSET = 4;
const int PANEL_SHEEN_H     = 13;

// "Updated X seconds ago" line
const int UPDATED_CENTER_Y = 199;

// -------------------------------------------------------------------------
//  Small redraw regions for the dynamic values.
//  Each region is cleared and repainted on its own when its value changes;
//  nothing outside these rectangles is touched during normal operation.
// -------------------------------------------------------------------------

// Big temperature number: sits on plain white below the panel's sheen
const int TEMP_VALUE_X = 88;
const int TEMP_VALUE_Y = TEMP_Y + PANEL_SHEEN_INSET + PANEL_SHEEN_H; // 57
const int TEMP_VALUE_W = 144;
const int TEMP_VALUE_H = 32;

// Small panel values. Their top rows overlap the cyan sheen of the panel,
// so those rows are cleared with COL_CYAN and the rest with COL_WHITE.
const int SMALL_VALUE_Y = 135;
const int SMALL_VALUE_H = 22;
const int HUM_VALUE_X   = 76;
const int HUM_VALUE_W   = 64;
const int FEEL_VALUE_X  = 208;
const int FEEL_VALUE_W  = 78;

// "Updated ..." text: sits on the sky gradient, so it is cleared by
// repainting the same sky bands behind it (see fillSkyRect).
const int UPDATED_REGION_X = 36;
const int UPDATED_REGION_Y = 191;
const int UPDATED_REGION_W = 248;
const int UPDATED_REGION_H = 19;

// =========================================================================
//  FRONTEND: UI STATE (remembers what is currently on the screen)
// =========================================================================

struct WeatherUiState {
  char temperatureText[12]; // Text last drawn in the big temperature panel
  char humidityText[12];    // Text last drawn in the humidity panel
  char feelsLikeText[12];   // Text last drawn in the feels-like panel
  char updatedText[40];     // Text last drawn in the "Updated ..." line
  bool connected;           // Status last drawn in the ESP-NOW badge
  bool connectedDrawn;      // false until the badge has been drawn once
};

WeatherUiState uiState;

// Empty strings + connectedDrawn = false make the first updateWeatherUI()
// draw every dynamic value.
void resetUiState() {
  uiState.temperatureText[0] = '\0';
  uiState.humidityText[0]    = '\0';
  uiState.feelsLikeText[0]   = '\0';
  uiState.updatedText[0]     = '\0';
  uiState.connected          = false;
  uiState.connectedDrawn     = false;
}

// =========================================================================
//  FRONTEND: TEXT HELPERS
// =========================================================================

// Draw text centered on (cx, cy). Uses the Adafruit GFX "baseline" cursor
// adjusted with getTextBounds(), so centering works for any font.
void drawCenteredText(int cx, int cy, const char* text, const GFXfont* font,
                      uint16_t color, uint16_t shadowColor) {
  int16_t x1, y1;
  uint16_t w, h;
  tft.setFont(font);
  tft.setTextSize(1);
  tft.getTextBounds(text, 0, 0, &x1, &y1, &w, &h);

  int x = cx - w / 2 - x1;
  int y = cy - h / 2 - y1;

  if (shadowColor != color) {
    tft.setTextColor(shadowColor);
    tft.setCursor(x + 1, y + 1);
    tft.print(text);
  }
  tft.setTextColor(color);
  tft.setCursor(x, y);
  tft.print(text);
}

// Draw text with its left edge at leftX, vertically centered on cy.
void drawLeftText(int leftX, int cy, const char* text, const GFXfont* font,
                  uint16_t color, uint16_t shadowColor) {
  int16_t x1, y1;
  uint16_t w, h;
  tft.setFont(font);
  tft.setTextSize(1);
  tft.getTextBounds(text, 0, 0, &x1, &y1, &w, &h);

  int x = leftX - x1;
  int y = cy - h / 2 - y1;

  if (shadowColor != color) {
    tft.setTextColor(shadowColor);
    tft.setCursor(x + 1, y + 1);
    tft.print(text);
  }
  tft.setTextColor(color);
  tft.setCursor(x, y);
  tft.print(text);
}

// Draw tiny built-in 5x7 font text centered horizontally, top edge at topY.
void drawSmallCenteredText(int cx, int topY, const char* text,
                           uint16_t color, uint16_t shadowColor) {
  tft.setFont(); // no argument = classic 5x7 font
  tft.setTextSize(1);

  int w = strlen(text) * 6 - 1;
  int x = cx - w / 2;

  if (shadowColor != color) {
    tft.setTextColor(shadowColor);
    tft.setCursor(x + 1, topY + 1);
    tft.print(text);
  }
  tft.setTextColor(color);
  tft.setCursor(x, topY);
  tft.print(text);
}

// Draw a temperature number followed by a drawn degree ring and "C".
// The GFX fonts only include ASCII, so the degree symbol is drawn by hand.
// numText is just the number, e.g. "24.3".
void drawTemperatureValue(int cx, int baselineY, const char* numText,
                          const GFXfont* valueFont, int degreeRadius,
                          uint16_t color) {
  tft.setFont(valueFont);
  tft.setTextSize(1);

  int16_t nx1, ny1, cx1, cy1;
  uint16_t nw, nh, cw, ch;
  tft.getTextBounds(numText, 0, 0, &nx1, &ny1, &nw, &nh);
  tft.getTextBounds("C", 0, 0, &cx1, &cy1, &cw, &ch);

  int ringW = degreeRadius * 2 + 2;
  int gap = 2;
  int totalW = nw + gap + ringW + gap + cw;
  int startX = cx - totalW / 2;

  // Number
  tft.setTextColor(color);
  tft.setCursor(startX - nx1, baselineY);
  tft.print(numText);

  // Degree ring, aligned with the top of the digits
  int ringCx = startX + nw + gap + ringW / 2;
  int ringCy = baselineY + ny1 + degreeRadius + 1;
  tft.drawCircle(ringCx, ringCy, degreeRadius, color);
  tft.drawCircle(ringCx, ringCy, degreeRadius - 1, color);

  // Unit letter
  tft.setCursor(startX + nw + gap + ringW + gap - cx1, baselineY);
  tft.print("C");
}

// =========================================================================
//  FRONTEND: SHAPES AND ICONS
// =========================================================================

// Glossy rounded panel with deep blue shadow, cyan sheen and deep blue border
void drawPanel(int x, int y, int w, int h, int r) {
  tft.fillRoundRect(x + 3, y + 3, w, h, r, COL_DEEP_BLUE); // drop shadow
  tft.fillRoundRect(x, y, w, h, r, COL_WHITE);             // soft white body

  // Glossy top tint + shine streak
  tft.fillRoundRect(x + PANEL_SHEEN_INSET, y + PANEL_SHEEN_INSET,
                    w - PANEL_SHEEN_INSET * 2, PANEL_SHEEN_H, 7, COL_CYAN);
  tft.fillRoundRect(x + 12, y + 6, w - 24, 4, 2, COL_WHITE);

  tft.drawRoundRect(x, y, w, h, r, COL_DEEP_BLUE);
  tft.drawRoundRect(x + 1, y + 1, w - 2, h - 2, r - 1, COL_DEEP_BLUE);
}

// Sun icon: yellow disc, orange outline and 8 short rays
void drawSun(int cx, int cy, int r, int rayLen) {
  for (int i = 0; i < 8; i++) {
    float angle = i * PI / 4.0f;
    int x1 = cx + (int)(cos(angle) * (r + 3));
    int y1 = cy + (int)(sin(angle) * (r + 3));
    int x2 = cx + (int)(cos(angle) * (r + 3 + rayLen));
    int y2 = cy + (int)(sin(angle) * (r + 3 + rayLen));
    tft.drawLine(x1, y1, x2, y2, COL_ORANGE);
  }
  tft.fillCircle(cx, cy, r, COL_YELLOW);
  tft.drawCircle(cx, cy, r, COL_ORANGE);
  tft.fillCircle(cx - r / 3, cy - r / 3, max(1, r / 4), COL_WHITE);
}

// Water droplet icon: triangle tip + circle body, deep blue outline, highlight
void drawDroplet(int cx, int cy, int r) {
  // Outline
  tft.fillTriangle(cx, cy - (int)(r * 1.7f),
                   cx - r, cy - (int)(r * 0.2f),
                   cx + r, cy - (int)(r * 0.2f), COL_DEEP_BLUE);
  tft.fillCircle(cx, cy + (int)(r * 0.25f), (int)(r * 1.1f), COL_DEEP_BLUE);

  // Water inside
  tft.fillTriangle(cx, cy - (int)(r * 1.4f),
                   cx - (int)(r * 0.8f), cy - (int)(r * 0.2f),
                   cx + (int)(r * 0.8f), cy - (int)(r * 0.2f), COL_WATER);
  tft.fillCircle(cx, cy + (int)(r * 0.25f), (int)(r * 0.9f), COL_WATER);

  // Shine
  tft.fillCircle(cx - (int)(r * 0.35f), cy + (int)(r * 0.05f),
                 max(1, (int)(r * 0.25f)), COL_WHITE);
}

// Small flower for the grass footer
void drawFlower(int x, int y) {
  tft.fillCircle(x - 2, y, 2, COL_WHITE);
  tft.fillCircle(x + 2, y, 2, COL_WHITE);
  tft.fillCircle(x, y - 2, 2, COL_WHITE);
  tft.fillCircle(x, y + 2, 2, COL_WHITE);
  tft.fillCircle(x, y, 2, COL_YELLOW);
}

// Three blades of grass
void drawGrassTuft(int x, int y) {
  tft.drawLine(x, y, x - 2, y - 5, COL_GREEN_LIGHT);
  tft.drawLine(x, y, x + 1, y - 6, COL_GREEN_LIGHT);
  tft.drawLine(x, y, x + 3, y - 4, COL_GREEN);
}

// =========================================================================
//  FRONTEND: SKY BACKGROUND HELPERS
// =========================================================================

const int SKY_BANDS  = 12;
const int SKY_BAND_H = SCREEN_H / SKY_BANDS; // 20 px per band

// Color of one horizontal band of the sky gradient
uint16_t skyBandColor(int band) {
  float f = (float)band / (SKY_BANDS - 1);
  uint8_t r = SKY_TOP_RGB[0] + (SKY_BOTTOM_RGB[0] - SKY_TOP_RGB[0]) * f;
  uint8_t g = SKY_TOP_RGB[1] + (SKY_BOTTOM_RGB[1] - SKY_TOP_RGB[1]) * f;
  uint8_t b = SKY_TOP_RGB[2] + (SKY_BOTTOM_RGB[2] - SKY_TOP_RGB[2]) * f;
  return tft.color565(r, g, b);
}

// Repaint a rectangle with the exact same gradient used by drawBackground().
// Used so a sky area can be cleared without touching neighbouring pixels.
void fillSkyRect(int x, int y, int w, int h) {
  int row = y;
  int yEnd = y + h;

  while (row < yEnd) {
    int band = row / SKY_BAND_H;
    if (band >= SKY_BANDS) band = SKY_BANDS - 1;

    int bandEnd = (band + 1) * SKY_BAND_H;
    int segEnd = min(yEnd, bandEnd);

    tft.fillRect(x, row, w, segEnd - row, skyBandColor(band));
    row = segEnd;
  }
}

// =========================================================================
//  FRONTEND: STATIC UI (drawn once in setup, never again)
// =========================================================================

// Clear sky blue gradient made of 12 horizontal bands
void drawBackground() {
  for (int band = 0; band < SKY_BANDS; band++) {
    tft.fillRect(0, band * SKY_BAND_H, SCREEN_W, SKY_BAND_H, skyBandColor(band));
  }
}

void drawHeaderStatic() {
  drawSun(19, 18, 6, 3);
  drawLeftText(36, 18, "WEATHER", &FreeSansBold12pt7b, COL_WHITE, COL_DEEP_BLUE);
}

void drawTemperaturePanelStatic() {
  drawPanel(TEMP_X, TEMP_Y, TEMP_W, TEMP_H, 14);
  drawCenteredText(TEMP_X + TEMP_W / 2, TEMP_Y + 60, "TEMPERATURE",
                   &FreeSansBold9pt7b, COL_DEEP_BLUE, COL_DEEP_BLUE);
}

void drawHumidityPanelStatic() {
  drawPanel(HUM_X, SMALL_Y, SMALL_W, SMALL_H, 14);
  drawDroplet(HUM_X + 26, SMALL_Y + 23, 9);
  drawCenteredText(HUM_X + SMALL_W / 2, SMALL_Y + 51, "HUMIDITY",
                   &FreeSansBold9pt7b, COL_DEEP_BLUE, COL_DEEP_BLUE);
}

void drawFeelsLikePanelStatic() {
  drawPanel(FEEL_X, SMALL_Y, SMALL_W, SMALL_H, 14);
  drawSun(FEEL_X + 26, SMALL_Y + 23, 7, 3);
  drawCenteredText(FEEL_X + SMALL_W / 2, SMALL_Y + 51, "FEELS LIKE",
                   &FreeSansBold9pt7b, COL_DEEP_BLUE, COL_DEEP_BLUE);
}

// Green hills, small pond, grass tufts and flowers along the bottom edge
void drawFooter() {
  // Distant hazy hills
  tft.fillCircle(-8, 274, 58, COL_HILL_FAR);
  tft.fillCircle(112, 284, 64, COL_HILL_FAR);
  tft.fillCircle(236, 276, 60, COL_HILL_FAR);

  // Closer fresh-green hills
  tft.fillCircle(40, 286, 60, COL_GREEN);
  tft.fillCircle(196, 292, 64, COL_GREEN);
  tft.fillCircle(310, 286, 58, COL_GREEN);

  // Foreground grass strip
  tft.fillRect(0, 231, SCREEN_W, SCREEN_H - 231, COL_GREEN_DARK);

  // Clean water pond with highlights
  tft.fillRoundRect(136, 233, 52, 6, 3, COL_DEEP_BLUE);
  tft.fillRoundRect(138, 234, 48, 4, 2, COL_WATER);
  tft.fillRect(143, 235, 16, 1, COL_WHITE);
  tft.fillRect(170, 236, 8, 1, COL_CYAN);

  // Grass blades
  drawGrassTuft(22, 231);
  drawGrassTuft(100, 231);
  drawGrassTuft(210, 231);
  drawGrassTuft(288, 231);

  // Little flowers on the hills
  drawFlower(52, 223);
  drawFlower(228, 214);
}

// Draw every static (never-changing) element once
void drawStaticUI() {
  drawBackground();
  drawHeaderStatic();
  drawTemperaturePanelStatic();
  drawHumidityPanelStatic();
  drawFeelsLikePanelStatic();
  drawFooter();
}

// =========================================================================
//  FRONTEND: DYNAMIC VALUE REDRAWS (each touches only its own small region)
// =========================================================================

// ESP-NOW badge: only redrawn when `connected` changes (or on first paint).
// The badge itself is the small region that contains the status.
void drawStatusBadge(int x, int y, int w, int h, bool connected) {
  uint16_t base  = connected ? COL_GREEN : COL_OFFLINE;
  uint16_t sheen = connected ? COL_GREEN_LIGHT : COL_OFFLINE_SHEEN;
  int r = h / 2;

  tft.fillRoundRect(x + 3, y + 3, w, h, r, COL_DEEP_BLUE); // drop shadow
  tft.fillRoundRect(x, y, w, h, r, base);
  tft.fillRoundRect(x + 14, y + 4, w - 28, 2, 1, sheen);   // glossy glint
  tft.drawRoundRect(x, y, w, h, r, COL_DEEP_BLUE);
  tft.drawRoundRect(x + 1, y + 1, w - 2, h - 2, r - 1, COL_DEEP_BLUE);

  // Tiny label so it is clear what the badge is reporting
  drawSmallCenteredText(x + w / 2, y + 8, "ESP-NOW", COL_WHITE, COL_DEEP_BLUE);

  // Status dot + word
  int dotX = x + 11;
  int rowY = y + 23;
  tft.fillCircle(dotX, rowY, 4, COL_DEEP_BLUE);
  tft.fillCircle(dotX, rowY, 3, COL_WHITE);

  drawCenteredText(x + 58, rowY, connected ? "ONLINE" : "OFFLINE",
                   &FreeSansBold9pt7b, COL_WHITE, COL_DEEP_BLUE);
}

// Clear the big temperature number area and redraw just the number + unit
void redrawTemperatureValue(const char* numText) {
  tft.fillRect(TEMP_VALUE_X, TEMP_VALUE_Y, TEMP_VALUE_W, TEMP_VALUE_H, COL_WHITE);
  drawTemperatureValue(TEMP_X + TEMP_W / 2, TEMP_Y + 44, numText,
                       &FreeSansBold18pt7b, 4, COL_CORAL);
}

// Clear the background behind a small-panel value. The upper rows of the
// value area sit on the panel's cyan sheen, so those rows are restored with
// COL_CYAN; the remaining rows are plain white.
void clearSmallValueArea(int x, int w) {
  int sheenEndY = SMALL_Y + PANEL_SHEEN_INSET + PANEL_SHEEN_H; // 139
  int sheenRows = sheenEndY - SMALL_VALUE_Y;                   // 4 rows
  if (sheenRows > 0) {
    tft.fillRect(x, SMALL_VALUE_Y, w, sheenRows, COL_CYAN);
  }
  tft.fillRect(x, SMALL_VALUE_Y + sheenRows, w, SMALL_VALUE_H - sheenRows, COL_WHITE);
}

void redrawHumidityValue(const char* valueText) {
  clearSmallValueArea(HUM_VALUE_X, HUM_VALUE_W);
  drawCenteredText(HUM_X + 82, SMALL_Y + 23, valueText,
                   &FreeSansBold12pt7b, COL_NAVY, COL_NAVY);
}

void redrawFeelsLikeValue(const char* numText) {
  clearSmallValueArea(FEEL_VALUE_X, FEEL_VALUE_W);
  drawTemperatureValue(FEEL_X + 82, SMALL_Y + 31, numText,
                       &FreeSansBold12pt7b, 3, COL_NAVY);
}

// Clear the "Updated ..." line by repainting the sky gradient behind it,
// then draw the new text
void redrawUpdatedText(const char* text) {
  fillSkyRect(UPDATED_REGION_X, UPDATED_REGION_Y, UPDATED_REGION_W, UPDATED_REGION_H);
  drawCenteredText(SCREEN_W / 2, UPDATED_CENTER_Y, text, &FreeSans9pt7b,
                   COL_WHITE, COL_DEEP_BLUE);
}

// Build the "Updated X seconds ago" line from the timestamp in WeatherData
void buildUpdatedText(const WeatherData& data, char* text, size_t textSize) {
  if (!data.valid) {
    snprintf(text, textSize, "Waiting for sensor data...");
    return;
  }

  unsigned long seconds = (millis() - data.lastUpdatedMs) / 1000;
  if (seconds == 0) {
    snprintf(text, textSize, "Updated just now");
  } else if (seconds == 1) {
    snprintf(text, textSize, "Updated 1 second ago");
  } else {
    snprintf(text, textSize, "Updated %lu seconds ago", seconds);
  }
}

// =========================================================================
//  FRONTEND: SMART UPDATE (redraws only what actually changed)
// =========================================================================

// Call as often as you like (e.g. every loop pass, or right after your
// ESP-NOW callback stored new values in `weather`). It compares the text
// that would be shown against what is already on screen and only refreshes
// the affected region(s), so unchanged fields cause zero TFT traffic.
void updateWeatherUI(const WeatherData& data) {
  // ---- Temperature ----
  char tempText[12];
  if (data.valid) {
    snprintf(tempText, sizeof(tempText), "%.1f", data.temperatureC);
  } else {
    strcpy(tempText, "--.-");
  }
  if (strcmp(tempText, uiState.temperatureText) != 0) {
    strcpy(uiState.temperatureText, tempText);
    redrawTemperatureValue(tempText);
  }

  // ---- Humidity ----
  char humidityText[12];
  if (data.valid) {
    snprintf(humidityText, sizeof(humidityText), "%.0f%%", data.humidity);
  } else {
    strcpy(humidityText, "--%");
  }
  if (strcmp(humidityText, uiState.humidityText) != 0) {
    strcpy(uiState.humidityText, humidityText);
    redrawHumidityValue(humidityText);
  }

  // ---- Feels like ----
  char feelsText[12];
  if (data.valid) {
    snprintf(feelsText, sizeof(feelsText), "%.1f", data.heatIndexC);
  } else {
    strcpy(feelsText, "--.-");
  }
  if (strcmp(feelsText, uiState.feelsLikeText) != 0) {
    strcpy(uiState.feelsLikeText, feelsText);
    redrawFeelsLikeValue(feelsText);
  }

  // ---- ESP-NOW connection status ----
  if (!uiState.connectedDrawn || uiState.connected != data.connected) {
    uiState.connectedDrawn = true;
    uiState.connected = data.connected;
    drawStatusBadge(BADGE_X, BADGE_Y, BADGE_W, BADGE_H, data.connected);
  }

  // ---- Last updated line (text changes once per second) ----
  char updatedText[40];
  buildUpdatedText(data, updatedText, sizeof(updatedText));
  if (strcmp(updatedText, uiState.updatedText) != 0) {
    strcpy(uiState.updatedText, updatedText);
    redrawUpdatedText(updatedText);
  }
}
 
// =========================================================================
//  ARDUINO SETUP AND LOOP
// =========================================================================

void setup() {
  Serial.begin(115200);
  Serial.println(F("Weather Tracker UI"));

    // Set device as a Wi-Fi Station
  WiFi.mode(WIFI_STA);

  // Init ESP-NOW
  if (esp_now_init() != ESP_OK) {
    Serial.println("Error initializing ESP-NOW");
    return;
  }
  
  // Once ESPNow is successfully Init, we will register for recv CB to
  // get recv packer info
  esp_now_register_recv_cb(esp_now_recv_cb_t(OnDataRecv));

  // Init 2.0" 320x240 ST7789
  tft.init(240, 320);
  tft.setRotation(1); // Landscape: 320x240
  // tft.setSPISpeed(40000000); // Optional: uncomment for faster SPI if wiring is short
  tft.setTextWrap(false);

  setupColors();
  randomSeed(millis());

  // Draw all static UI elements once
  drawStaticUI();

  // No sensor data has arrived yet
  weather.valid = false;
  weather.connected = false;
  weather.lastUpdatedMs = 0;

  // Initialize UI state and draw initial placeholders
  resetUiState();
  updateWeatherUI(weather);
}

void loop() {
    // ESP-NOW updates `weather` automatically through OnDataRecv().
    // The UI checks for changes and only redraws what is necessary.

    if (weather.valid &&
      millis() - weather.lastUpdatedMs > ESP_NOW_TIMEOUT) {

        weather.connected = false;
    }
    updateWeatherUI(weather);

    delay(20);
}