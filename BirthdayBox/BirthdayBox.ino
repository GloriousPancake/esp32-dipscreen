/*
  Birthday Box  —  ESP32 + GME12864 OLED + 4-way DIP switch
  ----------------------------------------------------------
  No Wi-Fi needed. The 4 DIP switches pick one of 16 combinations:
  all OFF = display off, the other 15 = animated screens.

  Switch 1 = 1, switch 2 = 2, switch 3 = 4, switch 4 = 8  (add them up)

   1 Happy Birthday        6 Spirograph art        11 Compliments
   2 Birthday cake         7 Doctor's notes        12 Birthday letter
   3 Heartbeat             8 Fireworks             13 Prescription
   4 Future doctor         9 Patient monitor       14 Painting a heart
   5 Artist's brush       10 Starry night          15 Secret message

  Wiring:  OLED  VCC->3V3  GND->GND  SCL->GPIO22  SDA->GPIO21
           DIP   1->GPIO32  2->GPIO33  3->GPIO25  4->GPIO26, other side->GND

  Personalise names and messages in config.h
*/

#include <U8g2lib.h>
#include <Wire.h>
#include <math.h>
#include "config.h"

#ifdef OLED_SH1106
U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);
#else
U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);
#endif

#define COUNT(a) (int)(sizeof(a) / sizeof(a[0]))

const uint8_t DIP_PINS[4] = {DIP1_PIN, DIP2_PIN, DIP3_PIN, DIP4_PIN};

uint8_t screen = 255;            // current screen (255 = not set yet)
uint8_t lastRaw = 0;
unsigned long rawChangedAt = 0;
unsigned long screenStart = 0;

// Letter, wrapped into lines at startup
char letterLines[60][24];
int  letterCount = 0;

// Heart shape for screen 14 (left/right edge of each row)
int8_t heartRowMin[64], heartRowMax[64];

// =====================================================================
//  Small helpers
// =====================================================================
static inline int imin(int a, int b) { return a < b ? a : b; }
static inline int imax(int a, int b) { return a > b ? a : b; }

uint32_t rnd(uint32_t x) {               // repeatable pseudo-random numbers
  x = x * 2654435761u + 0x9E3779B9u;
  x ^= x >> 15; x *= 2246822519u; x ^= x >> 13;
  return x;
}

int  centerX(const char* s)              { return (128 - u8g2.getStrWidth(s)) / 2; }
void drawCentered(int y, const char* s)  { u8g2.drawStr(centerX(s), y, s); }

// Text with a black outline, so it stays readable on top of animations
void drawOutlined(int x, int y, const char* s) {
  u8g2.setDrawColor(0);
  for (int dx = -1; dx <= 1; dx++)
    for (int dy = -1; dy <= 1; dy++)
      if (dx || dy) u8g2.drawStr(x + dx, y + dy, s);
  u8g2.setDrawColor(1);
  u8g2.drawStr(x, y, s);
}
void drawCenteredOutlined(int y, const char* s) { drawOutlined(centerX(s), y, s); }

// Filled heart: cy = middle of the two top bumps, width 4r, height ~3r
void heart(int cx, int cy, int r) {
  if (cy - r < 0) return;
  u8g2.drawDisc(cx - r, cy, r);
  u8g2.drawDisc(cx + r, cy, r);
  u8g2.drawTriangle(cx - 2 * r, cy + 1, cx + 2 * r, cy + 1, cx, cy + 2 * r + 1);
}

// 7x6 pixel heart, top-left corner at (x, y)
void tinyHeart(int x, int y) {
  if (x < 0 || y < 0 || x > 121 || y > 58) return;
  u8g2.drawHLine(x + 1, y, 2); u8g2.drawHLine(x + 4, y, 2);
  u8g2.drawHLine(x, y + 1, 7);
  u8g2.drawHLine(x, y + 2, 7);
  u8g2.drawHLine(x + 1, y + 3, 5);
  u8g2.drawHLine(x + 2, y + 4, 3);
  u8g2.drawPixel(x + 3, y + 5);
}

void twinkle(int x, int y, int s) {
  u8g2.drawHLine(x - s, y, 2 * s + 1);
  u8g2.drawVLine(x, y - s, 2 * s + 1);
}

// Split "a\nb\nc" into lines
int splitLines(const char* s, char out[][32], int maxN) {
  int n = 0, len = 0;
  out[0][0] = 0;
  for (; *s && n < maxN; s++) {
    if (*s == '\n') {
      out[n][len] = 0; n++; len = 0;
      if (n < maxN) out[n][0] = 0;
    } else if (len < 31) {
      out[n][len++] = *s;
    }
  }
  if (n < maxN) { out[n][len] = 0; n++; }
  return n;
}

// Word-wrap the letter into lines of at most maxChars characters
void wrapLetter(const char* p, int maxChars) {
  char line[32]; int len = 0; line[0] = 0;
  auto flush = [&]() {
    if (letterCount < COUNT(letterLines)) {
      strncpy(letterLines[letterCount], line, sizeof(letterLines[0]) - 1);
      letterLines[letterCount][sizeof(letterLines[0]) - 1] = 0;
      letterCount++;
    }
    len = 0; line[0] = 0;
  };
  while (true) {
    if (*p == 0)    { if (len) flush(); break; }
    if (*p == '\n') { flush(); p++; continue; }
    if (*p == ' ')  { p++; continue; }
    const char* w = p; int wl = 0;
    while (w[wl] && w[wl] != ' ' && w[wl] != '\n' && wl < maxChars) wl++;
    if ((len ? len + 1 + wl : wl) > maxChars) flush();
    if (len) line[len++] = ' ';
    memcpy(line + len, w, wl); len += wl; line[len] = 0;
    p = w + wl;
  }
}

// ECG waveform: p = 0..1 through one beat, returns vertical offset (negative = up)
float ecg(float p) {
  if (p < 0.10f) return 0;
  if (p < 0.20f) return -2.5f * sinf(PI * (p - 0.10f) / 0.10f);    // P wave
  if (p < 0.24f) return 0;
  if (p < 0.26f) return 3.0f * (p - 0.24f) / 0.02f;                 // Q
  if (p < 0.29f) return 3.0f - 21.0f * (p - 0.26f) / 0.03f;         // R (up)
  if (p < 0.32f) return -18.0f + 24.0f * (p - 0.29f) / 0.03f;       // R (down) to S
  if (p < 0.35f) return 6.0f - 6.0f * (p - 0.32f) / 0.03f;          // back to baseline
  if (p < 0.45f) return 0;
  if (p < 0.62f) return -5.0f * sinf(PI * (p - 0.45f) / 0.17f);     // T wave
  return 0;
}
float beatPhase(long tm, long beat) {
  long m = tm % beat;
  if (m < 0) m += beat;
  return (float)m / beat;
}

// Parametric heart curve used by screen 14
void heartPoint(float th, int& x, int& y) {
  float s = sinf(th);
  float hx = 16 * s * s * s;
  float hy = 13 * cosf(th) - 5 * cosf(2 * th) - 2 * cosf(3 * th) - cosf(4 * th);
  x = 64 + (int)lroundf(hx * 1.5f);
  y = 27 - (int)lroundf(hy * 1.5f);
}

void drawBrush(int x, int y) {               // paint brush, tip at (x, y)
  u8g2.drawTriangle(x, y, x + 6, y - 3, x + 6, y + 3);
  u8g2.drawFrame(x + 6, y - 2, 4, 5);
  u8g2.drawLine(x + 9, y - 1, x + 24, y - 14);
  u8g2.drawLine(x + 9, y, x + 25, y - 13);
}

// =====================================================================
//  Screens
// =====================================================================

// 1 — Happy Birthday with floating hearts and sparkles
void scrBirthday(unsigned long t) {
  float s = t / 1000.0f;
  for (int i = 0; i < 12; i++) {
    uint32_t r = rnd(i + 1);
    float speed = 10 + r % 14;
    int y = 74 - (int)fmodf(s * speed + (r >> 8) % 84, 84.0f);
    int x = 6 + (r >> 16) % 116 + (int)(3 * sinf(s * 2 + i));
    if (i % 3 == 0) heart(x, y, 2);
    else            tinyHeart(x - 3, y);
  }
  for (int i = 0; i < 5; i++) {
    uint32_t r = rnd(100 + i + (t / 400) * 7);
    if (((t / 200) + i) % 3 == 0) twinkle(r % 128, 20 + (r >> 8) % 30, 2);
  }

  u8g2.setFont(u8g2_font_helvB10_tr);
  drawCenteredOutlined(15, "Happy Birthday");

  // Name types itself in, letter by letter
  char buf[24];
  int n = imin(strlen(NAME), t / 180);
  n = imin(n, (int)sizeof(buf) - 1);
  strncpy(buf, NAME, n); buf[n] = 0;
  u8g2.setFont(u8g2_font_ncenB18_tr);
  if (u8g2.getStrWidth(NAME) > 124) u8g2.setFont(u8g2_font_helvB12_tr);
  drawOutlined(centerX(NAME), 42, buf);

  if (t > strlen(NAME) * 180 + 300) {
    u8g2.setFont(u8g2_font_5x8_tr);
    drawCenteredOutlined(60, "~ have the best day ~");
  }
}

// 2 — Birthday cake; candles flicker, then get blown out
void flame(int x, int baseY, int h) {
  u8g2.drawDisc(x, baseY - 2, 2);
  u8g2.drawTriangle(x - 2, baseY - 2, x + 2, baseY - 2, x, baseY - 2 - h);
}
void scrCake(unsigned long t) {
  unsigned long c = t % 7000;
  bool lit = c < 5000;
  char buf[40];

  u8g2.setFont(u8g2_font_5x8_tr);
  if (lit) {
    snprintf(buf, sizeof(buf), "Make a wish, %s!", NAME);
    drawCentered(8, buf);
  } else {
    drawCentered(8, "Wish granted!");
    int x = centerX("Wish granted!");
    tinyHeart(x - 10, 1);
    tinyHeart(x + u8g2.getStrWidth("Wish granted!") + 3, 1);
  }

  const int cx[3] = {52, 64, 76};
  for (int i = 0; i < 3; i++) {
    u8g2.drawFrame(cx[i] - 1, 22, 3, 11);
    if (lit) {
      flame(cx[i], 21, 3 + rnd(t / 90 + i * 17) % 3);
    } else {
      int sm = c - 5000;
      for (int j = 0; j < 4; j++) {
        int yy = 20 - sm / 60 - j * 5;
        int xx = cx[i] + (int)(2 * sinf(sm / 150.0f + j + i));
        if (yy > 10 && yy < 21) u8g2.drawPixel(xx, yy);
      }
    }
  }

  u8g2.drawFrame(44, 33, 41, 12);                                  // top tier
  for (int x = 44; x <= 84; x++) u8g2.drawVLine(x, 33, 3 + ((x / 3) % 2));
  u8g2.drawFrame(32, 45, 65, 15);                                  // bottom tier
  for (int x = 32; x <= 96; x++) u8g2.drawVLine(x, 45, 3 + ((x / 4) % 2));
  tinyHeart(40, 51); tinyHeart(61, 51); tinyHeart(82, 51);
  u8g2.drawHLine(26, 60, 77);                                      // plate
  u8g2.drawHLine(30, 61, 69);
}

// 3 — Beating heart with a live ECG line ("Stay healthy, Doc!")
void scrHeartbeat(unsigned long t) {
  const long BEAT = 800;
  float ph = beatPhase(t, BEAT);
  int r = 7;
  if (ph > 0.27f && ph < 0.40f) r = 9;
  else if (ph >= 0.40f && ph < 0.50f) r = 8;
  heart(30, 18, r);

  u8g2.setFont(u8g2_font_helvB10_tr);
  u8g2.drawStr(62, 14, "Stay");
  u8g2.drawStr(62, 28, "healthy,");
  u8g2.drawStr(62, 42, "Doc!");

  int prevY = 0;
  for (int x = 0; x < 128; x++) {
    long tm = (long)t - (127 - x) * 8;
    int y = 55 + (int)(ecg(beatPhase(tm, BEAT)) * 0.5f);
    if (x > 0) u8g2.drawLine(x - 1, prevY, x, y);
    prevY = y;
  }
}

// 4 — Future doctor: stethoscope + "MBBS loading..."
void scrDoctor(unsigned long t) {
  // stethoscope
  u8g2.drawDisc(6, 4, 1);  u8g2.drawDisc(22, 4, 1);
  u8g2.drawLine(6, 4, 8, 16);    u8g2.drawLine(22, 4, 20, 16);
  u8g2.drawLine(8, 16, 14, 24);  u8g2.drawLine(20, 16, 14, 24);
  u8g2.drawLine(14, 24, 14, 30); u8g2.drawLine(14, 30, 10, 38);
  u8g2.drawLine(10, 38, 12, 44);
  u8g2.drawDisc(15, 50, 6);
  u8g2.setDrawColor(0); u8g2.drawDisc(15, 50, 4); u8g2.setDrawColor(1);
  u8g2.drawDisc(15, 50, 2);

  char buf[32];
  snprintf(buf, sizeof(buf), "Dr. %s", NAME);
  u8g2.setFont(u8g2_font_helvB10_tr);
  if (u8g2.getStrWidth(buf) > 94) u8g2.setFont(u8g2_font_6x10_tr);
  u8g2.drawStr(34, 13, buf);

  u8g2.setFont(u8g2_font_6x10_tr);
  u8g2.drawStr(34, 28, "MBBS loading...");
  int pct = imin(99, (t % 9000) / 35);
  u8g2.drawFrame(34, 31, 92, 10);
  u8g2.drawBox(36, 33, pct * 88 / 100, 6);

  if (pct < 99) snprintf(buf, sizeof(buf), "%d%%", pct);
  else          snprintf(buf, sizeof(buf), "99%% - so close!");
  u8g2.drawStr(34 + (92 - u8g2.getStrWidth(buf)) / 2, 52, buf);

  const char* tags[] = {"Future life saver", "Powered by coffee", "So proud of you"};
  u8g2.setFont(u8g2_font_5x8_tr);
  const char* tag = tags[(t / 2500) % 3];
  u8g2.drawStr(34 + (92 - u8g2.getStrWidth(tag)) / 2, 63, tag);
}

// 5 — Artist: a brush paints a rainbow-like stroke
void scrArtist(unsigned long t) {
  char buf[40];
  snprintf(buf, sizeof(buf), "%s the Artist", NAME);
  u8g2.setFont(u8g2_font_6x10_tr);
  drawCentered(10, buf);

  unsigned long c = t % 7000;
  int bx = imin(127, c / 22);
  for (int x = 0; x <= bx; x++) {
    for (int b = 0; b < 3; b++) {
      int yc = 26 + b * 7 + (int)(4 * sinf((x + b * 6) / 12.0f));
      for (int dy = -3; dy <= 2; dy++) {
        int y = yc + dy;
        bool on = (b == 0) ? true : (b == 1) ? ((x + y) % 2 == 0) : ((x + y) % 3 == 0);
        if (on) u8g2.drawPixel(x, y);
      }
    }
  }
  if (bx < 127) drawBrush(bx, 33 + (int)(4 * sinf((bx + 6) / 12.0f)));
  else          drawCentered(62, "you colour the world");
}

// 6 — Spirograph patterns drawing themselves
struct Spiro { float R, r, d; int turns; };
const Spiro SPIROS[] = {{8, 3, 5, 3}, {7, 2, 4, 2}, {9, 4, 6, 4}, {11, 4, 7, 4}};
void scrSpiro(unsigned long t) {
  const Spiro& sp = SPIROS[(t / 5500) % COUNT(SPIROS)];
  float prog = fminf(1.0f, (t % 5500) / 4000.0f);
  float scale = 30.0f / ((sp.R - sp.r) + sp.d);
  float k = (sp.R - sp.r) / sp.r;
  int steps = (int)(2 * PI * sp.turns / 0.03f * prog);
  int px = 0, py = 0;
  for (int i = 0; i <= steps; i++) {
    float th = i * 0.03f;
    int x = 64 + (int)(((sp.R - sp.r) * cosf(th) + sp.d * cosf(k * th)) * scale);
    int y = 32 + (int)(((sp.R - sp.r) * sinf(th) - sp.d * sinf(k * th)) * scale);
    if (i) u8g2.drawLine(px, py, x, y);
    px = x; py = y;
  }
  if (prog < 1.0f) u8g2.drawDisc(px, py, 1);
}

// 7 — Doctor's notes: funny med-school lines
void scrNotes(unsigned long t) {
  u8g2.setFont(u8g2_font_6x10_tr);
  const char* title = "Dr's Notes";
  drawCentered(10, title);
  int tx = centerX(title);
  tinyHeart(tx - 11, 2);
  tinyHeart(tx + u8g2.getStrWidth(title) + 4, 2);
  u8g2.drawHLine(0, 13, 128);

  char lines[4][32];
  int n = splitLines(DOCTOR_NOTES[(t / 4500) % COUNT(DOCTOR_NOTES)], lines, 4);
  int y0 = 14 + (50 - n * 12) / 2 + 10;
  for (int i = 0; i < n; i++) drawCentered(y0 + i * 12, lines[i]);
}

// 8 — Fireworks
void scrFireworks(unsigned long t) {
  for (int i = 0; i < 3; i++) {
    long lt = t + i * 700;
    int cyc = lt / 2100, local = lt % 2100;
    uint32_t r = rnd(cyc * 3 + i + 1);
    int x = 16 + r % 96, top = 10 + (r >> 8) % 20;
    if (local < 600) {
      int y = 54 - (54 - top) * local / 600;
      u8g2.drawVLine(x, y, 3);
    } else {
      float e = (local - 600) / 1500.0f;
      float rad = 20 * e * (2 - e);
      for (int k = 0; k < 14; k++) {
        float a = k * 2 * PI / 14 + i;
        int px = x + (int)(cosf(a) * rad);
        int py = top + (int)(sinf(a) * rad + 8 * e * e);
        if (px < 0 || px > 126 || py < 0 || py > 52) continue;
        if (e < 0.55f) u8g2.drawBox(px, py, 2, 2);
        else if ((k + t / 60) % 2) u8g2.drawPixel(px, py);
      }
    }
  }
  u8g2.setFont(u8g2_font_6x10_tr);
  drawCenteredOutlined(63, "Happy Birthday!");
}

// 9 — Hospital patient monitor
void scrMonitor(unsigned long t) {
  const long BEAT = 800;
  char buf[32];
  u8g2.setFont(u8g2_font_5x8_tr);
  snprintf(buf, sizeof(buf), "Patient: %s", NAME);
  u8g2.drawStr(0, 7, buf);
  float ph = beatPhase(t, BEAT);
  if (ph > 0.27f && ph < 0.45f) tinyHeart(120, 1);
  u8g2.drawHLine(0, 9, 128);
  u8g2.drawVLine(81, 10, 44);
  u8g2.drawHLine(0, 54, 128);

  // ECG sweep (like a real monitor: a moving gap rewrites the trace)
  const int SW = 80, MSPX = 12;
  long sweepLen = SW * MSPX;
  long cur = t % sweepLen;
  int head = cur / MSPX;
  long sweepStart = (long)t - cur;
  int prevX = -10, prevY = 0;
  for (int x = 0; x < SW; x++) {
    if (x > head && x <= head + 5) continue;
    long tm = (x <= head) ? sweepStart + x * MSPX : sweepStart - sweepLen + x * MSPX;
    int y = 36 + (int)(ecg(beatPhase(tm, BEAT)) * 1.2f);
    if (prevX == x - 1) u8g2.drawLine(prevX, prevY, x, y);
    else                u8g2.drawPixel(x, y);
    prevX = x; prevY = y;
  }

  u8g2.drawStr(85, 18, "HR");
  u8g2.setFont(u8g2_font_helvB12_tr);
  snprintf(buf, sizeof(buf), "%d", 72 + (int)((t / 1500) % 6));
  u8g2.drawStr(85, 34, buf);
  u8g2.setFont(u8g2_font_5x8_tr);
  u8g2.drawStr(85, 44, "SpO2 100");
  u8g2.drawStr(85, 52, "Fun  MAX");
  u8g2.drawStr(0, 63, "Dx: totally awesome");
}

// 10 — Starry night (for the painter)
void scrStarry(unsigned long t) {
  float s = t / 1000.0f;
  // crescent moon
  u8g2.drawDisc(112, 11, 7);
  u8g2.setDrawColor(0); u8g2.drawDisc(116, 8, 6); u8g2.setDrawColor(1);

  // swirling sky
  struct Swirl { int cx, cy, R; float dir; };
  const Swirl sw[3] = {{46, 20, 14, 1}, {84, 25, 10, -1}, {104, 38, 6, 1}};
  for (int w = 0; w < 3; w++) {
    for (int k = 0; k < 10; k++) {
      float rr = sw[w].R * (0.35f + 0.65f * k / 9.0f);
      float a = s * (1.2f - 0.06f * k) * sw[w].dir + k * 0.9f;
      for (int j = 0; j < 3; j++) {
        float aa = a - j * 0.18f * sw[w].dir;
        u8g2.drawPixel(sw[w].cx + (int)(cosf(aa) * rr), sw[w].cy + (int)(sinf(aa) * rr * 0.8f));
      }
    }
  }

  // twinkling stars
  const uint8_t stars[][2] = {{30, 6}, {62, 4}, {92, 8}, {122, 30}, {66, 40}, {24, 26}, {76, 10}, {6, 8}};
  for (int i = 0; i < 8; i++) {
    int p = (t / 250 + i * 3) % 8;
    if (p == 0)     twinkle(stars[i][0], stars[i][1], 2);
    else if (p < 6) u8g2.drawPixel(stars[i][0], stars[i][1]);
  }

  // hills + cypress tree
  for (int x = 0; x < 128; x++) {
    int hy = 50 + (int)(3 * sinf(x / 14.0f) + 2 * sinf(x / 5.0f + 1));
    u8g2.drawVLine(x, hy, 64 - hy);
  }
  for (int y = 14; y < 64; y++) {
    int w = (y - 14) * 5 / 50 + (sinf(y * 0.7f + s * 3) > 0.6f ? 1 : 0);
    u8g2.drawHLine(13 - w, y, 2 * w + 1);
  }

  char buf[40];
  snprintf(buf, sizeof(buf), "shine on, %s", NAME);
  u8g2.setFont(u8g2_font_5x8_tr);
  u8g2.setDrawColor(0);
  drawCentered(62, buf);
  u8g2.setDrawColor(1);
}

// 11 — Compliments sliding in
void scrCompliments(unsigned long t) {
  char buf[32];
  snprintf(buf, sizeof(buf), "%s, you are", NAME);
  u8g2.setFont(u8g2_font_6x10_tr);
  drawCentered(12, buf);

  int n = COUNT(COMPLIMENTS);
  int idx = (t / 1800) % n;
  int local = t % 1800;
  int off = local < 300 ? (300 - local) / 2 : 0;
  u8g2.setFont(u8g2_font_helvB12_tr);
  u8g2.drawStr(centerX(COMPLIMENTS[idx]) + off, 38, COMPLIMENTS[idx]);

  int x0 = 64 - (n - 1) * 9 / 2;
  for (int i = 0; i < n; i++) {
    int x = x0 + i * 9;
    if (i == idx) tinyHeart(x - 3, 50);
    else          u8g2.drawCircle(x, 53, 1);
  }
}

// 12 — Birthday letter scrolling up
void scrLetter(unsigned long t) {
  const int LH = 11;
  float total = letterCount * LH + 64;
  float off = fmodf(t * LETTER_SPEED / 1000.0f, total);
  u8g2.setFont(u8g2_font_6x10_tr);
  for (int i = 0; i < letterCount; i++) {
    int y = 74 + i * LH - (int)off;
    if (y > 0 && y < 74) drawCentered(y, letterLines[i]);
  }
}

// 13 — Birthday prescription, typed line by line
void scrPrescription(unsigned long t) {
  u8g2.setFont(u8g2_font_helvB12_tr);
  u8g2.drawStr(2, 14, "Rx");
  u8g2.setFont(u8g2_font_5x8_tr);
  u8g2.drawStr(126 - u8g2.getStrWidth("Birthday Clinic"), 7, "Birthday Clinic");
  char doctor[32];
  snprintf(doctor, sizeof(doctor), "Dr. %s, MD", NAME);
  u8g2.drawStr(126 - u8g2.getStrWidth(doctor), 15, doctor);
  u8g2.drawHLine(0, 17, 128);

  char patient[32];
  snprintf(patient, sizeof(patient), "Patient: %s", NAME);
  const char* lines[] = {patient, "Dx: Acute Birthday-itis", "- Cake: 3 slices/day",
                         "- Hugs: unlimited", "- Paint: every Sunday", "- Sleep: after exams"};
  char buf[32];
  for (int i = 0; i < 6; i++) {
    long shown = ((long)t - i * 900) / 40;
    if (shown <= 0) break;
    int n = imin(shown, strlen(lines[i]));
    strncpy(buf, lines[i], n); buf[n] = 0;
    u8g2.drawStr(2, 24 + i * 8, buf);
  }
}

// 14 — A brush paints a heart outline, then fills it
void scrPaintHeart(unsigned long t) {
  unsigned long c = t % 8500;
  const int N = 315;                      // outline points (0.02 rad apart)
  int k = (int)(N * fminf(1.0f, c / 2500.0f));
  int px, py, x, y;
  heartPoint(0, px, py);
  for (int i = 1; i <= k; i++) {
    heartPoint(i * 0.02f, x, y);
    u8g2.drawLine(px, py, x, y);
    px = x; py = y;
  }
  if (c < 2500) {                         // brush at the pen point
    u8g2.drawDisc(px, py, 1);
    u8g2.drawLine(px, py, px + 8, py - 8);
    u8g2.drawLine(px + 1, py, px + 9, py - 8);
  } else {                                // fill from the bottom up
    int top = 53 - (int)(45 * fminf(1.0f, (c - 2500) / 2000.0f));
    for (int row = imax(top, 0); row < 64; row++)
      if (heartRowMax[row] >= heartRowMin[row])
        u8g2.drawHLine(heartRowMin[row], row, heartRowMax[row] - heartRowMin[row] + 1);
  }
  if (c > 4600) {
    u8g2.setFont(u8g2_font_6x10_tr);
    drawCentered(63, "painted for you");
    if ((t / 300) % 2) { twinkle(30, 14, 2); twinkle(98, 20, 2); }
    else               { twinkle(24, 36, 2); twinkle(104, 40, 2); }
  }
}

// 15 — Secret: a padlock opens, then the hidden message
void scrSecret(unsigned long t) {
  if (t < 2000) {
    int sy = 14;
    if (t > 900) sy = 14 - imin(8, (t - 900) / 40);
    u8g2.drawRFrame(56, sy, 16, 22, 7);
    u8g2.drawRFrame(57, sy + 1, 14, 20, 6);
    u8g2.drawRBox(52, 30, 24, 18, 2);
    u8g2.setDrawColor(0);
    u8g2.drawDisc(64, 37, 2);
    u8g2.drawBox(63, 38, 3, 6);
    u8g2.setDrawColor(1);
    u8g2.setFont(u8g2_font_5x8_tr);
    drawCentered(60, t > 900 ? "unlocked!" : "unlocking...");
    return;
  }
  u8g2.setFont(u8g2_font_6x10_tr);
  drawCentered(10, "You found the secret!");
  u8g2.drawHLine(0, 13, 128);
  char lines[3][32];
  int n = splitLines(SECRET_MESSAGE, lines, 3);
  if (n == 1) {                       // short message: show it big
    u8g2.setFont(u8g2_font_helvB12_tr);
    if (u8g2.getStrWidth(lines[0]) > 126) u8g2.setFont(u8g2_font_6x10_tr);
    drawCentered(38, lines[0]);
  } else {
    for (int i = 0; i < n; i++) drawCentered(26 + i * 12, lines[i]);
  }
  heart(64, 56, ((t / 400) % 2) ? 3 : 2);
}

// =====================================================================
uint8_t readDip() {
  uint8_t v = 0;
  for (int i = 0; i < 4; i++)
    if (digitalRead(DIP_PINS[i]) == LOW) v |= 1 << i;   // ON = connected to GND
  return v;
}

void setup() {
  Serial.begin(115200);
  for (int i = 0; i < 4; i++) pinMode(DIP_PINS[i], INPUT_PULLUP);

  u8g2.setBusClock(400000);
  u8g2.begin();
  u8g2.setFontMode(1);

  wrapLetter(LETTER, 21);

  for (int r = 0; r < 64; r++) { heartRowMin[r] = 127; heartRowMax[r] = -1; }
  for (float th = 0; th < 2 * PI; th += 0.002f) {
    int x, y;
    heartPoint(th, x, y);
    if (y >= 0 && y < 64) {
      heartRowMin[y] = imin(heartRowMin[y], x);
      heartRowMax[y] = imax(heartRowMax[y], x);
    }
  }
}

void loop() {
  unsigned long now = millis();
  uint8_t raw = readDip();
  if (raw != lastRaw) { lastRaw = raw; rawChangedAt = now; }

  // switch to a new screen once the DIP setting has been steady for 60 ms
  if (raw != screen && now - rawChangedAt > 60) {
    screen = raw;
    screenStart = now;
    u8g2.setPowerSave(screen == 0);        // all switches OFF = display off
    Serial.printf("Screen %u\n", screen);
  }

  if (screen == 0) { delay(30); return; }

  unsigned long t = now - screenStart;
  u8g2.clearBuffer();
  u8g2.setDrawColor(1);
  switch (screen) {
    case 1:  scrBirthday(t);     break;
    case 2:  scrCake(t);         break;
    case 3:  scrHeartbeat(t);    break;
    case 4:  scrDoctor(t);       break;
    case 5:  scrArtist(t);       break;
    case 6:  scrSpiro(t);        break;
    case 7:  scrNotes(t);        break;
    case 8:  scrFireworks(t);    break;
    case 9:  scrMonitor(t);      break;
    case 10: scrStarry(t);       break;
    case 11: scrCompliments(t);  break;
    case 12: scrLetter(t);       break;
    case 13: scrPrescription(t); break;
    case 14: scrPaintHeart(t);   break;
    case 15: scrSecret(t);       break;
  }
  u8g2.sendBuffer();
}
