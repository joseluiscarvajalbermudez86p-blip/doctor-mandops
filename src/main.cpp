// Doctor del Mando - probador del DualShock 4 para PS4 (homebrew, OpenOrbis)
#include <stdlib.h>
#include <string.h>
#include <orbis/libkernel.h>
#include <orbis/VideoOut.h>
#include <orbis/Pad.h>
#include <orbis/UserService.h>
#include <orbis/SystemService.h>
#include "ui.h"

#define BUFFERS 2

static void halt() { for (;;) sceKernelUsleep(1000000); }

// Guarda la posicion del stick y mide el desvio cuando lleva quieto un momento.
struct Stick {
    StickInfo info;
    int lastX, lastY, still;
    void reset() { info = {128, 128, -1, 128, 128, 128, 128}; lastX = lastY = 128; still = 0; }
    void update(int x, int y) {
        info.x = x; info.y = y;
        if (x < info.minX) info.minX = x;
        if (x > info.maxX) info.maxX = x;
        if (y < info.minY) info.minY = y;
        if (y > info.maxY) info.maxY = y;
        if (abs(x - lastX) <= 2 && abs(y - lastY) <= 2) still++;
        else { still = 0; lastX = x; lastY = y; }
        int dx = abs(x - 128), dy = abs(y - 128);
        int off = (dx > dy ? dx : dy) * 100 / 127;
        // Mas de 40% quieto se toma como que lo estan sujetando
        if (still >= 60 && off <= 40) info.rest = off;
    }
};

int main(void) {
    // Video
    int video = sceVideoOutOpen(ORBIS_VIDEO_USER_MAIN, ORBIS_VIDEO_OUT_BUS_MAIN, 0, 0);
    if (video < 0) halt();

    OrbisKernelEqueue queue;
    if (sceKernelCreateEqueue(&queue, "flip") < 0) halt();
    sceVideoOutAddFlipEvent(queue, video, 0);

    const size_t align = 0x200000;
    const size_t frameSize = (SCREEN_W * SCREEN_H * 4 + align - 1) / align * align;
    off_t offset;
    void *mem = NULL;
    if (sceKernelAllocateDirectMemory(0, sceKernelGetDirectMemorySize(), frameSize * BUFFERS, align, 3, &offset) < 0) halt();
    if (sceKernelMapDirectMemory(&mem, frameSize * BUFFERS, 0x33, 0, offset, align) < 0) halt();

    void *frames[BUFFERS];
    for (int i = 0; i < BUFFERS; i++) frames[i] = (char *)mem + i * frameSize;

    OrbisVideoOutBufferAttribute attr;
    sceVideoOutSetBufferAttribute(&attr, 0x80000000, 1, 0, SCREEN_W, SCREEN_H, SCREEN_W);
    if (sceVideoOutRegisterBuffers(video, 0, frames, BUFFERS, &attr) != 0) halt();
    sceVideoOutSetFlipRate(video, 0);

    // Se dibuja en memoria normal y luego se copia: es mas rapido
    uint32_t *canvas = (uint32_t *)malloc(SCREEN_W * SCREEN_H * 4);
    if (!canvas) halt();

    // Mando
    int user;
    sceUserServiceInitialize(NULL);
    sceUserServiceGetInitialUser(&user);
    scePadInit();
    int pad = scePadOpen(user, 0, 0, NULL);
    if (pad < 0) pad = scePadGetHandle(user, 0, 0);

    sceSystemServiceHideSplashScreen();

    PadView view = {};
    Stick left, right;
    left.reset(); right.reset();
    int lastL2 = -1, lastR2 = -1;
    uint32_t lastColor = 0;

    for (int64_t frame = 0;; frame++) {
        OrbisPadData d;
        memset(&d, 0, sizeof(d));
        view.connected = scePadReadState(pad, &d) == 0 && d.connected;

        if (view.connected) {
            view.buttons = d.buttons & ALL_BUTTONS;
            view.tested |= view.buttons;
            view.l2 = d.analogButtons.l2;
            view.r2 = d.analogButtons.r2;
            left.update(d.leftStick.x, d.leftStick.y);
            right.update(d.rightStick.x, d.rightStick.y);

            view.touches = d.touch.fingers > 2 ? 2 : d.touch.fingers;
            for (int i = 0; i < view.touches; i++) {
                int x = d.touch.touch[i].x * 1000 / 1919, y = d.touch.touch[i].y * 1000 / 941;
                view.touchX[i] = x > 1000 ? 1000 : x;
                view.touchY[i] = y > 1000 ? 1000 : y;
            }
            // El kit v0.5.4 llama "vel" y "acell" a estos campos, pero en el orden real
            // del mando primero va la aceleracion y despues el giroscopio
            view.accel[0] = d.vel.x; view.accel[1] = d.vel.y; view.accel[2] = d.vel.z;
            view.gyro[0] = d.acell.x; view.gyro[1] = d.acell.y; view.gyro[2] = d.acell.z;

            if ((view.buttons & (B_L3 | B_R3)) == (B_L3 | B_R3)) {
                view.tested = 0;
                left.reset(); right.reset();
            }

            // Vibracion segun la fuerza de los gatillos
            if (view.l2 != lastL2 || view.r2 != lastR2) {
                OrbisPadVibeParam vibe = {(uint8_t)view.l2, (uint8_t)view.r2};
                scePadSetVibration(pad, &vibe);
                lastL2 = view.l2; lastR2 = view.r2;
            }

            // La barra de luz cambia con los botones de accion
            OrbisPadColor c = {0, 0, 255, 255};
            if (view.buttons & B_TRIANGLE) c = {0, 255, 0, 255};
            else if (view.buttons & B_CIRCLE) c = {255, 0, 0, 255};
            else if (view.buttons & B_SQUARE) c = {255, 0, 255, 255};
            else if (view.buttons & B_CROSS) c = {255, 255, 255, 255};
            uint32_t packed = 1u << 24 | c.r << 16 | c.g << 8 | c.b;
            if (packed != lastColor) {
                scePadSetLightBar(pad, &c);
                lastColor = packed;
            }
        } else {
            lastL2 = lastR2 = -1;
            lastColor = 0;
        }
        view.left = left.info;
        view.right = right.info;

        drawUI(canvas, view);

        int buf = frame % BUFFERS;
        memcpy(frames[buf], canvas, SCREEN_W * SCREEN_H * 4);
        sceVideoOutSubmitFlip(video, buf, ORBIS_VIDEO_OUT_FLIP_VSYNC, frame);

        for (;;) {
            OrbisVideoOutFlipStatus status;
            sceVideoOutGetFlipStatus(video, &status);
            if (status.flipArg >= frame) break;
            OrbisKernelEvent ev;
            int count;
            if (sceKernelWaitEqueue(queue, &ev, 1, &count, 0) != 0) break;
        }
    }
}
