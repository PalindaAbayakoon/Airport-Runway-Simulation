#include "environment.h"
#include "globals.h"
#include "airplane.h"
#include "structures.h"
#include <cmath>
#include <cstdlib>

void generateEnvironmentLayout() {
    srand(12345);
    for (int i = 0; i < NUM_ENV_OBJECTS; i++) {
        float x = ((float)rand() / RAND_MAX) * 360.0f - 180.0f;
        float z = ((float)rand() / RAND_MAX) * 360.0f - 180.0f;

       
        if (std::abs(x) < 45.0f && std::abs(z) < 140.0f) {
            if (x >= 0) x += 45.0f;
            else x -= 45.0f;
        }

        if (x > -110.0f && x < -35.0f && std::abs(z) < 80.0f) {
            x -= 40.0f; 
        }

        int type = rand() % 3;
        float scale = 0.8f + (((float)rand() / RAND_MAX) * 0.5f);

        envObjects[i].x = x;
        envObjects[i].z = z;
        envObjects[i].type = type;
        envObjects[i].scale = scale;
    }
}

GLuint createCheckerboardTexture() {
    const int texWidth = 64;
    const int texHeight = 64;
    GLubyte checkImage[texHeight][texWidth][4];

    for (int i = 0; i < texHeight; i++) {
        for (int j = 0; j < texWidth; j++) {
            int c = ((((i & 0x8) == 0) ^ ((j & 0x8) == 0))) * 255;
            checkImage[i][j][0] = (GLubyte)c;
            checkImage[i][j][1] = (GLubyte)c;
            checkImage[i][j][2] = (GLubyte)c;
            checkImage[i][j][3] = (GLubyte)255;
        }
    }

    GLuint texID;
    glGenTextures(1, &texID);
    glBindTexture(GL_TEXTURE_2D, texID);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, texWidth, texHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, checkImage);

    return texID;
}

void drawTree(float x, float z, float scale) {
    glPushMatrix();
    glTranslatef(x, 0.0f, z);
    glScalef(scale, scale, scale);

    // Trunk
    glColor3f(0.40f, 0.22f, 0.08f);
    glPushMatrix();
    glTranslatef(0.0f, 2.0f, 0.0f);
    glScalef(0.6f, 4.0f, 0.6f);
    glutSolidCube(1.0);
    glPopMatrix();

    // Canopy
    glColor3f(0.12f, 0.50f, 0.16f);
    glPushMatrix();
    glTranslatef(0.0f, 4.0f, 0.0f);
    glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
    glutSolidCone(2.5, 5.0, 10, 10);
    glPopMatrix();

    glPushMatrix();
    glTranslatef(0.0f, 6.0f, 0.0f);
    glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
    glutSolidCone(2.0, 4.0, 10, 10);
    glPopMatrix();

    glPopMatrix();
}

void drawPineTree(float x, float z, float scale) {
    glPushMatrix();
    glTranslatef(x, 0.0f, z);
    glScalef(scale, scale, scale);

    // Slim Trunk
    glColor3f(0.32f, 0.18f, 0.05f);
    glPushMatrix();
    glTranslatef(0.0f, 2.5f, 0.0f);
    glScalef(0.4f, 5.0f, 0.4f);
    glutSolidCube(1.0);
    glPopMatrix();

    // Foliage Tiers
    glColor3f(0.05f, 0.35f, 0.12f);
    for (int i = 0; i < 3; i++) {
        glPushMatrix();
        glTranslatef(0.0f, 4.0f + (i * 2.2f), 0.0f);
        glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
        glutSolidCone(2.2f - (i * 0.4f), 4.5f, 10, 10);
        glPopMatrix();
    }

    glPopMatrix();
}

void drawFloweredBush(float x, float z, float scale) {
    glPushMatrix();
    glTranslatef(x, 0.0f, z);
    glScalef(scale, scale, scale);

    // Foliage Body
    glColor3f(0.20f, 0.60f, 0.20f);
    glPushMatrix();
    glTranslatef(0.0f, 1.0f, 0.0f);
    glutSolidSphere(1.5, 10, 10);
    glPopMatrix();

    // Small Flowers
    for (int i = 0; i < 6; i++) {
        float angle = i * (3.14159f / 3.0f);
        float fx = 1.1f * cos(angle);
        float fz = 1.1f * sin(angle);

        if (i % 2 == 0) glColor3f(0.95f, 0.20f, 0.20f);
        else glColor3f(0.95f, 0.85f, 0.10f);

        glPushMatrix();
        glTranslatef(fx, 1.3f, fz);
        glutSolidSphere(0.3, 6, 6);
        glPopMatrix();
    }

    glPopMatrix();
}

void drawControlTower(float x, float y, float z) {
    glPushMatrix();
    glTranslatef(x, y, z);

    // Tower Body Shaft
    glColor3f(0.88f, 0.87f, 0.83f);
    glPushMatrix();
    glTranslatef(0.0f, 20.0f, 0.0f);
    glScalef(6.0f, 40.0f, 6.0f);
    glutSolidCube(1.0);
    glPopMatrix();

    // Tower Accent Stripe
    glColor3f(0.15f, 0.2f, 0.25f);
    glPushMatrix();
    glTranslatef(-3.1f, 20.0f, 0.0f);
    glScalef(0.2f, 38.0f, 2.5f);
    glutSolidCube(1.0);
    glPopMatrix();

    // TOWER BODY WINDOWS 
    if (isNightMode) {
        glDisable(GL_LIGHTING);        
        glColor3f(0.4f, 0.85f, 1.0f);    
    }
    else {
        glEnable(GL_LIGHTING);          
        glColor3f(0.15f, 0.30f, 0.45f);  
    }

    float winSize = 0.6f;
    float startY = 6.0f;
    float endY = 34.0f;
    float spacingY = 3.5f;

    //  windows ontower body 
    for (float wy = startY; wy <= endY; wy += spacingY) {
        for (float offset = -1.5f; offset <= 1.5f; offset += 3.0f) {
            
            glPushMatrix();
            glTranslatef(offset, wy, 3.05f);
            glScalef(winSize, winSize, 0.1f);
            glutSolidCube(1.0);
            glPopMatrix();

            
            glPushMatrix();
            glTranslatef(offset, wy, -3.05f);
            glScalef(winSize, winSize, 0.1f);
            glutSolidCube(1.0);
            glPopMatrix();

            
            glPushMatrix();
            glTranslatef(3.05f, wy, offset);
            glScalef(0.1f, winSize, winSize);
            glutSolidCube(1.0);
            glPopMatrix();

            
            if (offset > 0.0f) {
                glPushMatrix();
                glTranslatef(-3.05f, wy, offset);
                glScalef(0.1f, winSize, winSize);
                glutSolidCube(1.0);
                glPopMatrix();
            }
        }
    }
    glEnable(GL_LIGHTING);

    
    glColor3f(0.85f, 0.85f, 0.85f);
    glPushMatrix();
    glTranslatef(0.0f, 40.5f, 0.0f);
    glScalef(8.5f, 1.0f, 8.5f);
    glutSolidCube(1.0);
    glPopMatrix();

    
    glColor3f(0.2f, 0.45f, 0.55f);
    glPushMatrix();
    glTranslatef(0.0f, 41.5f, 0.0f);
    glRotatef(-90, 1.0, 0.0, 0.0);
    glutSolidCone(5.0, 6.0, 8, 4);
    glPopMatrix();

    glPopMatrix();
}
void drawTallBuilding(float x, float y, float z) {
    glPushMatrix();
    glTranslatef(x, y, z);

    // Main Concrete Skyscraper Body
    glColor3f(0.25f, 0.27f, 0.30f);
    glPushMatrix();
    glTranslatef(0.0f, 30.0f, 0.0f);
    glScalef(18.0f, 60.0f, 18.0f);
    glutSolidCube(1.0);
    glPopMatrix();

    // Small Square Windows Grid
    glDisable(GL_LIGHTING);
    glColor3f(0.95f, 0.90f, 0.50f); // Warm glowing window color

    float windowSize = 1.0f;
    float startY = 8.0f;
    float endY = 54.0f;
    float spacingY = 4.0f;
    float spacingOffset = 4.0f;

    // Render windows across all 4 exterior faces
    for (float wy = startY; wy <= endY; wy += spacingY) {
        for (float offset = -5.0f; offset <= 5.0f; offset += spacingOffset) {
            // Front Face
            glPushMatrix();
            glTranslatef(offset, wy, 9.1f);
            glScalef(windowSize, windowSize, 0.1f);
            glutSolidCube(1.0);
            glPopMatrix();

            // Back Face
            glPushMatrix();
            glTranslatef(offset, wy, -9.1f);
            glScalef(windowSize, windowSize, 0.1f);
            glutSolidCube(1.0);
            glPopMatrix();

            // Right Face
            glPushMatrix();
            glTranslatef(9.1f, wy, offset);
            glScalef(0.1f, windowSize, windowSize);
            glutSolidCube(1.0);
            glPopMatrix();

            // Left Face
            glPushMatrix();
            glTranslatef(-9.1f, wy, offset);
            glScalef(0.1f, windowSize, windowSize);
            glutSolidCube(1.0);
            glPopMatrix();
        }
    }
    glEnable(GL_LIGHTING);

 

    glPopMatrix();
}

void drawAirportTerminal(float x, float y, float z) {
    glPushMatrix();
    glTranslatef(x, y, z);
    glRotatef(-90.0f, 0.0f, 1.0f, 0.0f);

    // Terminal Block 1
    glColor3f(0.82f, 0.77f, 0.65f);
    glPushMatrix();
    glTranslatef(-22.0f, 6.0f, 0.0f);
    glScalef(12.0f, 12.0f, 18.0f);
    glutSolidCube(1.0);
    glPopMatrix();

    // Terminal Block 2
    glPushMatrix();
    glTranslatef(10.0f, 5.0f, 0.0f);
    glScalef(8.0f, 10.0f, 18.0f);
    glutSolidCube(1.0);
    glPopMatrix();

    // Central Glass Structures
    glColor3f(0.25f, 0.42f, 0.5f);
    glPushMatrix();
    glTranslatef(-7.0f, 6.5f, 0.5f);
    glScalef(18.0f, 11.0f, 17.0f);
    glutSolidCube(1.0);
    glPopMatrix();

    glPushMatrix();
    glTranslatef(20.0f, 5.5f, 0.5f);
    glScalef(12.0f, 9.0f, 17.0f);
    glutSolidCube(1.0);
    glPopMatrix();

    // Roof Louvers / Slat Frames
    glColor3f(0.12f, 0.12f, 0.14f);
    for (float h = 12.5f; h <= 17.0f; h += 0.9f) {
        glPushMatrix();
        glTranslatef(-7.0f, h, 0.5f);
        glScalef(18.5f, 0.3f, 17.5f);
        glutSolidCube(1.0);
        glPopMatrix();

        glPushMatrix();
        glTranslatef(20.0f, h - 2.0f, 0.5f);
        glScalef(12.5f, 0.3f, 17.5f);
        glutSolidCube(1.0);
        glPopMatrix();
    }

    // Canopy Overhang
    glColor3f(0.2f, 0.22f, 0.25f);
    glPushMatrix();
    glTranslatef(2.0f, 4.5f, 12.0f);
    glScalef(48.0f, 1.2f, 10.0f);
    glutSolidCube(1.0);
    glPopMatrix();

    // Support Pillars
    glColor3f(0.15f, 0.15f, 0.15f);
    for (float px = -18.0f; px <= 22.0f; px += 10.0f) {
        glPushMatrix();
        glTranslatef(px, 2.0f, 16.0f);
        glScalef(0.8f, 4.0f, 0.8f);
        glutSolidCube(1.0);
        glPopMatrix();
    }

    // SQUARE WINDOWS 
    if (isNightMode) {
        glDisable(GL_LIGHTING);      
        glColor3f(0.4f, 0.85f, 1.0f); 
    }
    else {
        glEnable(GL_LIGHTING);       
        glColor3f(0.15f, 0.30f, 0.45f); 
    }

    float winSize = 0.8f;

    // 1. Windows on Main Terminal Front 
    for (float wy = 3.0f; wy <= 10.0f; wy += 2.5f) {
        for (float wx = -14.0f; wx <= 0.0f; wx += 2.5f) {
            glPushMatrix();
            glTranslatef(wx, wy, 9.1f);
            glScalef(winSize, winSize, 0.1f);
            glutSolidCube(1.0);
            glPopMatrix();
        }
    }

    // 2. Windows on Secondary Terminal Front 
    for (float wy = 3.0f; wy <= 8.0f; wy += 2.5f) {
        for (float wx = 16.0f; wx <= 24.0f; wx += 2.5f) {
            glPushMatrix();
            glTranslatef(wx, wy, 9.1f);
            glScalef(winSize, winSize, 0.1f);
            glutSolidCube(1.0);
            glPopMatrix();
        }
    }

    // 3. Windows on Left Wing 
    for (float wy = 3.0f; wy <= 9.0f; wy += 3.0f) {
        for (float wx = -26.0f; wx <= -18.0f; wx += 3.0f) {
            glPushMatrix();
            glTranslatef(wx, wy, 9.1f);
            glScalef(winSize, winSize, 0.1f);
            glutSolidCube(1.0);
            glPopMatrix();
        }
    }

   
    glEnable(GL_LIGHTING);

    drawControlTower(32.0f, 0.0f, -2.0f);
    glPopMatrix();
}

void drawHangarBay(float width, float depth, float height) {
    int slices = 20;
    float radius = width / 2.0f;

    // Arched Roof Outer Surface
    glColor3f(0.55f, 0.58f, 0.62f);
    glBegin(GL_QUAD_STRIP);
    for (int i = 0; i <= slices; i++) {
        float theta = (3.14159f * i) / slices;
        float x = radius * cos(theta);
        float y = radius * sin(theta) + height;

        glNormal3f(cos(theta), sin(theta), 0.0f);
        glVertex3f(x, y, -depth / 2.0f);
        glVertex3f(x, y, depth / 2.0f);
    }
    glEnd();

    // Back Wall
    glColor3f(0.40f, 0.42f, 0.45f);
    glBegin(GL_POLYGON);
    glNormal3f(0.0f, 0.0f, -1.0f);
    for (int i = 0; i <= slices; i++) {
        float theta = (3.14159f * i) / slices;
        float x = radius * cos(theta);
        float y = radius * sin(theta) + height;
        glVertex3f(x, y, -depth / 2.0f);
    }
    glVertex3f(-radius, 0.0f, -depth / 2.0f);
    glVertex3f(radius, 0.0f, -depth / 2.0f);
    glEnd();
}

void drawMaintenanceStandAndHangars() {
    float apronX = -70.0f;
    float apronZ = 0.0f;

    // Concrete Maintenance Apron
    glColor3f(0.40f, 0.42f, 0.44f);
    glBegin(GL_QUADS);
    glNormal3f(0.0f, 1.0f, 0.0f);
    glVertex3f(apronX - 30.0f, 0.02f, apronZ - 70.0f);
    glVertex3f(apronX + 30.0f, 0.02f, apronZ - 70.0f);
    glVertex3f(apronX + 30.0f, 0.02f, apronZ + 70.0f);
    glVertex3f(apronX - 30.0f, 0.02f, apronZ + 70.0f);
    glEnd();

    // 3 Arched Hangars Side by Side
    float hangarZ_Start = -40.0f;
    float hangarSpacing = 40.0f;

    for (int i = 0; i < 3; i++) {
        glPushMatrix();
        glTranslatef(apronX - 10.0f, 0.0f, hangarZ_Start + (i * hangarSpacing));
        glRotatef(90.0f, 0.0f, 1.0f, 0.0f);
        drawHangarBay(22.0f, 30.0f, 4.0f);
        glPopMatrix();
    }

    // Static Parked Airplanes on Maintenance Apron
    float parkX = apronX + 10.0f;
    float parkZ_Start = -45.0f;
    float parkZ_Spacing = 30.0f;

    for (int i = 0; i < 4; i++) {
        glPushMatrix();
        glTranslatef(parkX, 2.5f, parkZ_Start + (i * parkZ_Spacing));
        glRotatef(-45.0f, 0.0f, 1.0f, 0.0f);
        drawAirplane();
        glPopMatrix();
        
    }
}

void drawTerminalAccessRoad() {
    glColor3f(0.18f, 0.18f, 0.2f);
    glBegin(GL_QUADS);
    glNormal3f(0.0f, 1.0f, 0.0f);
    glVertex3f(67.0f, 0.002f, 2.0f);
    glVertex3f(150.0f, 0.002f, 2.0f);
    glVertex3f(150.0f, 0.002f, -6.0f);
    glVertex3f(67.0f, 0.002f, -6.0f);
    glEnd();

    glColor3f(0.9f, 0.9f, 0.9f);
    for (float x = 75.0f; x <= 145.0f; x += 12.0f) {
        glBegin(GL_QUADS);
        glVertex3f(x - 3.0f, 0.008f, -1.7f);
        glVertex3f(x + 3.0f, 0.008f, -1.7f);
        glVertex3f(x + 3.0f, 0.008f, -2.3f);
        glVertex3f(x - 3.0f, 0.008f, -2.3f);
        glEnd();
    }
}
void drawLighting() {
    if (!isNightMode) {
        // --- DAY TIME LIGHTING ---
        glClearColor(0.53f, 0.81f, 0.92f, 1.0f); // Bright blue sky

        GLfloat lightPos[] = { 100.0f, 200.0f, 100.0f, 1.0f }; // High Sun
        GLfloat lightAmbient[] = { 0.4f, 0.4f, 0.4f, 1.0f };
        GLfloat lightDiffuse[] = { 0.9f, 0.9f, 0.8f, 1.0f };

        glLightfv(GL_LIGHT0, GL_POSITION, lightPos);
        glLightfv(GL_LIGHT0, GL_AMBIENT, lightAmbient);
        glLightfv(GL_LIGHT0, GL_DIFFUSE, lightDiffuse);
    }
    else {
        // --- NIGHT TIME LIGHTING ---
        glClearColor(0.02f, 0.02f, 0.08f, 1.0f); // Dark night sky

        GLfloat lightPos[] = { -100.0f, 150.0f, -100.0f, 1.0f }; // Low Moon
        GLfloat lightAmbient[] = { 0.08f, 0.08f, 0.15f, 1.0f };  // Dim cool ambient light
        GLfloat lightDiffuse[] = { 0.2f, 0.25f, 0.4f, 1.0f };    // Soft blue moonlight

        glLightfv(GL_LIGHT0, GL_POSITION, lightPos);
        glLightfv(GL_LIGHT0, GL_AMBIENT, lightAmbient);
        glLightfv(GL_LIGHT0, GL_DIFFUSE, lightDiffuse);
    }

    glEnable(GL_LIGHT0);
    glEnable(GL_LIGHTING);
}


void drawSignalTower(float x, float z) {
    glPushMatrix();
    glTranslatef(x, 0.0f, z);

    // Lattice Tower Structure (Truss)
    glColor3f(0.7f, 0.15f, 0.15f); // Red/White Aviation Color Scheme
    
    // Main Vertical Posts
    float postOffset = 1.5f;
    float towerHeight = 35.0f;
    
    glLineWidth(2.5f);
    glBegin(GL_LINES);
    // Legs
    glVertex3f(-postOffset, 0.0f, -postOffset); glVertex3f(-0.5f, towerHeight, -0.5f);
    glVertex3f(postOffset, 0.0f, -postOffset);  glVertex3f(0.5f, towerHeight, -0.5f);
    glVertex3f(postOffset, 0.0f, postOffset);   glVertex3f(0.5f, towerHeight, 0.5f);
    glVertex3f(-postOffset, 0.0f, postOffset);  glVertex3f(-0.5f, towerHeight, 0.5f);

    // Cross-bracing Along Tower Height
    for (float h = 0.0f; h < towerHeight; h += 5.0f) {
        float w1 = postOffset * (1.0f - (h / towerHeight));
        float w2 = postOffset * (1.0f - ((h + 5.0f) / towerHeight));

        glVertex3f(-w1, h, -w1); glVertex3f(w2, h + 5.0f, -w2);
        glVertex3f(w1, h, -w1);  glVertex3f(-w2, h + 5.0f, -w2);
        glVertex3f(-w1, h, w1);  glVertex3f(w2, h + 5.0f, w2);
        glVertex3f(w1, h, w1);   glVertex3f(-w2, h + 5.0f, w2);
    }
    glEnd();
    glLineWidth(1.0f);

    // Top Equipment Platform
    glColor3f(0.3f, 0.3f, 0.3f);
    glPushMatrix();
    glTranslatef(0.0f, towerHeight, 0.0f);
    glScalef(3.0f, 0.4f, 3.0f);
    glutSolidCube(1.0);
    glPopMatrix();

    // Rotating Radar Dish / Antenna Assembly
    glPushMatrix();
    glTranslatef(0.0f, towerHeight + 1.5f, 0.0f);
    glRotatef(antennaAngle, 0.0f, 1.0f, 0.0f); // Continuous rotation around Y-axis

    // Center Pedestal
    glColor3f(0.2f, 0.2f, 0.2f);
    glPushMatrix();
    glScalef(0.6f, 2.0f, 0.6f);
    glutSolidCube(1.0);
    glPopMatrix();

    // Curved Radar Dish
    glColor3f(0.9f, 0.9f, 0.95f);
    glPushMatrix();
    glTranslatef(0.0f, 1.0f, 0.5f);
    glRotatef(15.0f, 1.0f, 0.0f, 0.0f); // Tilt upward slightly
    glScalef(4.0f, 1.5f, 0.4f);
    glutSolidSphere(1.0, 12, 12);
    glPopMatrix();

    // Antenna Receiver Tip
    glColor3f(0.9f, 0.1f, 0.1f);
    glPushMatrix();
    glTranslatef(0.0f, 1.2f, 2.2f);
    glutSolidSphere(0.3, 8, 8);
    glPopMatrix();

    glPopMatrix(); // End rotation

    glPopMatrix();
}

void drawLampTower(float x, float z) {
    glPushMatrix();
    glTranslatef(x, 0.0f, z);

    // High Mast Pole
    glColor3f(0.35f, 0.38f, 0.40f);
    glPushMatrix();
    glTranslatef(0.0f, 10.0f, 0.0f);
    glScalef(0.8f, 20.0f, 0.8f);
    glutSolidCube(1.0);
    glPopMatrix();

    // Top Floodlight Bar
    glPushMatrix();
    glTranslatef(0.0f, 20.0f, 0.0f);
    glScalef(4.0f, 0.5f, 1.0f);
    glutSolidCube(1.0);
    glPopMatrix();

    // 3 Light Bulbs / Fixtures
    float lampOffsets[3] = { -1.5f, 0.0f, 1.5f };
    for (int i = 0; i < 3; i++) {
        glDisable(GL_LIGHTING);
        glColor3f(1.0f, 1.0f, 0.8f); // Bright glowing light head
        glPushMatrix();
        glTranslatef(lampOffsets[i], 19.5f, 0.4f);
        glutSolidSphere(0.4, 8, 8);
        glPopMatrix();
        glEnable(GL_LIGHTING);
    }

    glPopMatrix();
}

void drawPerimeterFenceAndGates() {
    // Rectangular Boundary Parameters surrounding airport garden/base
    float minX = -175.0f, maxX = 175.0f;
    float minZ = -175.0f, maxZ = 175.0f;
    float fenceHeight = 4.0f;
    float roadZ = -75.0f;

    glColor3f(0.25f, 0.28f, 0.30f); // Dark Metallic Steel Color

    // Function to draw a continuous steel fence section
    auto drawFenceSection = [&](float x1, float z1, float x2, float z2) {
        // Concrete Base Footing
        glColor3f(0.5f, 0.5f, 0.5f);
        glLineWidth(3.0f);
        glBegin(GL_LINES);
        glVertex3f(x1, 0.1f, z1);
        glVertex3f(x2, 0.1f, z2);
        
        // Steel Top and Bottom Rails
        glColor3f(0.3f, 0.32f, 0.35f);
        glVertex3f(x1, 0.5f, z1); glVertex3f(x2, 0.5f, z2);
        glVertex3f(x1, fenceHeight, z1); glVertex3f(x2, fenceHeight, z2);
        glEnd();

        // Vertical Fence Posts & Mesh Grill
        float distance = std::sqrt((x2 - x1) * (x2 - x1) + (z2 - z1) * (z2 - z1));
        int posts = (int)(distance / 3.0f);
        
        glBegin(GL_LINES);
        for (int i = 0; i <= posts; i++) {
            float t = (float)i / posts;
            float px = x1 + t * (x2 - x1);
            float pz = z1 + t * (z2 - z1);
            glVertex3f(px, 0.0f, pz);
            glVertex3f(px, fenceHeight, pz);
        }
        glEnd();
        glLineWidth(1.0f);
    };

    // Draw 4 Outer Boundary Walls (With openings left at West and East road ends)
    drawFenceSection(minX, minZ, maxX, minZ); // North Wall
    drawFenceSection(minX, maxZ, maxX, maxZ); // South Wall

    // West Wall (Split to leave space for Entrance Gate on roadZ)
    drawFenceSection(minX, minZ, minX, roadZ - 10.0f);
    drawFenceSection(minX, roadZ + 10.0f, minX, maxZ);

    // East Wall (Split to leave space for Exit Gate on roadZ)
    drawFenceSection(maxX, minZ, maxX, roadZ - 10.0f);
    drawFenceSection(maxX, roadZ + 10.0f, maxX, maxZ);

    // --- ENTRANCE & EXIT SECURITY GATES ---
    float gatePositionsX[2] = { minX, maxX };

    for (int g = 0; g < 2; g++) {
        float gx = gatePositionsX[g];

        // Guard Checkpoint Booths
        glColor3f(0.8f, 0.8f, 0.82f);
        glPushMatrix();
        glTranslatef(gx + (g == 0 ? 5.0f : -5.0f), 0.0f, roadZ - 8.0f);
        glScalef(3.0f, 3.5f, 3.0f);
        glutSolidCube(1.0);
        glPopMatrix();

        // Gate Posts
        glColor3f(0.2f, 0.2f, 0.2f);
        glPushMatrix();
        glTranslatef(gx, 0.0f, roadZ - 7.0f);
        glScalef(1.0f, 5.0f, 1.0f);
        glutSolidCube(1.0);
        glPopMatrix();

        glPushMatrix();
        glTranslatef(gx, 0.0f, roadZ + 7.0f);
        glScalef(1.0f, 5.0f, 1.0f);
        glutSolidCube(1.0);
        glPopMatrix();

        // Red & White Striped Security Barrier Boom Gates
        glColor3f(0.9f, 0.1f, 0.1f);
        glPushMatrix();
        glTranslatef(gx, 2.2f, roadZ);
        glScalef(0.4f, 0.4f, 13.0f);
        glutSolidCube(1.0);
        glPopMatrix();
    }
}