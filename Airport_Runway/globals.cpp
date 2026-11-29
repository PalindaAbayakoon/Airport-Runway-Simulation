#include "globals.h"

// Camera initial values (UPDATE THESE VALUES)
float camX = 0.0f;       // Horizontal position (Left/Right)
float camY = 20.0f;      // Height (Up/Down)
float camZ = -160.0f;    // Distance along the depth axis (Forward/Backward)
float camYaw = 180.0f;   // Horizontal rotation (0 = looking North, 180 = looking South)
float camPitch = 0.0f; // Vertical tilt angle (-90 = straight down, 0 = level horizon)

// Airplane initial values
float planeX = 0.0f, planeY = 2.5f, planeZ = -100.0f;
float planePitch = 0.0f;
float propellerAngle = 0.0f;
bool isPropellerSpinning = false;
bool isTakingOff = false;
bool areHeadlightsOn = false;

// Signal Tower Antenna initial angle
float antennaAngle = 0.0f;

//night version
bool isNightMode = false; 
GLuint wingTextureID = 0;