#include "camera.h"
#include "globals.h"
#include "layout.h"
#include "collision.h"
#include "aircraft.h"
#include <cmath>

bool keyState[256] = { false };
bool specialKeyState[4] = { false };

static float lookX = 0.0f, lookY = 0.0f, lookZ = 0.0f;   // point the camera looks at
static bool  mouseDragging = false;
static int   lastMouseX = 0, lastMouseY = 0;

const float CAMERA_MOVE_SPEED = 1.2f;
const float CAMERA_TURN_SPEED = 1.8f;

void setCameraMode(int mode) {
    if (mode != 1 && !isAircraftVisible(followedAircraft)) {
        setStatusMessage("Selected airplane is not visible yet - free camera until it appears.");
    }
    cameraMode = mode;
}

const char* cameraModeName() {
    switch (cameraMode) {
    case 1: return "1 Free camera";
    case 2: return "2 Chase camera";
    case 3: return "3 Cockpit view";
    case 4: return "4 Control tower view";
    case 5: return "5 Runway side view";
    }
    return "";
}

void resetFreeCamera() {
    camX = 30.0f; camY = 25.0f; camZ = -230.0f;
    camYaw = -10.0f; camPitch = -8.0f;
    cameraMode = 1;
}

// Direction the free camera is looking at, from yaw (around Y) and pitch (up/down)
static void lookDirection(float& dx, float& dy, float& dz) {
    float yaw = camYaw * DEG2RAD, pitch = camPitch * DEG2RAD;
    dx = std::sin(yaw) * std::cos(pitch);
    dy = std::sin(pitch);
    dz = std::cos(yaw) * std::cos(pitch);
}

// Keeps yaw/pitch in sync when an automatic camera looks at a target,
// so switching back to the free camera keeps the same view direction.
static void aimAt(float tx, float ty, float tz) {
    lookX = tx; lookY = ty; lookZ = tz;
    float dx = tx - camX, dy = ty - camY, dz = tz - camZ;
    camYaw = std::atan2(dx, dz) / DEG2RAD;
    camPitch = std::atan2(dy, std::sqrt(dx * dx + dz * dz)) / DEG2RAD;
}

static void updateFreeCamera() {
    // Turning with arrow keys
    if (specialKeyState[0]) camYaw += CAMERA_TURN_SPEED;   // left
    if (specialKeyState[1]) camYaw -= CAMERA_TURN_SPEED;   // right
    if (specialKeyState[2]) camPitch += CAMERA_TURN_SPEED; // up
    if (specialKeyState[3]) camPitch -= CAMERA_TURN_SPEED; // down
    if (camPitch > 85.0f) camPitch = 85.0f;
    if (camPitch < -85.0f) camPitch = -85.0f;

    // Movement relative to where the camera is facing (horizontal plane)
    float yaw = camYaw * DEG2RAD;
    float fx = std::sin(yaw), fz = std::cos(yaw);   // forward
    float rx = -fz, rz = fx;                         // right = forward x up
    float mx = 0.0f, my = 0.0f, mz = 0.0f;
    if (keyState['w']) { mx += fx; mz += fz; }
    if (keyState['s']) { mx -= fx; mz -= fz; }
    if (keyState['d']) { mx += rx; mz += rz; }
    if (keyState['a']) { mx -= rx; mz -= rz; }
    if (keyState['q']) my += 1.0f;
    if (keyState['e']) my -= 1.0f;

    if (mx != 0.0f || my != 0.0f || mz != 0.0f) {
        float len = std::sqrt(mx * mx + my * my + mz * mz);
        moveCameraWithCollision(mx / len * CAMERA_MOVE_SPEED, my / len * CAMERA_MOVE_SPEED, mz / len * CAMERA_MOVE_SPEED);
    }
    else {
        // Even when standing still, a moving airplane or vehicle can push the camera
        resolveCameraCollision(camX, camY, camZ, -1);
    }

    float dx, dy, dz;
    lookDirection(dx, dy, dz);
    lookX = camX + dx; lookY = camY + dy; lookZ = camZ + dz;
}

void updateCamera() {
    // Free camera, or the selected airplane is away (not drawn) -> behave like the free camera
    if (cameraMode == 1 || !isAircraftVisible(followedAircraft)) {
        updateFreeCamera();
        return;
    }

    CollisionBody plane;
    getAircraftBody(followedAircraft, plane);

    if (cameraMode == 2) {
        // Chase: a point behind and above the airplane (ignoring pitch), reached smoothly
        CollisionBody level = plane;
        level.pitch = 0.0f;
        float tx, ty, tz;
        bodyLocalToWorld(level, 0.0f, 10.0f, -45.0f, tx, ty, tz);
        camX += (tx - camX) * 0.08f;
        camY += (ty - camY) * 0.08f;
        camZ += (tz - camZ) * 0.08f;
        resolveCameraCollision(camX, camY, camZ, -1);     // the chase camera cannot enter buildings either
        aimAt(plane.x, plane.y + 3.0f, plane.z);
    }
    else if (cameraMode == 3) {
        // Cockpit: just behind the windscreen, looking along the nose
        bodyLocalToWorld(plane, 0.0f, 1.6f, 11.0f, camX, camY, camZ);
        bodyLocalToWorld(plane, 0.0f, 1.2f, 60.0f, lookX, lookY, lookZ);
        float dx = lookX - camX, dy = lookY - camY, dz = lookZ - camZ;
        camYaw = std::atan2(dx, dz) / DEG2RAD;
        camPitch = std::atan2(dy, std::sqrt(dx * dx + dz * dz)) / DEG2RAD;
    }
    else if (cameraMode == 4) {
        // Control tower balcony, just outside the glass cab on the runway side
        camX = TOWER_X - 6.5f; camY = 43.0f; camZ = TOWER_Z;
        aimAt(plane.x, plane.y, plane.z);
    }
    else if (cameraMode == 5) {
        // Beside the runway near the touchdown zone
        camX = -45.0f; camY = 5.0f; camZ = -70.0f;
        aimAt(plane.x, plane.y, plane.z);
    }
}

void applyCameraView() {
    gluLookAt(camX, camY, camZ, lookX, lookY, lookZ, 0.0f, 1.0f, 0.0f);
}

void cameraMouseButton(int button, int state, int x, int y) {
    if (button == GLUT_LEFT_BUTTON) {
        mouseDragging = (state == GLUT_DOWN);
        lastMouseX = x;
        lastMouseY = y;
    }
}

void cameraMouseDrag(int x, int y) {
    if (!mouseDragging || cameraMode != 1) return;
    camYaw -= (x - lastMouseX) * 0.25f;
    camPitch -= (y - lastMouseY) * 0.25f;
    if (camPitch > 85.0f) camPitch = 85.0f;
    if (camPitch < -85.0f) camPitch = -85.0f;
    lastMouseX = x;
    lastMouseY = y;
}
