#pragma once
#ifndef GLOBALS_H
#define GLOBALS_H

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX      // stop windows.h from defining min/max macros (we use std::min/std::max)
#endif
#include <windows.h>
#endif
#include <glut.h>

const float PI = 3.14159265f;
const float DEG2RAD = PI / 180.0f;

// Camera Variables
extern float camX, camY, camZ;
extern float camYaw, camPitch;     // yaw 0 = looking towards +Z, pitch +ve = looking up
extern int   cameraMode;           // 1 free, 2 chase, 3 cockpit, 4 tower, 5 runway side

// Interactive Toggles
extern bool areHeadlightsOn;
extern bool isNightMode;
extern int  debugDrawMode;         // 0 off, 1 bounding boxes, 2 boxes + BVH tree levels
extern bool showHelp;

// Animation Variables
extern float antennaAngle;         // radar dish rotation
extern float beaconAngle;          // rotating airport beacon
extern float animTime;             // seconds since start (used for blinking / waving)

// Window size (used by the HUD)
extern int windowWidth, windowHeight;

// Status message shown on the HUD
void setStatusMessage(const char* text);
extern char statusMessage[128];
extern float statusTimer;

#endif
