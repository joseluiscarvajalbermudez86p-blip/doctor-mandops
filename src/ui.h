// Dibujo de la pantalla. No depende de la PS4: solo escribe pixeles en un buffer.
#pragma once
#include <stdint.h>
#include <stdio.h>

#define SCREEN_W 1920
#define SCREEN_H 1080

#define C_BG     0x80101418
#define C_PANEL  0x801C232B
#define C_OFF    0x803A444F
#define C_TEXT   0x80E8EEF2
#define C_DIM    0x808B98A5
#define C_ON     0x80FFC531   // presionado ahora
#define C_OK     0x8032C86E   // ya probado
#define C_BAD    0x80E5484D

// Bits de los botones (los mismos valores que usa la libreria de la PS4)
enum {
    B_L3 = 0x2, B_R3 = 0x4, B_OPTIONS = 0x8, B_UP = 0x10, B_RIGHT = 0x20,
    B_DOWN = 0x40, B_LEFT = 0x80, B_L2 = 0x100, B_R2 = 0x200, B_L1 = 0x400,
    B_R1 = 0x800, B_TRIANGLE = 0x1000, B_CIRCLE = 0x2000, B_CROSS = 0x4000,
    B_SQUARE = 0x8000, B_TOUCH = 0x100000
};
#define ALL_BUTTONS (B_L3|B_R3|B_OPTIONS|B_UP|B_RIGHT|B_DOWN|B_LEFT|B_L2|B_R2|B_L1|B_R1|B_TRIANGLE|B_CIRCLE|B_CROSS|B_SQUARE|B_TOUCH)

struct StickInfo {
    int x, y;            // 0..255, centro 128
    int rest;            // desvio en reposo en %, -1 si aun no se ha medido
    int minX, maxX, minY, maxY;
};

struct PadView {
    bool connected;
    uint32_t buttons, tested;
    int l2, r2;          // 0..255
    StickInfo left, right;
    int touches;
    int touchX[2], touchY[2];   // 0..1000
    float accel[3], gyro[3];
};

static const struct { char c; uint8_t row[7]; } FONT[] = {
 {'A',{14,17,17,31,17,17,17}}, {'B',{30,17,17,30,17,17,30}}, {'C',{14,17,16,16,16,17,14}},
 {'D',{30,17,17,17,17,17,30}}, {'E',{31,16,16,30,16,16,31}}, {'F',{31,16,16,30,16,16,16}},
 {'G',{14,17,16,23,17,17,15}}, {'H',{17,17,17,31,17,17,17}}, {'I',{14,4,4,4,4,4,14}},
 {'J',{7,2,2,2,2,18,12}},      {'K',{17,18,20,24,20,18,17}}, {'L',{16,16,16,16,16,16,31}},
 {'M',{17,27,21,21,17,17,17}}, {'N',{17,17,25,21,19,17,17}}, {'O',{14,17,17,17,17,17,14}},
 {'P',{30,17,17,30,16,16,16}}, {'Q',{14,17,17,17,21,18,13}}, {'R',{30,17,17,30,20,18,17}},
 {'S',{15,16,16,14,1,1,30}},   {'T',{31,4,4,4,4,4,4}},       {'U',{17,17,17,17,17,17,14}},
 {'V',{17,17,17,17,17,10,4}},  {'W',{17,17,17,21,21,21,10}}, {'X',{17,17,10,4,10,17,17}},
 {'Y',{17,17,17,10,4,4,4}},    {'Z',{31,1,2,4,8,16,31}},
 {'0',{14,17,19,21,25,17,14}}, {'1',{4,12,4,4,4,4,14}},      {'2',{14,17,1,2,4,8,31}},
 {'3',{31,2,4,2,1,17,14}},     {'4',{2,6,10,18,31,2,2}},     {'5',{31,16,30,1,1,17,14}},
 {'6',{6,8,16,30,17,17,14}},   {'7',{31,1,2,4,8,8,8}},       {'8',{14,17,17,14,17,17,14}},
 {'9',{14,17,17,15,1,2,12}},
 {':',{0,4,4,0,4,4,0}},        {'%',{24,25,2,4,8,19,3}},     {'-',{0,0,0,31,0,0,0}},
 {'+',{0,4,4,31,4,4,0}},       {'.',{0,0,0,0,0,12,12}},      {'/',{0,1,2,4,8,16,0}},
};

static void rect(uint32_t *fb, int x, int y, int w, int h, uint32_t c) {
    for (int j = y < 0 ? 0 : y; j < y + h && j < SCREEN_H; j++)
        for (int i = x < 0 ? 0 : x; i < x + w && i < SCREEN_W; i++)
            fb[j * SCREEN_W + i] = c;
}

static void circle(uint32_t *fb, int cx, int cy, int r, uint32_t c) {
    for (int y = -r; y <= r; y++)
        for (int x = -r; x <= r; x++)
            if (x * x + y * y <= r * r) rect(fb, cx + x, cy + y, 1, 1, c);
}

static int textWidth(const char *s, int scale) {
    int n = 0;
    while (s[n]) n++;
    return n ? n * 6 * scale - scale : 0;
}

static void text(uint32_t *fb, int x, int y, const char *s, int scale, uint32_t c) {
    for (; *s; s++, x += 6 * scale)
        for (unsigned g = 0; g < sizeof(FONT) / sizeof(FONT[0]); g++) {
            if (FONT[g].c != *s) continue;
            for (int row = 0; row < 7; row++)
                for (int col = 0; col < 5; col++)
                    if (FONT[g].row[row] & (16 >> col))
                        rect(fb, x + col * scale, y + row * scale, scale, scale, c);
        }
}

static void textCenter(uint32_t *fb, int cx, int y, const char *s, int scale, uint32_t c) {
    text(fb, cx - textWidth(s, scale) / 2, y, s, scale, c);
}

static uint32_t color(const PadView &p, uint32_t bit) {
    return (p.buttons & bit) ? C_ON : (p.tested & bit) ? C_OK : C_OFF;
}

static void button(uint32_t *fb, const PadView &p, uint32_t bit, int cx, int cy, int w, int h, const char *label) {
    rect(fb, cx - w / 2, cy - h / 2, w, h, color(p, bit));
    textCenter(fb, cx, cy - 10, label, 3, C_TEXT);
}

static void round_(uint32_t *fb, const PadView &p, uint32_t bit, int cx, int cy, const char *label) {
    circle(fb, cx, cy, 46, color(p, bit));
    textCenter(fb, cx, cy - 10, label, 3, C_TEXT);
}

static void trigger(uint32_t *fb, int x, int y, int value, const char *name) {
    char s[24];
    rect(fb, x, y, 300, 44, C_OFF);
    rect(fb, x, y, value * 300 / 255, 44, C_ON);
    snprintf(s, sizeof(s), "%s  %d%%", name, value * 100 / 255);
    textCenter(fb, x + 150, y + 12, s, 3, C_TEXT);
}

static void stickView(uint32_t *fb, const PadView &p, const StickInfo &st, uint32_t clickBit, int cx, int cy, const char *name) {
    const int R = 150;
    char s[48];
    textCenter(fb, cx, cy - R - 38, name, 3, C_TEXT);
    circle(fb, cx, cy, R, color(p, clickBit));
    circle(fb, cx, cy, R - 6, C_PANEL);
    rect(fb, cx - R + 6, cy, 2 * R - 12, 1, C_OFF);
    rect(fb, cx, cy - R + 6, 1, 2 * R - 12, C_OFF);
    circle(fb, cx + (st.x - 128) * (R - 20) / 128, cy + (st.y - 128) * (R - 20) / 128, 14, C_ON);

    snprintf(s, sizeof(s), "X %d   Y %d", st.x, st.y);
    textCenter(fb, cx, cy + R + 14, s, 3, C_DIM);

    if (st.rest < 0) {
        textCenter(fb, cx, cy + R + 48, "SUELTA PARA MEDIR", 3, C_DIM);
    } else {
        const char *v = st.rest <= 8 ? "BIEN" : st.rest <= 15 ? "LEVE" : "DRIFT";
        snprintf(s, sizeof(s), "REPOSO %d%% - %s", st.rest, v);
        textCenter(fb, cx, cy + R + 48, s, 3, st.rest <= 8 ? C_OK : st.rest <= 15 ? C_ON : C_BAD);
    }
    bool full = st.minX <= 8 && st.minY <= 8 && st.maxX >= 247 && st.maxY >= 247;
    textCenter(fb, cx, cy + R + 82, full ? "RECORRIDO COMPLETO" : "GIRA HASTA EL BORDE", 3, full ? C_OK : C_DIM);
}

static void drawUI(uint32_t *fb, const PadView &p) {
    char s[96];
    rect(fb, 0, 0, SCREEN_W, SCREEN_H, C_BG);
    textCenter(fb, 960, 36, "DOCTOR DEL MANDO", 7, C_TEXT);

    if (!p.connected) {
        textCenter(fb, 960, 520, "CONECTA EL MANDO", 6, C_BAD);
        return;
    }

    int done = 0, total = 0;
    for (uint32_t b = 1; b <= B_TOUCH; b <<= 1)
        if (ALL_BUTTONS & b) { total++; if (p.tested & b) done++; }
    snprintf(s, sizeof(s), "BOTONES PROBADOS: %d/%d", done, total);
    textCenter(fb, 960, 108, s, 3, done == total ? C_OK : C_DIM);

    trigger(fb, 150, 160, p.l2, "L2");
    trigger(fb, 1470, 160, p.r2, "R2");
    button(fb, p, B_L2, 540, 182, 110, 44, "L2");
    button(fb, p, B_R2, 1380, 182, 110, 44, "R2");
    button(fb, p, B_L1, 300, 250, 300, 50, "L1");
    button(fb, p, B_R1, 1620, 250, 300, 50, "R1");

    button(fb, p, B_UP, 300, 345, 80, 90, "AR");
    button(fb, p, B_DOWN, 300, 525, 80, 90, "AB");
    button(fb, p, B_LEFT, 210, 435, 90, 80, "IZ");
    button(fb, p, B_RIGHT, 390, 435, 90, 80, "DE");

    round_(fb, p, B_TRIANGLE, 1620, 345, "TRI");
    round_(fb, p, B_CROSS, 1620, 525, "X");
    round_(fb, p, B_SQUARE, 1530, 435, "CUA");
    round_(fb, p, B_CIRCLE, 1710, 435, "CIR");

    // Panel tactil
    rect(fb, 660, 170, 600, 290, color(p, B_TOUCH));
    rect(fb, 666, 176, 588, 278, C_PANEL);
    textCenter(fb, 960, 300, "PANEL TACTIL", 3, C_DIM);
    for (int i = 0; i < p.touches && i < 2; i++)
        circle(fb, 686 + p.touchX[i] * 548 / 1000, 196 + p.touchY[i] * 238 / 1000, 18, C_ON);
    button(fb, p, B_OPTIONS, 960, 500, 220, 46, "OPTIONS");

    stickView(fb, p, p.left, B_L3, 630, 730, "STICK IZQUIERDO - L3");
    stickView(fb, p, p.right, B_R3, 1290, 730, "STICK DERECHO - R3");

    // Sensores de movimiento
    const char *ax[3] = {"X", "Y", "Z"};
    text(fb, 60, 640, "ACELERACION", 3, C_TEXT);
    text(fb, 1600, 640, "GIROSCOPIO", 3, C_TEXT);
    for (int i = 0; i < 3; i++) {
        snprintf(s, sizeof(s), "%s: %.2f", ax[i], p.accel[i]);
        text(fb, 60, 685 + i * 40, s, 3, C_DIM);
        snprintf(s, sizeof(s), "%s: %.2f", ax[i], p.gyro[i]);
        text(fb, 1600, 685 + i * 40, s, 3, C_DIM);
    }

    textCenter(fb, 960, 1040, "L2/R2: VIBRACION   L3+R3: REINICIAR   BOTON PS: SALIR", 3, C_DIM);
}
