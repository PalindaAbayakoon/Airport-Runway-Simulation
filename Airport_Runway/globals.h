#pragma once
#ifndef GLOBALS_H
#define GLOBALS_H

#include <glut.h>

// Camera Variables
extern float camX, camY, camZ;
extern float camYaw, camPitch;

// Airplane Animation & State Variables
extern float planeX, planeY, planeZ;
extern float planePitch;
extern float propellerAngle;
extern bool isPropellerSpinning;
extern bool isTakingOff;
extern bool areHeadlightsOn;

// Signal Tower Animation Variable
extern float antennaAngle;

// Textures
extern GLuint wingTextureID;

//night version
extern bool isNightMode;
#endif