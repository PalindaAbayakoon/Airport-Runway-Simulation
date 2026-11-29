#include "airplane.h"
#include "globals.h"
#include <cmath>

// Livery colours (tail fin / wing stripe)
static const float liveryColors[4][3] = {
    { 0.90f, 0.08f, 0.08f },   // red
    { 0.10f, 0.30f, 0.85f },   // blue
    { 0.05f, 0.60f, 0.30f },   // green
    { 0.95f, 0.55f, 0.05f },   // orange
};

static void drawWheel(float x, float y, float z) {
    glColor3f(0.08f, 0.08f, 0.08f);
    glPushMatrix();
    glTranslatef(x, y, z);
    glRotatef(90.0f, 0.0f, 1.0f, 0.0f);
    glutSolidTorus(0.22, 0.42, 8, 12);
    glPopMatrix();
}

static void drawGearLeg(float x, float z, int wheelsAcross) {
    // Strut from the fuselage down to the wheel axle
    glColor3f(0.6f, 0.6f, 0.62f);
    glPushMatrix();
    glTranslatef(x, -2.6f, z);
    glScalef(0.25f, 1.6f, 0.25f);
    glutSolidCube(1.0);
    glPopMatrix();
    if (wheelsAcross == 1) drawWheel(x, -3.4f, z);
    else {
        drawWheel(x - 0.35f, -3.4f, z);
        drawWheel(x + 0.35f, -3.4f, z);
    }
}

void drawAirplane(float propAngle, bool gearDown, bool headlights, int livery, bool enginesOn) {
    const float* accent = liveryColors[livery % 4];

    glPushMatrix();
    glRotatef(180.0f, 0.0f, 1.0f, 0.0f);   // the model below is built with its nose at -Z

    // Plain body
    glColor3f(0.92f, 0.92f, 0.94f);
    glPushMatrix();
    glScalef(1.2f, 1.2f, 6.0f);
    glutSolidSphere(2.0, 20, 20);
    glPopMatrix();

    // Cockpit Windows
    glColor3f(0.08f, 0.10f, 0.14f);
    glBegin(GL_QUADS);
    glNormal3f(-0.27f, 0.57f, -0.75f);
    glVertex3f(-0.05f, 1.90f, -8.85f);
    glVertex3f(-0.05f, 1.17f, -11.15f);
    glVertex3f(-1.07f, 0.87f, -10.15f);
    glVertex3f(-1.12f, 1.57f, -8.30f);

    glNormal3f(0.27f, 0.57f, -0.75f);
    glVertex3f(0.05f, 1.90f, -8.85f);
    glVertex3f(1.12f, 1.57f, -8.30f);
    glVertex3f(1.07f, 0.87f, -10.15f);
    glVertex3f(0.05f, 1.17f, -11.15f);
    glEnd();

    // Passenger cabin windows: placed on the ellipsoid surface x = 2.4*sqrt(1 - (y/2.4)^2 - (z/12)^2)
    glColor3f(0.10f, 0.12f, 0.18f);
    float wy = 0.7f;
    for (float wz = -7.0f; wz <= 6.0f; wz += 1.0f) {
        float inside = 1.0f - (wy / 2.4f) * (wy / 2.4f) - (wz / 12.0f) * (wz / 12.0f);
        float wx = 2.4f * std::sqrt(inside) + 0.02f;
        for (int side = -1; side <= 1; side += 2) {
            glBegin(GL_QUADS);
            glNormal3f((float)side, 0.0f, 0.0f);
            glVertex3f(side * wx, wy - 0.22f, wz - 0.25f);
            glVertex3f(side * wx, wy - 0.22f, wz + 0.25f);
            glVertex3f(side * wx, wy + 0.22f, wz + 0.25f);
            glVertex3f(side * wx, wy + 0.22f, wz - 0.25f);
            glEnd();
        }
    }

    // Cheat line (livery stripe) along the fuselage
    glColor3fv(accent);
    for (int side = -1; side <= 1; side += 2) {
        glBegin(GL_QUAD_STRIP);
        glNormal3f((float)side, 0.0f, 0.0f);
        for (float sz = -9.0f; sz <= 9.0f; sz += 1.0f) {
            float y1 = -0.1f, y2 = 0.2f;
            float x1 = 2.4f * std::sqrt(std::fmax(0.0f, 1.0f - (y1 / 2.4f) * (y1 / 2.4f) - (sz / 12.0f) * (sz / 12.0f))) + 0.03f;
            glVertex3f(side * x1, y1, sz);
            glVertex3f(side * x1, y2, sz);
        }
        glEnd();
    }

    // Main Wings (top and bottom faces)
    glColor3f(1.0f, 1.0f, 1.0f);
    glBegin(GL_QUADS);
    glNormal3f(0.0f, 1.0f, 0.0f);
    glVertex3f(-14.0f, 0.0f, 1.0f);
    glVertex3f(-2.0f, 0.0f, -2.0f);
    glVertex3f(-2.0f, 0.0f, 2.0f);
    glVertex3f(-12.0f, 0.0f, 3.0f);

    glVertex3f(2.0f, 0.0f, -2.0f);
    glVertex3f(14.0f, 0.0f, 1.0f);
    glVertex3f(12.0f, 0.0f, 3.0f);
    glVertex3f(2.0f, 0.0f, 2.0f);

    glNormal3f(0.0f, -1.0f, 0.0f);
    glVertex3f(-14.0f, -0.02f, 1.0f);
    glVertex3f(-12.0f, -0.02f, 3.0f);
    glVertex3f(-2.0f, -0.02f, 2.0f);
    glVertex3f(-2.0f, -0.02f, -2.0f);

    glVertex3f(2.0f, -0.02f, -2.0f);
    glVertex3f(2.0f, -0.02f, 2.0f);
    glVertex3f(12.0f, -0.02f, 3.0f);
    glVertex3f(14.0f, -0.02f, 1.0f);
    glEnd();

    // Wing Stripes
    glColor3fv(accent);
    glBegin(GL_QUADS);
    glNormal3f(0.0f, 1.0f, 0.0f);
    glVertex3f(-13.8f, 0.02f, 0.65f);
    glVertex3f(-2.2f, 0.02f, -2.25f);
    glVertex3f(-2.2f, 0.02f, -1.35f);
    glVertex3f(-13.5f, 0.02f, 1.45f);

    glVertex3f(2.2f, 0.02f, -2.25f);
    glVertex3f(13.8f, 0.02f, 0.65f);
    glVertex3f(13.5f, 0.02f, 1.45f);
    glVertex3f(2.2f, 0.02f, -1.35f);
    glEnd();

    // Jet Engines with a dark intake ring
    float engineSides[2] = { -5.0f, 5.0f };
    for (int i = 0; i < 2; i++) {
        glColor3f(0.75f, 0.76f, 0.80f);
        glPushMatrix();
        glTranslatef(engineSides[i], -0.8f, -0.5f);
        glScalef(0.6f, 0.6f, 2.5f);
        glutSolidSphere(1.0, 14, 14);
        glPopMatrix();
        glColor3f(0.1f, 0.1f, 0.1f);
        glPushMatrix();
        glTranslatef(engineSides[i], -0.8f, -2.2f);
        glutSolidTorus(0.12, 0.42, 6, 14);
        glPopMatrix();
    }

    // Landing gear (nose gear at the front, two main gears under the wings)
    if (gearDown) {
        drawGearLeg(0.0f, -8.0f, 1);
        drawGearLeg(-2.2f, 1.0f, 2);
        drawGearLeg(2.2f, 1.0f, 2);
    }

    // Navigation lights: red on the left wing tip, green on the right
    // (the model is rotated 180 degrees, so the left wing is at -X here)
    glDisable(GL_LIGHTING);
    glColor3f(1.0f, 0.1f, 0.1f);
    glPushMatrix(); glTranslatef(-14.0f, 0.1f, 1.0f); glutSolidSphere(0.25, 6, 6); glPopMatrix();
    glColor3f(0.1f, 1.0f, 0.2f);
    glPushMatrix(); glTranslatef(14.0f, 0.1f, 1.0f); glutSolidSphere(0.25, 6, 6); glPopMatrix();
    // Red anti-collision beacon blinks when the engines are running
    if (enginesOn && std::fmod(animTime, 1.0f) < 0.15f) {
        glColor3f(1.0f, 0.0f, 0.0f);
        glPushMatrix(); glTranslatef(0.0f, 2.5f, 0.0f); glutSolidSphere(0.35, 8, 8); glPopMatrix();
        glPushMatrix(); glTranslatef(0.0f, -2.5f, 0.0f); glutSolidSphere(0.35, 8, 8); glPopMatrix();
    }
    glEnable(GL_LIGHTING);

    // Headlight Spotlights & Cones
    float wingLightX[2] = { -3.2f, 3.2f };
    if (headlights) {
        glDisable(GL_LIGHTING);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        glColor4f(1.0f, 1.0f, 0.8f, 0.25f);
        for (int i = 0; i < 2; i++) {
            glPushMatrix();
            glTranslatef(wingLightX[i], 0.0f, -30.0f);
            glutSolidCone(4.5, 30.0, 16, 1);
            glPopMatrix();
        }
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        glEnable(GL_LIGHTING);

        glEnable(GL_LIGHT1);
        glEnable(GL_LIGHT2);
        GLfloat spotDir[] = { 0.0f, -0.1f, -1.0f };
        GLfloat lightColor[] = { 1.5f, 1.5f, 1.2f, 1.0f };

        GLfloat lightPos1[] = { -3.2f, -0.2f, -1.2f, 1.0f };
        glLightfv(GL_LIGHT1, GL_POSITION, lightPos1);
        glLightfv(GL_LIGHT1, GL_SPOT_DIRECTION, spotDir);
        glLightf(GL_LIGHT1, GL_SPOT_CUTOFF, 30.0f);
        glLightfv(GL_LIGHT1, GL_DIFFUSE, lightColor);

        GLfloat lightPos2[] = { 3.2f, -0.2f, -1.2f, 1.0f };
        glLightfv(GL_LIGHT2, GL_POSITION, lightPos2);
        glLightfv(GL_LIGHT2, GL_SPOT_DIRECTION, spotDir);
        glLightf(GL_LIGHT2, GL_SPOT_CUTOFF, 30.0f);
        glLightfv(GL_LIGHT2, GL_DIFFUSE, lightColor);
    }

    // Vertical Tail Fin
    float finThick = 0.285f;
    glColor3fv(accent);
    glBegin(GL_TRIANGLES);
    glNormal3f(1.0f, 0.2f, 0.0f);
    glVertex3f(finThick, 0.0f, 7.5f);
    glVertex3f(finThick, 5.2f, 11.0f);
    glVertex3f(finThick, 0.0f, 11.5f);

    glNormal3f(-1.0f, 0.2f, 0.0f);
    glVertex3f(-finThick, 0.0f, 7.5f);
    glVertex3f(-finThick, 0.0f, 11.5f);
    glVertex3f(-finThick, 5.2f, 11.0f);
    glEnd();

    glBegin(GL_QUADS);
    glNormal3f(0.0f, 0.8f, -0.6f);
    glVertex3f(-finThick, 0.0f, 7.5f);
    glVertex3f(finThick, 0.0f, 7.5f);
    glVertex3f(finThick, 5.2f, 11.0f);
    glVertex3f(-finThick, 5.2f, 11.0f);

    glNormal3f(0.0f, 0.0f, 1.0f);
    glVertex3f(-finThick, 5.2f, 11.0f);
    glVertex3f(finThick, 5.2f, 11.0f);
    glVertex3f(finThick, 0.0f, 11.5f);
    glVertex3f(-finThick, 0.0f, 11.5f);
    glEnd();

    // Horizontal Stabilizers
    glColor3f(0.95f, 0.95f, 0.95f);

    glBegin(GL_QUADS);
    glNormal3f(0.0f, 1.0f, 0.0f);
    glVertex3f(-1.0f, 0.2f, 8.2f);
    glVertex3f(-6.2f, 0.2f, 9.5f);
    glVertex3f(-5.2f, 0.2f, 11.8f);
    glVertex3f(-1.0f, 0.2f, 11.0f);

    glNormal3f(0.0f, -1.0f, 0.0f);
    glVertex3f(-1.0f, 0.0f, 8.2f);
    glVertex3f(-1.0f, 0.0f, 11.0f);
    glVertex3f(-5.2f, 0.0f, 11.8f);
    glVertex3f(-6.2f, 0.0f, 9.5f);
    glEnd();

    glBegin(GL_QUADS);
    glNormal3f(0.0f, 1.0f, 0.0f);
    glVertex3f(1.0f, 0.2f, 8.2f);
    glVertex3f(1.0f, 0.2f, 11.0f);
    glVertex3f(5.2f, 0.2f, 11.8f);
    glVertex3f(6.2f, 0.2f, 9.5f);

    glNormal3f(0.0f, -1.0f, 0.0f);
    glVertex3f(1.0f, 0.0f, 8.2f);
    glVertex3f(6.2f, 0.0f, 9.5f);
    glVertex3f(5.2f, 0.0f, 11.8f);
    glVertex3f(1.0f, 0.0f, 11.0f);
    glEnd();

    // Propeller
    glColor3f(0.5f, 0.0f, 0.0f);
    glPushMatrix();
    glTranslatef(0.0f, 0.0f, -12.0f);
    glRotatef(propAngle, 0.0f, 0.0f, 1.0f);
    glPushMatrix();
    glScalef(4.0f, 0.3f, 0.1f);
    glutSolidCube(1.0);
    glPopMatrix();
    glPushMatrix();
    glScalef(0.3f, 4.0f, 0.1f);
    glutSolidCube(1.0);
    glPopMatrix();
    glPopMatrix();

    glPopMatrix();
}
