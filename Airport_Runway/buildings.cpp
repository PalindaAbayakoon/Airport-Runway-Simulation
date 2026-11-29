#include "buildings.h"
#include "globals.h"
#include "layout.h"
#include "environment.h"
#include "textures.h"
#include "collision.h"
#include <cmath>
#include <cstring>

// =====================================================================
//  SHARED HELPERS
// =====================================================================

// Small integer hash -> decides which windows are lit (same result every frame)
static unsigned int hashWindow(int a, int b, int c) {
    unsigned int h = (unsigned int)a * 73856093u ^ (unsigned int)b * 19349663u ^ (unsigned int)c * 83492791u;
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    h ^= h >> 15;
    return h;
}

void drawWindowGrid(float ox, float oy, float oz, float ux, float uz, float nx, float nz,
                    int cols, int rows, float du, float dv, float w, float h,
                    int seed, float litR, float litG, float litB, int litPercent) {
    if (isNightMode) glDisable(GL_LIGHTING);     // lit windows glow by themselves
    glBegin(GL_QUADS);
    glNormal3f(nx, 0.0f, nz);
    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < cols; c++) {
            unsigned int hv = hashWindow(seed, c, r);
            float shade = 0.8f + 0.2f * ((hv >> 8) % 100) / 100.0f;
            if (isNightMode) {
                if ((int)(hv % 100) < litPercent) glColor3f(litR * shade, litG * shade, litB * shade);
                else glColor3f(0.05f, 0.06f, 0.09f);
            }
            else {
                // daytime: dark reflective glass with a little variation
                glColor3f(0.16f * shade, 0.26f * shade, 0.38f * shade);
            }
            float cu = (c + 0.5f) * du, cv = (r + 0.5f) * dv;
            float x0 = ox + ux * (cu - w / 2) + nx * 0.06f, z0 = oz + uz * (cu - w / 2) + nz * 0.06f;
            float x1 = ox + ux * (cu + w / 2) + nx * 0.06f, z1 = oz + uz * (cu + w / 2) + nz * 0.06f;
            float y0 = oy + cv - h / 2, y1 = oy + cv + h / 2;
            glVertex3f(x0, y0, z0);
            glVertex3f(x1, y0, z1);
            glVertex3f(x1, y1, z1);
            glVertex3f(x0, y1, z0);
        }
    }
    glEnd();
    glEnable(GL_LIGHTING);
}

void drawGlow(float x, float y, float z, float radius, float r, float g, float b) {
    if (!isNightMode) return;
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);           // additive: makes things brighter
    glDepthMask(GL_FALSE);
    glColor4f(r, g, b, 0.18f);
    glPushMatrix();
    glTranslatef(x, y, z);
    glutSolidSphere(radius, 10, 8);
    glColor4f(r, g, b, 0.35f);
    glutSolidSphere(radius * 0.45f, 8, 6);
    glPopMatrix();
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glEnable(GL_LIGHTING);
}

void drawStrokeText(const char* text, float height) {
    float width = 0.0f;
    for (const char* c = text; *c; c++) width += (float)glutStrokeWidth(GLUT_STROKE_ROMAN, *c);
    float scale = height / 120.0f;               // stroke font characters are about 120 units tall
    glPushMatrix();
    glScalef(scale, scale, scale);
    glTranslatef(-width / 2.0f, 0.0f, 0.0f);
    for (const char* c = text; *c; c++) glutStrokeCharacter(GLUT_STROKE_ROMAN, *c);
    glPopMatrix();
}

// Sign that faces a direction (yawDeg rotates the +Z facing text), glowing at night
static void drawSign(const char* text, float x, float y, float z, float yawDeg, float height,
                     float dayR, float dayG, float dayB, float nightR, float nightG, float nightB) {
    glDisable(GL_LIGHTING);
    glLineWidth(isNightMode ? 4.0f : 3.0f);
    if (isNightMode) glColor3f(nightR, nightG, nightB);
    else glColor3f(dayR, dayG, dayB);
    glPushMatrix();
    glTranslatef(x, y, z);
    glRotatef(yawDeg, 0.0f, 1.0f, 0.0f);
    drawStrokeText(text, height);
    glPopMatrix();
    glLineWidth(1.0f);
    glEnable(GL_LIGHTING);
}

// Red aviation obstruction light on top of tall buildings (blinks)
static void obstructionLight(float x, float y, float z) {
    glDisable(GL_LIGHTING);
    bool on = std::fmod(animTime, 1.2f) < 0.6f;
    if (on) glColor3f(1.0f, 0.1f, 0.1f);
    else glColor3f(0.3f, 0.0f, 0.0f);
    glPushMatrix();
    glTranslatef(x, y, z);
    glutSolidSphere(0.5, 8, 6);
    glPopMatrix();
    glEnable(GL_LIGHTING);
    if (on) drawGlow(x, y, z, 2.0f, 1.0f, 0.1f, 0.1f);
}

// =====================================================================
//  PASSENGER TERMINAL  (modern glass hub)
// =====================================================================

static float waveRoofHeight(float z) {
    return 19.5f + 2.0f * std::sin(z * 2.0f * PI / 66.0f);
}

void drawPassengerTerminal() {
    const float X = TERMINAL_X, Z = TERMINAL_Z;
    const float D = TERMINAL_HALF_DEPTH, L = TERMINAL_HALF_LENGTH;
    const float west = X - D, east = X + D;
    setColliderName("Passenger terminal");

    // Ground floor podium (concrete)
    if (texFacade) glColor3f(0.92f, 0.9f, 0.86f);
    else glColor3f(0.8f, 0.78f, 0.72f);
    texturedSolidBox(X, 3.0f, Z, 2 * D, 6.0f, 2 * L, texFacade, 12.0f, 1.0f);

    // Upper two floors: glass curtain wall, slightly set back
    if (texGlass) glColor3f(1.0f, 1.0f, 1.0f);
    else glColor3f(0.3f, 0.5f, 0.6f);
    texturedSolidBox(X, 12.0f, Z, 2 * D - 1.0f, 12.0f, 2 * L - 1.0f, texGlass, 20.0f, 2.0f);

    // White floor slabs between storeys
    glColor3f(0.95f, 0.95f, 0.95f);
    for (int f = 1; f <= 3; f++) solidBox(X, 6.0f * f, Z, 2 * D + 0.8f, 0.5f, 2 * L + 0.8f);

    // ---- Windows (3 storeys, both long faces + the ends) ----
    const float lit[3] = { 1.0f, 0.92f, 0.7f };   // warm white
    for (int floor = 0; floor < 3; floor++) {
        float baseY = 6.0f * floor + 1.0f;
        int seed = 100 + floor;
        // airside (west) and landside (east)
        drawWindowGrid(west, baseY, Z + L, 0.0f, -1.0f, -1.0f, 0.0f, 40, 1, 3.0f, 4.0f, 2.4f, 3.4f, seed, lit[0], lit[1], lit[2], 85);
        if (floor > 0) drawWindowGrid(east, baseY, Z - L, 0.0f, 1.0f, 1.0f, 0.0f, 40, 1, 3.0f, 4.0f, 2.4f, 3.4f, seed + 10, lit[0], lit[1], lit[2], 85);
        // north and south ends
        drawWindowGrid(X - D, baseY, Z + L, 1.0f, 0.0f, 0.0f, 1.0f, 14, 1, 3.14f, 4.0f, 2.4f, 3.4f, seed + 20, lit[0], lit[1], lit[2], 80);
        drawWindowGrid(X + D, baseY, Z - L, -1.0f, 0.0f, 0.0f, -1.0f, 14, 1, 3.14f, 4.0f, 2.4f, 3.4f, seed + 30, lit[0], lit[1], lit[2], 80);
    }

    // ---- Wave roof (sin curve along the building) ----
    float roofX1 = west - 4.0f, roofX2 = east + 4.0f;
    glColor3f(0.78f, 0.8f, 0.84f);                                   // metal top
    glBegin(GL_QUAD_STRIP);
    for (float z = -L - 6.0f; z <= L + 6.01f; z += 3.0f) {
        float y = waveRoofHeight(z);
        float slope = 2.0f * (2.0f * PI / 66.0f) * std::cos(z * 2.0f * PI / 66.0f);
        float len = std::sqrt(1.0f + slope * slope);
        glNormal3f(0.0f, 1.0f / len, -slope / len);
        glVertex3f(roofX1, y, Z + z);
        glVertex3f(roofX2, y, Z + z);
    }
    glEnd();
    glColor3f(0.75f, 0.55f, 0.35f);                                   // warm wood underside
    glBegin(GL_QUAD_STRIP);
    glNormal3f(0.0f, -1.0f, 0.0f);
    for (float z = -L - 6.0f; z <= L + 6.01f; z += 3.0f) {
        float y = waveRoofHeight(z) - 0.6f;
        glVertex3f(roofX2, y, Z + z);
        glVertex3f(roofX1, y, Z + z);
    }
    glEnd();
    // Roof edge fascia
    glColor3f(0.3f, 0.32f, 0.36f);
    for (int side = 0; side < 2; side++) {
        float ex = side == 0 ? roofX1 : roofX2;
        glBegin(GL_QUAD_STRIP);
        glNormal3f(side == 0 ? -1.0f : 1.0f, 0.0f, 0.0f);
        for (float z = -L - 6.0f; z <= L + 6.01f; z += 3.0f) {
            float y = waveRoofHeight(z);
            glVertex3f(ex, y - 0.6f, Z + z);
            glVertex3f(ex, y + 0.1f, Z + z);
        }
        glEnd();
    }
    registerLocalBox(X, 19.5f, Z, roofX2 - roofX1, 5.0f, 2 * L + 12.0f);
    // Roof support columns between the top slab and the roof
    glColor3f(0.85f, 0.85f, 0.88f);
    for (float z = -L; z <= L; z += 20.0f) {
        solidBox(west - 2.5f, (18.0f + waveRoofHeight(z)) / 2.0f, Z + z, 0.6f, waveRoofHeight(z) - 18.0f, 0.6f);
        solidBox(east + 2.5f, (18.0f + waveRoofHeight(z)) / 2.0f, Z + z, 0.6f, waveRoofHeight(z) - 18.0f, 0.6f);
    }

    // Skylight strip along the roof ridge (blue glow at night)
    glDisable(GL_LIGHTING);
    if (isNightMode) glColor3f(0.5f, 0.8f, 1.0f);
    else glColor3f(0.4f, 0.55f, 0.65f);
    glBegin(GL_QUAD_STRIP);
    for (float z = -L; z <= L + 0.01f; z += 3.0f) {
        float y = waveRoofHeight(z) + 0.08f;
        glVertex3f(X - 2.0f, y, Z + z);
        glVertex3f(X + 2.0f, y, Z + z);
    }
    glEnd();
    glEnable(GL_LIGHTING);

    // Rooftop signs: "AIRPORT" towards the runway, "DEPARTURES" over the landside entrance
    drawSign("AIRPORT", west - 0.5f, 22.5f, Z, -90.0f, 6.0f, 0.1f, 0.25f, 0.6f, 0.4f, 0.85f, 1.0f);
    drawSign("DEPARTURES", east + 12.5f, 8.2f, Z, 90.0f, 2.6f, 0.95f, 0.95f, 0.95f, 1.0f, 0.85f, 0.3f);

    // Obstruction lights on the roof corners
    obstructionLight(roofX1, waveRoofHeight(-L - 6.0f) + 0.6f, Z - L - 6.0f);
    obstructionLight(roofX1, waveRoofHeight(L + 6.0f) + 0.6f, Z + L + 6.0f);

    // ---- Landside entrance canopy with downlights ----
    float canopyX1 = east + 0.5f, canopyX2 = east + 13.0f;
    glColor3f(0.85f, 0.87f, 0.9f);
    solidBox((canopyX1 + canopyX2) / 2.0f, 7.0f, Z, canopyX2 - canopyX1, 0.5f, 100.0f);
    for (float z = -48.0f; z <= 48.0f; z += 12.0f) {
        glColor3f(0.4f, 0.42f, 0.45f);
        solidBox(canopyX2 - 0.6f, 3.4f, Z + z, 0.5f, 6.8f, 0.5f);
    }
    glDisable(GL_LIGHTING);
    for (float z = -46.0f; z <= 46.0f; z += 6.0f) {
        for (int k = 0; k < 2; k++) {
            float lx = canopyX1 + 3.0f + k * 6.0f;
            if (isNightMode) glColor3f(1.0f, 0.9f, 0.6f);
            else glColor3f(0.8f, 0.8f, 0.75f);
            glPushMatrix();
            glTranslatef(lx, 6.65f, Z + z);
            glScalef(1.2f, 0.15f, 1.2f);
            glutSolidCube(1.0);
            glPopMatrix();
        }
    }
    glEnable(GL_LIGHTING);
    for (float z = -42.0f; z <= 42.0f; z += 12.0f) drawGlow(canopyX1 + 6.0f, 5.5f, Z + z, 3.5f, 1.0f, 0.8f, 0.4f);

    // Big glass entrance doors on the ground floor (landside)
    drawWindowGrid(east, 0.3f, Z - 36.0f, 0.0f, 1.0f, 1.0f, 0.0f, 6, 1, 12.0f, 4.6f, 6.0f, 4.4f, 77, 1.0f, 0.95f, 0.75f, 100);

    // ---- Drop-off road with street lights ----
    float roadX1 = east + 4.0f, roadX2 = east + 18.0f;
    if (texAsphalt) glColor3f(0.75f, 0.75f, 0.78f);
    else glColor3f(0.18f, 0.18f, 0.2f);
    drawTexturedGroundQuad(roadX1, Z - 56.0f, roadX2, Z + 56.0f, 0.06f, texAsphalt, 15.0f);
    glColor3f(0.9f, 0.9f, 0.9f);
    for (float z = -52.0f; z < 52.0f; z += 8.0f) {
        glBegin(GL_QUADS);
        glNormal3f(0.0f, 1.0f, 0.0f);
        glVertex3f((roadX1 + roadX2) / 2 - 0.2f, 0.12f, Z + z + 4.0f);
        glVertex3f((roadX1 + roadX2) / 2 + 0.2f, 0.12f, Z + z + 4.0f);
        glVertex3f((roadX1 + roadX2) / 2 + 0.2f, 0.12f, Z + z);
        glVertex3f((roadX1 + roadX2) / 2 - 0.2f, 0.12f, Z + z);
        glEnd();
    }
    setColliderName("Street light");
    for (float z = -49.0f; z <= 49.0f; z += 14.0f) {
        float px = roadX2 + 1.5f;
        if (std::fabs(z + 2.0f) < 6.0f) continue;       // leave the access road junction clear
        glColor3f(0.3f, 0.32f, 0.35f);
        solidBox(px, 4.5f, Z + z, 0.35f, 9.0f, 0.35f);
        glPushMatrix();
        glTranslatef(px - 1.5f, 9.0f, Z + z);
        glScalef(3.0f, 0.3f, 0.5f);
        glutSolidCube(1.0);
        glPopMatrix();
        glDisable(GL_LIGHTING);
        if (isNightMode) glColor3f(1.0f, 0.85f, 0.5f);
        else glColor3f(0.85f, 0.85f, 0.8f);
        glPushMatrix();
        glTranslatef(px - 2.8f, 8.75f, Z + z);
        glScalef(1.0f, 0.3f, 0.7f);
        glutSolidCube(1.0);
        glPopMatrix();
        glEnable(GL_LIGHTING);
        drawGlow(px - 2.8f, 8.2f, Z + z, 3.0f, 1.0f, 0.7f, 0.3f);
    }
}

// =====================================================================
//  AIRPORT HOTEL  (balcony rows, rounded ends, coloured room lights)
// =====================================================================

void drawAirportHotel(float x, float z) {
    const float W = 14.0f, Lh = 30.0f, H = 56.0f, R = 7.0f;   // slab width, length, height, end radius
    setColliderName("Airport hotel");
    glPushMatrix();
    glTranslatef(x, 0.0f, z);

    // Glass lobby (wider podium), glowing at night
    if (texGlass) glColor3f(1.0f, 1.0f, 1.0f);
    else glColor3f(0.3f, 0.5f, 0.6f);
    texturedSolidBox(0.0f, 2.5f, 0.0f, W + 8.0f, 5.0f, Lh + 18.0f, texGlass, 6.0f, 1.0f);
    glColor3f(0.9f, 0.9f, 0.9f);
    solidBox(0.0f, 5.2f, 0.0f, W + 9.0f, 0.4f, Lh + 19.0f);

    // Main slab with rounded ends
    glColor3f(0.93f, 0.91f, 0.86f);
    solidBox(0.0f, H / 2.0f, 0.0f, W, H, Lh);
    GLUquadric* q = gluNewQuadric();
    for (int end = -1; end <= 1; end += 2) {
        glPushMatrix();
        glTranslatef(0.0f, 0.0f, end * Lh / 2.0f);
        glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
        gluCylinder(q, R, R, H, 20, 1);
        glTranslatef(0.0f, 0.0f, H);
        gluDisk(q, 0.0, R, 20, 1);
        glPopMatrix();
    }
    registerLocalBox(0.0f, H / 2.0f, 0.0f, W, H, Lh + 2 * R);

    // Curved crown on top (half cylinder lying along Z)
    glColor3f(0.2f, 0.45f, 0.6f);
    glBegin(GL_QUAD_STRIP);
    for (int i = 0; i <= 16; i++) {
        float t = PI * i / 16.0f;
        glNormal3f(std::cos(t), std::sin(t), 0.0f);
        glVertex3f(R * std::cos(t), H + R * 0.6f * std::sin(t), -Lh / 2.0f);
        glVertex3f(R * std::cos(t), H + R * 0.6f * std::sin(t), Lh / 2.0f);
    }
    glEnd();
    registerLocalBox(0.0f, H + R * 0.3f, 0.0f, W, R * 0.6f, Lh);

    // Balcony slabs on every floor (both long faces)
    glColor3f(1.0f, 1.0f, 1.0f);
    for (float y = 8.5f; y < H - 1.0f; y += 3.5f) {
        glPushMatrix();
        glTranslatef(0.0f, y, 0.0f);
        glScalef(W + 2.4f, 0.25f, Lh);
        glutSolidCube(1.0);
        glPopMatrix();
    }

    // Room windows: warm, pink and blue (TV) lights at night
    int floors = (int)((H - 8.0f) / 3.5f);
    drawWindowGrid(-W / 2, 6.0f, Lh / 2, 0.0f, -1.0f, -1.0f, 0.0f, 10, floors, 3.0f, 3.5f, 2.0f, 2.3f, 300, 1.0f, 0.8f, 0.55f, 55);
    drawWindowGrid(-W / 2, 6.0f, Lh / 2, 0.0f, -1.0f, -1.0f, 0.0f, 10, floors, 3.0f, 3.5f, 2.0f, 2.3f, 301, 0.5f, 0.7f, 1.0f, 12);
    drawWindowGrid(W / 2, 6.0f, -Lh / 2, 0.0f, 1.0f, 1.0f, 0.0f, 10, floors, 3.0f, 3.5f, 2.0f, 2.3f, 302, 1.0f, 0.75f, 0.8f, 50);

    // Vertical strip of lit corridor windows on the rounded ends
    for (int end = -1; end <= 1; end += 2) {
        drawWindowGrid(-0.8f, 6.0f, end * (Lh / 2 + R), 1.0f, 0.0f, 0.0f, (float)end, 1, floors, 1.6f, 3.5f, 1.2f, 2.6f, 310 + end, 0.6f, 0.9f, 1.0f, 100);
    }

    // Rooftop sign facing the airport (west) and the city (east)
    drawSign("HOTEL", -W / 2 - 0.3f, H - 6.0f, 0.0f, -90.0f, 4.5f, 0.75f, 0.1f, 0.15f, 1.0f, 0.2f, 0.35f);
    drawSign("HOTEL", W / 2 + 0.3f, H - 6.0f, 0.0f, 90.0f, 4.5f, 0.75f, 0.1f, 0.15f, 1.0f, 0.2f, 0.35f);
    obstructionLight(0.0f, H + R * 0.6f + 0.6f, 0.0f);

    // Entrance canopy + lights
    glColor3f(0.6f, 0.1f, 0.15f);
    solidBox(-W / 2 - 7.0f, 4.0f, 0.0f, 4.0f, 0.4f, 10.0f);
    drawGlow(-W / 2 - 7.0f, 3.0f, -3.0f, 2.5f, 1.0f, 0.8f, 0.5f);
    drawGlow(-W / 2 - 7.0f, 3.0f, 3.0f, 2.5f, 1.0f, 0.8f, 0.5f);

    gluDeleteQuadric(q);
    glPopMatrix();
}

// =====================================================================
//  CARGO TERMINAL  (ribbon windows + loading doors)
// =====================================================================

void drawCargoTerminal(float x, float z) {
    const float W = 60.0f, D = 30.0f, H = 14.0f;
    setColliderName("Cargo terminal");
    glPushMatrix();
    glTranslatef(x, 0.0f, z);

    // Cargo apron in front (north side)
    if (texConcrete) glColor3f(0.85f, 0.85f, 0.85f);
    else glColor3f(0.5f, 0.5f, 0.52f);
    drawTexturedGroundQuad(-W / 2 - 5.0f, D / 2, W / 2 + 5.0f, D / 2 + 28.0f, 0.08f, texConcrete, 30.0f);

    // Shed walls (corrugated metal) and flat roof
    if (texHangar) glColor3f(0.75f, 0.85f, 0.95f);
    else glColor3f(0.55f, 0.62f, 0.7f);
    texturedSolidBox(0.0f, H / 2.0f, 0.0f, W, H, D, texHangar, 8.0f, 1.0f);
    glColor3f(0.35f, 0.38f, 0.42f);
    solidBox(0.0f, H + 0.3f, 0.0f, W + 1.0f, 0.6f, D + 1.0f);

    // Ribbon windows: one long horizontal band of panes near the top of every wall
    const float c[3] = { 0.85f, 0.95f, 1.0f };   // cool white warehouse light
    drawWindowGrid(-W / 2, 10.0f, D / 2, 1.0f, 0.0f, 0.0f, 1.0f, 30, 1, 2.0f, 2.5f, 1.9f, 2.0f, 400, c[0], c[1], c[2], 95);
    drawWindowGrid(W / 2, 10.0f, -D / 2, -1.0f, 0.0f, 0.0f, -1.0f, 30, 1, 2.0f, 2.5f, 1.9f, 2.0f, 401, c[0], c[1], c[2], 95);
    drawWindowGrid(W / 2, 10.0f, D / 2, 0.0f, -1.0f, 1.0f, 0.0f, 15, 1, 2.0f, 2.5f, 1.9f, 2.0f, 402, c[0], c[1], c[2], 95);
    drawWindowGrid(-W / 2, 10.0f, -D / 2, 0.0f, 1.0f, -1.0f, 0.0f, 15, 1, 2.0f, 2.5f, 1.9f, 2.0f, 403, c[0], c[1], c[2], 95);

    // 5 roller doors on the north face with amber dock lights above them
    for (int d = 0; d < 5; d++) {
        float dx = -W / 2 + 8.0f + d * 11.0f;
        glColor3f(0.55f, 0.57f, 0.6f);
        glPushMatrix();
        glTranslatef(dx, 4.0f, D / 2 + 0.08f);
        glScalef(7.0f, 8.0f, 0.1f);
        glutSolidCube(1.0);
        glPopMatrix();
        glColor3f(0.35f, 0.36f, 0.38f);                 // door slats
        for (float sy = 0.6f; sy < 8.0f; sy += 0.8f) {
            glPushMatrix();
            glTranslatef(dx, sy, D / 2 + 0.15f);
            glScalef(7.0f, 0.08f, 0.05f);
            glutSolidCube(1.0);
            glPopMatrix();
        }
        glDisable(GL_LIGHTING);
        if (isNightMode) glColor3f(1.0f, 0.7f, 0.2f);
        else glColor3f(0.7f, 0.55f, 0.3f);
        glPushMatrix();
        glTranslatef(dx, 8.7f, D / 2 + 0.4f);
        glScalef(1.4f, 0.4f, 0.6f);
        glutSolidCube(1.0);
        glPopMatrix();
        glEnable(GL_LIGHTING);
        drawGlow(dx, 8.0f, D / 2 + 1.5f, 3.0f, 1.0f, 0.6f, 0.15f);
    }

    // Sign on the north face
    drawSign("CARGO", 0.0f, H - 1.5f - 0.2f, D / 2 + 0.3f, 0.0f, 2.2f, 0.95f, 0.55f, 0.05f, 1.0f, 0.65f, 0.15f);

    // Stacked air cargo containers (ULDs) on the apron
    const float colors[4][3] = { { 0.75f, 0.75f, 0.78f }, { 0.2f, 0.4f, 0.75f }, { 0.85f, 0.45f, 0.1f }, { 0.25f, 0.6f, 0.3f } };
    setColliderName("Cargo containers");
    for (int k = 0; k < 6; k++) {
        glColor3fv(colors[k % 4]);
        float cx = -20.0f + k * 4.2f;
        solidBox(cx, 1.3f, D / 2 + 14.0f, 3.6f, 2.6f, 3.0f);
        if (k % 2 == 0) {
            glColor3fv(colors[(k + 1) % 4]);
            solidBox(cx, 3.9f, D / 2 + 14.0f, 3.6f, 2.6f, 3.0f);
        }
    }

    glPopMatrix();
}

// =====================================================================
//  FIRE STATION  (white-framed square windows + garage doors)
// =====================================================================

static void drawFireTruck() {
    glColor3f(0.8f, 0.05f, 0.05f);
    glPushMatrix(); glTranslatef(0.0f, 1.9f, 0.0f); glScalef(2.8f, 2.6f, 9.0f); glutSolidCube(1.0); glPopMatrix();
    glColor3f(0.15f, 0.2f, 0.3f);                                     // windscreen
    glPushMatrix(); glTranslatef(0.0f, 2.5f, 4.52f); glScalef(2.4f, 1.0f, 0.05f); glutSolidCube(1.0); glPopMatrix();
    glColor3f(0.85f, 0.85f, 0.85f);                                   // ladder on top
    glPushMatrix(); glTranslatef(0.0f, 3.4f, -0.5f); glScalef(1.2f, 0.3f, 8.0f); glutSolidCube(1.0); glPopMatrix();
    glColor3f(0.95f, 0.95f, 0.95f);                                   // white stripe
    glPushMatrix(); glTranslatef(0.0f, 1.4f, 0.0f); glScalef(2.85f, 0.3f, 9.05f); glutSolidCube(1.0); glPopMatrix();
    // Flashing light bar
    glDisable(GL_LIGHTING);
    bool flash = std::fmod(animTime * 3.0f, 1.0f) < 0.5f;
    glColor3f(flash ? 1.0f : 0.3f, 0.05f, 0.05f);
    glPushMatrix(); glTranslatef(-0.7f, 3.35f, 3.6f); glutSolidSphere(0.3, 6, 6); glPopMatrix();
    glColor3f(0.1f, 0.2f, flash ? 0.3f : 1.0f);
    glPushMatrix(); glTranslatef(0.7f, 3.35f, 3.6f); glutSolidSphere(0.3, 6, 6); glPopMatrix();
    glEnable(GL_LIGHTING);
    glColor3f(0.05f, 0.05f, 0.05f);
    for (int s = -1; s <= 1; s += 2) {
        for (float wz = -3.0f; wz <= 3.0f; wz += 3.0f) {
            glPushMatrix();
            glTranslatef(s * 1.4f, 0.55f, wz);
            glRotatef(90.0f, 0.0f, 1.0f, 0.0f);
            glutSolidTorus(0.22, 0.38, 6, 10);
            glPopMatrix();
        }
    }
}

void drawFireStation(float x, float z) {
    const float W = 22.0f, D = 22.0f, H = 9.0f;   // W along X, D along Z
    setColliderName("Fire station");
    glPushMatrix();
    glTranslatef(x, 0.0f, z);

    // Driveway in front (towards the runway)
    if (texConcrete) glColor3f(0.85f, 0.85f, 0.85f);
    else glColor3f(0.5f, 0.5f, 0.52f);
    drawTexturedGroundQuad(W / 2, -D / 2, W / 2 + 16.0f, D / 2, 0.08f, texConcrete, 20.0f);

    // Red brick-coloured building
    if (texFacade) glColor3f(0.85f, 0.3f, 0.25f);
    else glColor3f(0.7f, 0.2f, 0.15f);
    texturedSolidBox(0.0f, H / 2.0f, 0.0f, W, H, D, texFacade, 3.0f, 1.0f);
    glColor3f(0.9f, 0.9f, 0.9f);
    solidBox(0.0f, H + 0.25f, 0.0f, W + 0.6f, 0.5f, D + 0.6f);

    // 3 garage doors on the east face (warm light inside at night)
    for (int d = 0; d < 3; d++) {
        float dz = -D / 2 + 3.7f + d * 7.3f;
        glDisable(GL_LIGHTING);
        if (isNightMode) glColor3f(1.0f, 0.85f, 0.55f);
        else glColor3f(0.85f, 0.85f, 0.88f);
        glPushMatrix();
        glTranslatef(W / 2 + 0.06f, 3.0f, dz);
        glScalef(0.1f, 6.0f, 5.4f);
        glutSolidCube(1.0);
        glPopMatrix();
        glEnable(GL_LIGHTING);
        glColor3f(0.6f, 0.6f, 0.62f);                                  // door panel lines
        for (float sy = 1.0f; sy < 6.0f; sy += 1.2f) {
            glPushMatrix();
            glTranslatef(W / 2 + 0.13f, sy, dz);
            glScalef(0.05f, 0.08f, 5.4f);
            glutSolidCube(1.0);
            glPopMatrix();
        }
        drawGlow(W / 2 + 1.5f, 3.0f, dz, 3.0f, 1.0f, 0.75f, 0.4f);
    }

    // Upper square windows with white frames on the other three faces
    glColor3f(1.0f, 1.0f, 1.0f);                       // white frame band behind the windows
    glPushMatrix();
    glTranslatef(0.0f, 6.5f, 0.0f);
    glScalef(W + 0.06f, 2.6f, D + 0.06f);
    glutSolidCube(1.0);
    glPopMatrix();
    for (int side = 0; side < 3; side++) {
        float px[3] = { -W / 2, -W / 2, W / 2 };
        float pz[3] = { -D / 2, D / 2, D / 2 };
        float ux[3] = { 0.0f, 1.0f, -1.0f };
        float uz[3] = { 1.0f, 0.0f, 0.0f };
        float nx[3] = { -1.0f, 0.0f, 0.0f };
        float nz[3] = { 0.0f, 1.0f, -1.0f };
        if (side == 2) { px[2] = W / 2; pz[2] = -D / 2; nz[2] = -1.0f; }
        drawWindowGrid(px[side] + nx[side] * 0.05f, 5.0f, pz[side] + nz[side] * 0.05f, ux[side], uz[side], nx[side], nz[side], 5, 1, 4.4f, 3.0f, 1.8f, 1.8f, 510 + side, 1.0f, 0.9f, 0.6f, 70);
    }

    // Hose drying / training tower with small windows
    glColor3f(0.75f, 0.25f, 0.2f);
    solidBox(-W / 2 + 2.5f, 9.0f, D / 2 - 2.5f, 5.0f, 18.0f, 5.0f);
    drawWindowGrid(-W / 2 + 0.5f, 3.0f, D / 2 + 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1, 4, 4.0f, 3.5f, 1.4f, 1.8f, 520, 1.0f, 0.9f, 0.6f, 60);

    // Sign and rotating red siren lights on the roof
    drawSign("FIRE", W / 2 + 0.3f, 7.0f, 0.0f, 90.0f, 1.6f, 0.8f, 0.05f, 0.05f, 1.0f, 1.0f, 0.8f);
    for (int k = 0; k < 2; k++) {
        bool on = (std::fmod(animTime * 2.0f, 1.0f) < 0.5f) == (k == 0);
        glDisable(GL_LIGHTING);
        glColor3f(on ? 1.0f : 0.35f, 0.05f, 0.05f);
        glPushMatrix();
        glTranslatef(W / 2 - 2.0f, H + 0.9f, k == 0 ? -4.0f : 4.0f);
        glutSolidSphere(0.5, 8, 6);
        glPopMatrix();
        glEnable(GL_LIGHTING);
        if (on) drawGlow(W / 2 - 2.0f, H + 0.9f, k == 0 ? -4.0f : 4.0f, 2.5f, 1.0f, 0.1f, 0.1f);
    }

    // Fire engine parked on the driveway, facing the runway
    setColliderName("Fire engine");
    glPushMatrix();
    glTranslatef(W / 2 + 8.0f, 0.0f, -3.65f);
    glRotatef(90.0f, 0.0f, 1.0f, 0.0f);
    drawFireTruck();
    registerLocalBox(0.0f, 1.9f, 0.0f, 2.8f, 3.8f, 9.0f);
    glPopMatrix();

    glPopMatrix();
}

// =====================================================================
//  OFFICE TOWERS (three different window styles)
// =====================================================================

// Style 1: square grid of windows on every face, set-back crown and antenna
void drawOfficeGridTower(float x, float z) {
    const float S = 20.0f, H = 72.0f;
    setColliderName("Office tower (grid)");
    glPushMatrix();
    glTranslatef(x, 0.0f, z);
    glColor3f(0.62f, 0.63f, 0.66f);
    solidBox(0.0f, H / 2.0f, 0.0f, S, H, S);
    const float lit[3] = { 0.85f, 0.95f, 1.0f };   // cool office light
    int rows = (int)((H - 4.0f) / 3.5f);
    drawWindowGrid(-S / 2, 2.0f, S / 2, 1.0f, 0.0f, 0.0f, 1.0f, 6, rows, S / 6, 3.5f, 2.2f, 2.4f, 600, lit[0], lit[1], lit[2], 60);
    drawWindowGrid(S / 2, 2.0f, -S / 2, -1.0f, 0.0f, 0.0f, -1.0f, 6, rows, S / 6, 3.5f, 2.2f, 2.4f, 601, lit[0], lit[1], lit[2], 60);
    drawWindowGrid(S / 2, 2.0f, S / 2, 0.0f, -1.0f, 1.0f, 0.0f, 6, rows, S / 6, 3.5f, 2.2f, 2.4f, 602, lit[0], lit[1], lit[2], 60);
    drawWindowGrid(-S / 2, 2.0f, -S / 2, 0.0f, 1.0f, -1.0f, 0.0f, 6, rows, S / 6, 3.5f, 2.2f, 2.4f, 603, lit[0], lit[1], lit[2], 60);
    glColor3f(0.4f, 0.42f, 0.45f);
    solidBox(0.0f, H + 3.0f, 0.0f, S - 6.0f, 6.0f, S - 6.0f);
    solidBox(0.0f, H + 12.0f, 0.0f, 0.5f, 12.0f, 0.5f);           // antenna mast
    obstructionLight(0.0f, H + 18.3f, 0.0f);
    glPopMatrix();
}

// Style 2: round glass tower with horizontal rings of light and a spire
void drawOfficeRoundTower(float x, float z) {
    const float R = 11.0f, H = 84.0f;
    setColliderName("Office tower (round)");
    glPushMatrix();
    glTranslatef(x, 0.0f, z);
    GLUquadric* q = gluNewQuadric();
    gluQuadricTexture(q, GL_TRUE);                                    // texture coordinates on the cylinder
    if (texGlass) glColor3f(0.9f, 0.95f, 1.0f);
    else glColor3f(0.3f, 0.5f, 0.6f);
    bindTexture(texGlass);
    glPushMatrix();
    glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
    gluCylinder(q, R, R, H, 32, 1);
    unbindTexture();
    glColor3f(0.5f, 0.52f, 0.55f);
    glTranslatef(0.0f, 0.0f, H);
    gluDisk(q, 0.0, R, 32, 1);
    gluCylinder(q, R * 0.5f, 0.0, 14.0, 16, 1);                      // spire
    glPopMatrix();
    registerLocalBox(0.0f, H / 2.0f, 0.0f, 2 * R, H, 2 * R);

    // Floor rings: dark bands by day, glowing light rings at night
    for (float y = 4.0f; y < H; y += 4.0f) {
        int floor = (int)(y / 4.0f);
        if (isNightMode) {
            glDisable(GL_LIGHTING);
            if (hashWindow(700, floor, 0) % 100 < 70) glColor3f(0.75f, 0.9f, 1.0f);
            else glColor3f(0.1f, 0.12f, 0.16f);
        }
        else glColor3f(0.2f, 0.22f, 0.26f);
        glPushMatrix();
        glTranslatef(0.0f, y, 0.0f);
        glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
        gluCylinder(q, R + 0.08f, R + 0.08f, 0.9, 32, 1);
        glPopMatrix();
        glEnable(GL_LIGHTING);
    }
    gluDeleteQuadric(q);
    obstructionLight(0.0f, H + 14.5f, 0.0f);
    glPopMatrix();
}

// Style 3: stepped (wedding cake) glass tower with tall vertical window strips and a helipad
void drawOfficeSteppedTower(float x, float z) {
    setColliderName("Office tower (stepped)");
    glPushMatrix();
    glTranslatef(x, 0.0f, z);
    const float sizes[3] = { 30.0f, 22.0f, 14.0f };
    const float tierH = 20.0f;
    for (int t = 0; t < 3; t++) {
        float s = sizes[t], y0 = t * tierH;
        if (texGlass) glColor3f(0.85f, 1.0f, 0.95f);
        else glColor3f(0.3f, 0.55f, 0.5f);
        texturedSolidBox(0.0f, y0 + tierH / 2.0f, 0.0f, s, tierH, s, texGlass, s / 6.0f, 2.0f);
        // Vertical window strips: one tall pane per column, full tier height
        int cols = (int)(s / 2.5f);
        float du = s / cols;
        const float lit[3] = { 1.0f, 0.95f, 0.8f };
        drawWindowGrid(-s / 2, y0 + 1.0f, s / 2, 1.0f, 0.0f, 0.0f, 1.0f, cols, 1, du, tierH - 2.0f, du * 0.4f, tierH - 3.0f, 800 + t, lit[0], lit[1], lit[2], 65);
        drawWindowGrid(s / 2, y0 + 1.0f, -s / 2, -1.0f, 0.0f, 0.0f, -1.0f, cols, 1, du, tierH - 2.0f, du * 0.4f, tierH - 3.0f, 810 + t, lit[0], lit[1], lit[2], 65);
        drawWindowGrid(s / 2, y0 + 1.0f, s / 2, 0.0f, -1.0f, 1.0f, 0.0f, cols, 1, du, tierH - 2.0f, du * 0.4f, tierH - 3.0f, 820 + t, lit[0], lit[1], lit[2], 65);
        drawWindowGrid(-s / 2, y0 + 1.0f, -s / 2, 0.0f, 1.0f, -1.0f, 0.0f, cols, 1, du, tierH - 2.0f, du * 0.4f, tierH - 3.0f, 830 + t, lit[0], lit[1], lit[2], 65);
        // Terrace edge
        glColor3f(0.9f, 0.9f, 0.9f);
        solidBox(0.0f, y0 + tierH, 0.0f, s + 0.6f, 0.4f, s + 0.6f);
    }
    // Helipad on the roof: dark pad, yellow "H" and a ring of green lights
    float top = 3 * tierH + 0.25f;
    glDisable(GL_LIGHTING);
    glColor3f(0.2f, 0.2f, 0.22f);
    glPushMatrix(); glTranslatef(0.0f, top, 0.0f); glScalef(12.0f, 0.1f, 12.0f); glutSolidCube(1.0); glPopMatrix();
    glColor3f(1.0f, 0.85f, 0.1f);
    glPushMatrix(); glTranslatef(-2.0f, top + 0.08f, 0.0f); glScalef(0.8f, 0.05f, 5.0f); glutSolidCube(1.0); glPopMatrix();
    glPushMatrix(); glTranslatef(2.0f, top + 0.08f, 0.0f); glScalef(0.8f, 0.05f, 5.0f); glutSolidCube(1.0); glPopMatrix();
    glPushMatrix(); glTranslatef(0.0f, top + 0.08f, 0.0f); glScalef(4.0f, 0.05f, 0.8f); glutSolidCube(1.0); glPopMatrix();
    for (int k = 0; k < 12; k++) {
        float a = k * 2.0f * PI / 12.0f;
        glColor3f(0.2f, 1.0f, 0.3f);
        glPushMatrix(); glTranslatef(5.5f * std::cos(a), top + 0.2f, 5.5f * std::sin(a)); glutSolidSphere(0.2, 6, 4); glPopMatrix();
    }
    glEnable(GL_LIGHTING);
    glPopMatrix();
}

// =====================================================================
//  ALL BUILDINGS
// =====================================================================

void drawAllBuildings() {
    drawPassengerTerminal();
    drawCargoTerminal(-160.0f, -205.0f);
    drawFireStation(-80.0f, 10.0f);

    // Landside district outside the east fence
    drawAirportHotel(300.0f, -60.0f);
    drawOfficeGridTower(345.0f, 70.0f);
    drawOfficeRoundTower(400.0f, -65.0f);
    drawOfficeSteppedTower(405.0f, 75.0f);
}
