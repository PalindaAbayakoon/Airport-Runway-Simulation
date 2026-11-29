#include "airplane.h"
#include "globals.h"

void drawAirplane() {
    glPushMatrix();
    glRotatef(180.0f, 0.0f, 1.0f, 0.0f);

    // Plain body
    glColor3f(0.85f, 0.85f, 0.85f);
    glPushMatrix();
    glScalef(1.2f, 1.2f, 6.0f);
    glutSolidSphere(2.0, 16, 16);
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

    // Main Wings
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
    glEnd();

    // Wing Stripes
    glColor3f(0.9f, 0.08f, 0.08f);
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

    // Jet Engines
    glColor3f(0.2f, 0.2f, 0.2f);
    float engineSides[2] = { -5.0f, 5.0f };
    for (int i = 0; i < 2; i++) {
        glPushMatrix();
        glTranslatef(engineSides[i], -0.8f, -0.5f);
        glScalef(0.6f, 0.6f, 2.5f);
        glutSolidSphere(1.0, 10, 10);
        glPopMatrix();
    }

    // Headlight Spotlights & Cones
    float wingLightX[2] = { -3.2f, 3.2f };
    float wingLightY = 0.0f;
    float wingLightZ = -30.0f;

    if (areHeadlightsOn) {
        glDisable(GL_LIGHTING);
        glColor4f(1.0f, 1.0f, 0.8f, 0.35f);

        for (int i = 0; i < 2; i++) {
            glPushMatrix();
            glTranslatef(wingLightX[i], wingLightY, wingLightZ);
            glutSolidCone(4.5, 30.0, 16, 1);
            glPopMatrix();
        }

        glEnable(GL_LIGHTING);
    }

    if (areHeadlightsOn) {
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
    else {
        glDisable(GL_LIGHT1);
        glDisable(GL_LIGHT2);
    }

    // Vertical Tail Fin
    float finThick = 0.285f;
    glColor3f(1.0f, 0.1f, 0.1f);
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
    glRotatef(propellerAngle, 0.0f, 0.0f, 1.0f);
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