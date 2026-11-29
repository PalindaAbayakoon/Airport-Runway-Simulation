#include "globals.h"
#include <cstring>

// Camera initial values (south of the runway, looking north along it)
float camX = 30.0f;       // Horizontal position (Left/Right)
float camY = 25.0f;       // Height (Up/Down)
float camZ = -230.0f;     // Distance along the depth axis
float camYaw = -10.0f;    // 0 = looking towards +Z (North)
float camPitch = -8.0f;   // Vertical tilt angle (-90 = straight down, 0 = level horizon)
int   cameraMode = 1;

// Interactive Toggles
bool areHeadlightsOn = false;
bool isNightMode = false;
int  debugDrawMode = 0;
bool showHelp = true;

// Animation values
float antennaAngle = 0.0f;
float beaconAngle = 0.0f;
float animTime = 0.0f;

int windowWidth = 1280, windowHeight = 768;

char statusMessage[128] = "Welcome! Select a plane with F1-F4, then press T (takeoff) or L (landing).";
float statusTimer = 6.0f;

void setStatusMessage(const char* text) {
    strncpy_s(statusMessage, sizeof(statusMessage), text, _TRUNCATE);
    statusTimer = 5.0f;
}
