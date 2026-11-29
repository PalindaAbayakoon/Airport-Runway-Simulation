#include <cstdlib>
#include <cmath>
#include <cctype>
#include "globals.h"
#include "layout.h"
#include "environment.h"
#include "airplane.h"
#include "aircraft.h"
#include "vehicles.h"
#include "structures.h"
#include "textures.h"
#include "collision.h"
#include "camera.h"
#include "hud.h"

const int FRAME_MS = 16;              // ~60 frames per second

void init() {
    glClearColor(0.53f, 0.81f, 0.98f, 1.0f); // Sky Blue Background
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    glEnable(GL_NORMALIZE);            // keep normals unit length after glScalef
    glShadeModel(GL_SMOOTH);

    loadAllTextures();                 // BMP images from textures/
    generateEnvironmentLayout();       // trees, recursive terrain, clouds
    initFleet();                       // airplanes at the gates
    initVehicles();                    // ground service vehicles
    registerAirportColliders();        // record static bounding boxes + build the BVH
}

void updateAnimation(int value) {
    float dt = FRAME_MS / 1000.0f;
    animTime += dt;

    // 1. Continuous Rotating Signal Antenna and airport beacon
    antennaAngle += 2.0f;
    if (antennaAngle >= 360.0f) antennaAngle -= 360.0f;
    beaconAngle += 3.0f;
    if (beaconAngle >= 360.0f) beaconAngle -= 360.0f;

    // 2. Airplanes, vehicles, scenery
    updateFleet();
    updateVehicles();
    updateEnvironment();

    // 3. Camera (also resolves camera collisions)
    updateCamera();

    updateCollisionTimers(dt);
    if (statusTimer > 0.0f) statusTimer -= dt;

    glutPostRedisplay();
    glutTimerFunc(FRAME_MS, updateAnimation, 0);
}

void display() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    // Camera Transformation
    applyCameraView();

    // Lights are positioned in world space, so set them after the camera
    drawLighting();
    glDisable(GL_LIGHT1);       // airplane headlights are re-enabled by the followed plane
    glDisable(GL_LIGHT2);

    // Render Scene Elements
    drawFleet();                // first, so the headlight spot lights affect the scene
    drawAirportScene();
    drawVehicles();

    // Collision debug view (B key)
    drawCollisionDebug();

    // 2D overlay
    drawHUD();

    glutSwapBuffers();
}

void reshape(int w, int h) {
    if (h == 0) h = 1;
    windowWidth = w;
    windowHeight = h;
    float aspect = (float)w / (float)h;

    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(50.0, aspect, 1.0, 2500.0);
    glMatrixMode(GL_MODELVIEW);
}

void keyboard(unsigned char key, int x, int y) {
    unsigned char k = (unsigned char)tolower(key);
    keyState[k] = true;          // held keys (W A S D Q E) are handled every frame in updateCamera()

    switch (k) {
        // Camera views
    case '1': case '2': case '3': case '4': case '5':
        setCameraMode(k - '0');
        break;
    case 'f':
        cycleFollowedAircraft();
        break;
    case 'r':
        resetFreeCamera();
        break;

        // Airplane animations
    case 't':
        commandTakeoff();
        break;
    case 'l':
        commandLanding();
        break;

        // Interactive Toggles
    case 'b':
        debugDrawMode = (debugDrawMode + 1) % 3;
        break;
    case 'n':
        isNightMode = !isNightMode;
        break;
    case 'h':
        areHeadlightsOn = !areHeadlightsOn;
        break;
    case 'i':
        showHelp = !showHelp;
        break;

    case 27: // ESC Key
        exit(0);
        break;
    }

    glutPostRedisplay();
}

void keyboardUp(unsigned char key, int x, int y) {
    keyState[(unsigned char)tolower(key)] = false;
}

void specialKey(int key, int x, int y) {
    // F1-F4 select an airplane
    if (key >= GLUT_KEY_F1 && key <= GLUT_KEY_F4) selectAircraft(key - GLUT_KEY_F1);
    if (key == GLUT_KEY_LEFT) specialKeyState[0] = true;
    if (key == GLUT_KEY_RIGHT) specialKeyState[1] = true;
    if (key == GLUT_KEY_UP) specialKeyState[2] = true;
    if (key == GLUT_KEY_DOWN) specialKeyState[3] = true;
}

void specialKeyUp(int key, int x, int y) {
    if (key == GLUT_KEY_LEFT) specialKeyState[0] = false;
    if (key == GLUT_KEY_RIGHT) specialKeyState[1] = false;
    if (key == GLUT_KEY_UP) specialKeyState[2] = false;
    if (key == GLUT_KEY_DOWN) specialKeyState[3] = false;
}

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(windowWidth, windowHeight);
    glutInitWindowPosition(80, 60);
    glutCreateWindow("Airport Runway Simulation - CSC3081");

    init();

    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboard);
    glutKeyboardUpFunc(keyboardUp);
    glutSpecialFunc(specialKey);
    glutSpecialUpFunc(specialKeyUp);
    glutIgnoreKeyRepeat(1);
    glutMouseFunc(cameraMouseButton);
    glutMotionFunc(cameraMouseDrag);
    glutTimerFunc(0, updateAnimation, 0);

    glutMainLoop();
    return 0;
}
