#include <cstdlib> 
#include <cmath>
#include <glut.h>
#include "globals.h"
#include "environment.h"
#include "airplane.h"
#include "structures.h"

void init() {
    glClearColor(0.53f, 0.81f, 0.98f, 1.0f); // Sky Blue Background
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_COLOR_MATERIAL);

    // Global Sun Lighting
    GLfloat lightPos[] = { 100.0f, 150.0f, 100.0f, 1.0f };
    GLfloat lightAmbient[] = { 0.3f, 0.3f, 0.35f, 1.0f };
    GLfloat lightDiffuse[] = { 0.8f, 0.8f, 0.75f, 1.0f };

    glLightfv(GL_LIGHT0, GL_POSITION, lightPos);
    glLightfv(GL_LIGHT0, GL_AMBIENT, lightAmbient);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, lightDiffuse);

    generateEnvironmentLayout();
}

void updateAnimation(int value) {
    // 1. Continuous Rotating Signal Antenna (Rotates constantly)
    antennaAngle += 2.0f;
    if (antennaAngle >= 360.0f) antennaAngle -= 360.0f;

    // 2. Propeller Rotation
    if (isPropellerSpinning) {
        propellerAngle += 15.0f;
        if (propellerAngle >= 360.0f) propellerAngle -= 360.0f;
    }

    // 3. Airplane Flight Sequence Physics
    if (isTakingOff) {
        planeZ += 0.8f;

        if (planeZ > -30.0f && planeY < 40.0f) {
            planeY += 0.25f;
            if (planePitch < 20.0f) planePitch += 0.4f;
        }

        if (planeY >= 40.0f && planePitch > 0.0f) {
            planePitch -= 0.3f;
        }

        if (planeZ > 150.0f) {
            planeZ = -100.0f;
            planeY = 2.5f;
            planePitch = 0.0f;
            isTakingOff = false;
            isPropellerSpinning = false;
        }
    }

    glutPostRedisplay();
    glutTimerFunc(16, updateAnimation, 0);
}

void display() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    // Camera Transformations
    glRotatef(camPitch, 1.0f, 0.0f, 0.0f);
    glRotatef(camYaw, 0.0f, 1.0f, 0.0f);
    glTranslatef(-camX, -camY, -camZ);

    // Grass Field Base Surface
    glColor3f(0.25f, 0.65f, 0.25f);
    glBegin(GL_QUADS);
    glNormal3f(0.0f, 1.0f, 0.0f);
    glVertex3f(-180.0f, 0.0f, -180.0f);
    glVertex3f(180.0f, 0.0f, -180.0f);
    glVertex3f(180.0f, 0.0f, 180.0f);
    glVertex3f(-180.0f, 0.0f, 180.0f);
    glEnd();

    // Runway Surface
    glColor3f(0.2f, 0.2f, 0.22f);
    glBegin(GL_QUADS);
    glNormal3f(0.0f, 1.0f, 0.0f);
    glVertex3f(-18.0f, 0.01f, -140.0f);
    glVertex3f(18.0f, 0.01f, -140.0f);
    glVertex3f(18.0f, 0.01f, 140.0f);
    glVertex3f(-18.0f, 0.01f, 140.0f);
    glEnd();

    // Render Scene Elements
    drawTerminalAccessRoad();
    drawAirportTerminal(55.0f, 0.0f, 0.0f);
    drawMaintenanceStandAndHangars();
    drawLighting();

    // Render 2 Signal Towers with Rotating Antennas
    drawSignalTower(-120.0f, -120.0f); // North-West Signal Tower
    drawSignalTower(120.0f, 120.0f);   // South-East Signal Tower

    // Render High-Mast Lamp Towers around airfield
    drawLampTower(-50.0f, -100.0f);
    drawLampTower(50.0f, -100.0f);
    drawLampTower(-50.0f, 100.0f);
    drawLampTower(50.0f, 100.0f);


    drawTallBuilding(-80.0f, 0.0f, 100.0f);

    drawLighting();

    // Render Perimeter Fence and Gates
    drawPerimeterFenceAndGates();

    // Render Environment Foliage Array
    for (int i = 0; i < NUM_ENV_OBJECTS; i++) {
        if (envObjects[i].type == 0) drawTree(envObjects[i].x, envObjects[i].z, envObjects[i].scale);
        else if (envObjects[i].type == 1) drawPineTree(envObjects[i].x, envObjects[i].z, envObjects[i].scale);
        else drawFloweredBush(envObjects[i].x, envObjects[i].z, envObjects[i].scale);
    }

     //Render Active Flight Airplane
     glPushMatrix();
     glTranslatef(planeX, planeY, planeZ);
     glRotatef(planePitch, -1.0f, 0.0f, 0.0f);
     drawAirplane();
     glPopMatrix();

    glutSwapBuffers();
}

void reshape(int w, int h) {
    if (h == 0) h = 1;
    float aspect = (float)w / (float)h;

    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(45.0, aspect, 1.0, 800.0);
}

void keyboard(unsigned char key, int x, int y) {
    float speed = 2.5f;

    switch (key) {
        // Camera Controls
    case 'w': case 'W': camZ += speed; break;
    case 's': case 'S': camZ -= speed; break;
    case 'd': case 'A': camX -= speed; break;
    case 'a': case 'D': camX += speed; break;
    case 'q': case 'Q': camY += speed; break;
    case 'e': case 'E': camY -= speed; break;
    case 'z': case 'Z': camYaw -= 3.0f; break;
    case 'x': case 'X': camYaw += 3.0f; break;


    case 'n':
        isNightMode = !isNightMode;
        glutPostRedisplay();
        break;

      
        // Interactive Toggles
    case 'l': case 'L':
        areHeadlightsOn = !areHeadlightsOn;
        break;

    case ' ':
        isPropellerSpinning = !isPropellerSpinning;
        isTakingOff = !isTakingOff;
        break;

    case 'c':
        camX = planeX;
        camY = planeY + 7.0f;  
        camZ = planeZ - 50.0f;
        camPitch = 0.0f;       
        camYaw = 180.0f;
        break;

    case 27: // ESC Key
        exit(0);
        break;
    }

    glutPostRedisplay();
}

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(1024, 768);
    glutInitWindowPosition(100, 100);
    glutCreateWindow("Airport Runway & Maintenance Stand Simulation");

    init();

    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboard);
    glutTimerFunc(0, updateAnimation, 0);

    glutMainLoop();
    return 0;
}