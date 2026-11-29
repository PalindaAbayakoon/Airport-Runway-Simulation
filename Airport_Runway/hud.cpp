#include "hud.h"
#include "globals.h"
#include "camera.h"
#include "aircraft.h"
#include "collision.h"
#include <cstdio>

static void drawText(float x, float y, const char* text, void* font = GLUT_BITMAP_HELVETICA_12) {
    glRasterPos2f(x, y);
    for (const char* c = text; *c; c++) glutBitmapCharacter(font, *c);
}

static void drawPanel(float x, float y, float w, float h) {
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.0f, 0.0f, 0.0f, 0.45f);
    glBegin(GL_QUADS);
    glVertex2f(x, y);
    glVertex2f(x + w, y);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y + h);
    glEnd();
    glDisable(GL_BLEND);
}

void drawHUD() {
    // Switch to a 2D orthographic projection in pixel units (origin = top-left)
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(0, windowWidth, windowHeight, 0);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_TEXTURE_2D);

    char line[160];

    // ---- Top-left: camera and followed airplane ----
    drawPanel(8, 8, 360, 92);
    glColor3f(1.0f, 0.85f, 0.2f);
    drawText(16, 26, "AIRPORT RUNWAY SIMULATION", GLUT_BITMAP_HELVETICA_18);
    glColor3f(1.0f, 1.0f, 1.0f);
    sprintf_s(line, sizeof(line), "Camera: %s   (%.0f, %.0f, %.0f)", cameraModeName(), camX, camY, camZ);
    drawText(16, 46, line);

    const Aircraft& a = fleet[followedAircraft];
    sprintf_s(line, sizeof(line), "Following %s: %s", a.callsign, aircraftStateName(a.state));
    drawText(16, 64, line);
    if (isAircraftVisible(followedAircraft)) {
        sprintf_s(line, sizeof(line), "Speed %.0f km/h   Altitude %.0f m   Gear %s",
            a.speed * 60.0f * 3.6f, a.y - 4.0f, a.gearDown ? "DOWN" : "UP");
        drawText(16, 82, line);
    }

    // ---- Fleet list: F-key, call sign, state (selected plane highlighted) ----
    drawPanel(8, 108, 360, 18.0f * NUM_AIRCRAFT + 10);
    for (int i = 0; i < NUM_AIRCRAFT; i++) {
        if (i == followedAircraft) glColor3f(0.3f, 1.0f, 0.4f);
        else glColor3f(0.85f, 0.85f, 0.85f);
        sprintf_s(line, sizeof(line), "%sF%d  %s  %s%s", i == followedAircraft ? "> " : "   ", i + 1,
            fleet[i].callsign, aircraftStateName(fleet[i].state),
            fleet[i].stand >= 0 && fleet[i].state == AC_PARKED ? "" : "");
        drawText(16, 126.0f + i * 18.0f, line);
        if (fleet[i].state == AC_PARKED) {
            sprintf_s(line, sizeof(line), "%d", fleet[i].stand + 1);
            drawText(300, 126.0f + i * 18.0f, line);
        }
    }

    // ---- Airplanes that are holding because of collision avoidance ----
    float y = 130.0f + 18.0f * NUM_AIRCRAFT;
    for (int i = 0; i < NUM_AIRCRAFT; i++) {
        if (fleet[i].isHolding && isAircraftVisible(i)) {
            glColor3f(1.0f, 0.55f, 0.2f);
            sprintf_s(line, sizeof(line), "%s HOLDING: %s", fleet[i].callsign, fleet[i].holdReason);
            drawText(16, y, line);
            y += 18.0f;
        }
        if (fleet[i].hitStructure) {
            glColor3f(1.0f, 0.2f, 0.2f);
            sprintf_s(line, sizeof(line), "%s touching a structure!", fleet[i].callsign);
            drawText(16, y, line);
            y += 18.0f;
        }
    }

    // ---- Camera collision warning ----
    if (cameraHitTimer > 0.0f) {
        drawPanel(windowWidth / 2.0f - 170, 12, 340, 30);
        glColor3f(1.0f, 0.25f, 0.25f);
        sprintf_s(line, sizeof(line), "CAMERA COLLISION: %s", lastCameraHitName);
        drawText(windowWidth / 2.0f - 155, 33, line, GLUT_BITMAP_HELVETICA_18);
    }

    // ---- Debug info ----
    if (debugDrawMode > 0) {
        int nodes, depth;
        getBVHStats(nodes, depth);
        glColor3f(0.4f, 1.0f, 0.4f);
        sprintf_s(line, sizeof(line), "Collision debug: %d static boxes, BVH %d nodes, depth %d %s",
            numColliders, nodes, depth, debugDrawMode == 2 ? "(tree shown)" : "");
        drawText(16, (float)windowHeight - 40, line);
    }

    // ---- Status message (bottom) ----
    if (statusTimer > 0.0f) {
        drawPanel(8, (float)windowHeight - 30, 620, 24);
        glColor3f(1.0f, 1.0f, 0.6f);
        drawText(16, (float)windowHeight - 13, statusMessage);
    }

    // ---- Help panel (right) ----
    if (showHelp) {
        const char* help[] = {
            "CONTROLS  (I = hide)",
            "W A S D  move    Q / E  up / down",
            "Arrows or mouse drag   look around",
            "1 Free  2 Chase  3 Cockpit",
            "4 Tower  5 Runway side",
            "F1-F4  select airplane",
            "T  selected plane takes off",
            "L  selected plane lands + parks",
            "F  follow next visible airplane",
            "B  collision boxes / BVH tree",
            "N  night mode   H  headlights",
            "R  reset camera   ESC  quit" };
        int n = sizeof(help) / sizeof(help[0]);
        float px = (float)windowWidth - 270.0f;
        drawPanel(px, 8, 262, 18.0f * n + 12);
        for (int i = 0; i < n; i++) {
            if (i == 0) glColor3f(1.0f, 0.85f, 0.2f);
            else glColor3f(1.0f, 1.0f, 1.0f);
            drawText(px + 10, 26.0f + i * 18.0f, help[i]);
        }
    }

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
}
