#pragma once
#ifndef CAMERA_H
#define CAMERA_H

// Camera modes
//  1 = Free camera (WASD + Q/E, arrows or mouse drag to look) - collides with everything
//  2 = Chase camera behind the followed airplane            - collides with everything
//  3 = Cockpit view of the followed airplane
//  4 = Control tower view (looks at the followed airplane)
//  5 = Runway side view (looks at the followed airplane)

extern bool keyState[256];      // which normal keys are held down
extern bool specialKeyState[4]; // arrow keys: left, right, up, down

void setCameraMode(int mode);
const char* cameraModeName();
void updateCamera();            // called every frame
void applyCameraView();         // gluLookAt
void cameraMouseButton(int button, int state, int x, int y);
void cameraMouseDrag(int x, int y);
void resetFreeCamera();

#endif
