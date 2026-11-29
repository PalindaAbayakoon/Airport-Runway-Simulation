#include "environment.h"
#include "globals.h"
#include "layout.h"
#include "airplane.h"
#include "aircraft.h"
#include "structures.h"
#include "textures.h"
#include "collision.h"
#include "buildings.h"
#include <cmath>
#include <cstdlib>
#include <algorithm>

// =====================================================================
//  HELPERS
// =====================================================================

static float randomRange(float lo, float hi) {
    return lo + ((float)rand() / RAND_MAX) * (hi - lo);
}

static float smoothStep(float edge0, float edge1, float x) {
    float t = (x - edge0) / (edge1 - edge0);
    t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
    return t * t * (3.0f - 2.0f * t);
}

// Solid box (same as glutSolidCube with translate+scale) that is ALSO registered
// as a collider when the registration pass is running.
void solidBox(float cx, float cy, float cz, float sx, float sy, float sz) {
    glPushMatrix();
    glTranslatef(cx, cy, cz);
    glScalef(sx, sy, sz);
    glutSolidCube(1.0);
    glPopMatrix();
    registerLocalBox(cx, cy, cz, sx, sy, sz);
}

void texturedSolidBox(float cx, float cy, float cz, float sx, float sy, float sz, GLuint tex, float u, float v) {
    glPushMatrix();
    glTranslatef(cx, cy, cz);
    drawTexturedBox(sx, sy, sz, tex, u, v);
    glPopMatrix();
    registerLocalBox(cx, cy, cz, sx, sy, sz);
}

// Glowing light bulb (not affected by scene lighting). Bigger at night.
static void drawLightBulb(float x, float y, float z, float r, float g, float b) {
    glColor3f(r, g, b);
    glPushMatrix();
    glTranslatef(x, y, z);
    glutSolidSphere(isNightMode ? 0.55 : 0.3, 6, 6);
    glPopMatrix();
}

// Ground strip that follows a path (used for curved taxiways and painted lines)
static void drawPathStrip(const GroundPath& p, float halfWidth, float height, GLuint tex, float tile) {
    if (p.count < 2) return;
    bindTexture(tex);
    glBegin(GL_QUAD_STRIP);
    glNormal3f(0.0f, 1.0f, 0.0f);
    float along = 0.0f;
    for (int i = 0; i < p.count; i++) {
        int a = (i == 0) ? 0 : i - 1;
        int b = (i == p.count - 1) ? i : i + 1;
        float dx = p.pts[b].x - p.pts[a].x, dz = p.pts[b].z - p.pts[a].z;
        float len = std::sqrt(dx * dx + dz * dz);
        if (len < 1e-4f) len = 1.0f;
        float nx = -dz / len, nz = dx / len;            // perpendicular direction
        if (i > 0) {
            float sx = p.pts[i].x - p.pts[i - 1].x, sz = p.pts[i].z - p.pts[i - 1].z;
            along += std::sqrt(sx * sx + sz * sz);
        }
        glTexCoord2f(0.0f, along / tile);
        glVertex3f(p.pts[i].x + nx * halfWidth, height, p.pts[i].z + nz * halfWidth);
        glTexCoord2f(2.0f * halfWidth / tile, along / tile);
        glVertex3f(p.pts[i].x - nx * halfWidth, height, p.pts[i].z - nz * halfWidth);
    }
    glEnd();
    unbindTexture();
}

static void groundRect(float x1, float z1, float x2, float z2, float h) {
    glBegin(GL_QUADS);
    glNormal3f(0.0f, 1.0f, 0.0f);
    glVertex3f(x1, h, z2);
    glVertex3f(x2, h, z2);
    glVertex3f(x2, h, z1);
    glVertex3f(x1, h, z1);
    glEnd();
}

// =====================================================================
//  RECURSIVE TERRAIN (midpoint displacement)
// =====================================================================

const int TERRAIN_GRID = 129;                       // 2^7 + 1 points per side
static float heightMap[TERRAIN_GRID][TERRAIN_GRID];
static bool  heightSet[TERRAIN_GRID][TERRAIN_GRID];
static GLuint terrainList = 0;
static const float TERRAIN_CELL = (2.0f * WORLD_HALF_SIZE) / (TERRAIN_GRID - 1);

static void setHeightOnce(int x, int z, float h) {
    if (!heightSet[x][z]) {           // shared edge points are only set once so squares join up
        heightMap[x][z] = h;
        heightSet[x][z] = true;
    }
}

// RECURSIVE MIDPOINT DISPLACEMENT
// The square (x0,z0)-(x1,z1) gets new points in the middle of each edge and in the
// centre. Each new height = average of its neighbours + a random offset. Then the
// function calls itself on the 4 smaller squares with a smaller random offset,
// which produces natural-looking rolling hills.
void subdivideTerrain(int x0, int z0, int x1, int z1, float roughness) {
    if (x1 - x0 < 2) return;                                     // base case: cannot split further

    int mx = (x0 + x1) / 2, mz = (z0 + z1) / 2;
    float a = heightMap[x0][z0], b = heightMap[x1][z0];
    float c = heightMap[x0][z1], d = heightMap[x1][z1];

    setHeightOnce(mx, z0, (a + b) * 0.5f + randomRange(-roughness, roughness) * 0.5f);
    setHeightOnce(mx, z1, (c + d) * 0.5f + randomRange(-roughness, roughness) * 0.5f);
    setHeightOnce(x0, mz, (a + c) * 0.5f + randomRange(-roughness, roughness) * 0.5f);
    setHeightOnce(x1, mz, (b + d) * 0.5f + randomRange(-roughness, roughness) * 0.5f);
    setHeightOnce(mx, mz, (a + b + c + d) * 0.25f + randomRange(-roughness, roughness));

    float r = roughness * 0.55f;                                 // smaller bumps at smaller scales
    subdivideTerrain(x0, z0, mx, mz, r);                         // 4 recursive calls
    subdivideTerrain(mx, z0, x1, mz, r);
    subdivideTerrain(x0, mz, mx, z1, r);
    subdivideTerrain(mx, mz, x1, z1, r);
}

// 0 inside the airport (flat), 1 far away (full hills).
// The runway approach/departure corridor and the access road are also kept flat.
static float terrainMask(float x, float z) {
    float dx = std::max(std::max((FENCE_MIN_X - 20.0f) - x, x - (FENCE_MAX_X + 20.0f)), 0.0f);
    float dz = std::max(std::max((FENCE_MIN_Z - 20.0f) - z, z - (FENCE_MAX_Z + 20.0f)), 0.0f);
    float m = smoothStep(0.0f, 140.0f, std::sqrt(dx * dx + dz * dz));
    m *= smoothStep(70.0f, 170.0f, std::fabs(x));                       // runway corridor
    if (x > 0.0f) m *= smoothStep(15.0f, 60.0f, std::fabs(z + 2.0f));   // access road corridor
    // landside district (hotel + office towers) outside the east fence
    float cx = std::max(std::max(CITY_X_MIN - x, x - CITY_X_MAX), 0.0f);
    float cz = std::max(std::max(CITY_Z_MIN - z, z - CITY_Z_MAX), 0.0f);
    m *= smoothStep(0.0f, 80.0f, std::sqrt(cx * cx + cz * cz));
    return m;
}

static void buildTerrain() {
    for (int i = 0; i < TERRAIN_GRID; i++)
        for (int j = 0; j < TERRAIN_GRID; j++) heightSet[i][j] = false;

    int n = TERRAIN_GRID - 1;
    heightMap[0][0] = randomRange(10, 60); heightSet[0][0] = true;
    heightMap[n][0] = randomRange(10, 60); heightSet[n][0] = true;
    heightMap[0][n] = randomRange(10, 60); heightSet[0][n] = true;
    heightMap[n][n] = randomRange(10, 60); heightSet[n][n] = true;

    subdivideTerrain(0, 0, n, n, 90.0f);

    // Apply the mask so the airport itself stays flat
    for (int i = 0; i < TERRAIN_GRID; i++) {
        for (int j = 0; j < TERRAIN_GRID; j++) {
            float x = -WORLD_HALF_SIZE + i * TERRAIN_CELL;
            float z = -WORLD_HALF_SIZE + j * TERRAIN_CELL;
            heightMap[i][j] = (std::max(heightMap[i][j], 0.0f) * 0.9f + 15.0f) * terrainMask(x, z);
        }
    }
}

float getTerrainHeight(float x, float z) {
    float gx = (x + WORLD_HALF_SIZE) / TERRAIN_CELL;
    float gz = (z + WORLD_HALF_SIZE) / TERRAIN_CELL;
    if (gx < 0) gx = 0; if (gz < 0) gz = 0;
    if (gx > TERRAIN_GRID - 1.001f) gx = TERRAIN_GRID - 1.001f;
    if (gz > TERRAIN_GRID - 1.001f) gz = TERRAIN_GRID - 1.001f;
    int i = (int)gx, j = (int)gz;
    float tx = gx - i, tz = gz - j;
    // Bilinear interpolation between the 4 surrounding grid heights
    float h0 = heightMap[i][j] * (1 - tx) + heightMap[i + 1][j] * tx;
    float h1 = heightMap[i][j + 1] * (1 - tx) + heightMap[i + 1][j + 1] * tx;
    return h0 * (1 - tz) + h1 * tz;
}

static void terrainVertex(int i, int j) {
    float x = -WORLD_HALF_SIZE + i * TERRAIN_CELL;
    float z = -WORLD_HALF_SIZE + j * TERRAIN_CELL;
    int il = std::max(i - 1, 0), ir = std::min(i + 1, TERRAIN_GRID - 1);
    int jd = std::max(j - 1, 0), ju = std::min(j + 1, TERRAIN_GRID - 1);
    // Normal from the slope in X and Z (central differences)
    float nx = heightMap[il][j] - heightMap[ir][j];
    float nz = heightMap[i][jd] - heightMap[i][ju];
    float ny = 2.0f * TERRAIN_CELL;
    float len = std::sqrt(nx * nx + ny * ny + nz * nz);
    glNormal3f(nx / len, ny / len, nz / len);
    glTexCoord2f(x / 25.0f, z / 25.0f);
    glVertex3f(x, heightMap[i][j], z);
}

static void compileTerrainList() {
    terrainList = glGenLists(1);
    glNewList(terrainList, GL_COMPILE);
    bindTexture(texGrass);
    for (int j = 0; j < TERRAIN_GRID - 1; j++) {
        glBegin(GL_TRIANGLE_STRIP);
        for (int i = 0; i < TERRAIN_GRID; i++) {
            terrainVertex(i, j + 1);
            terrainVertex(i, j);
        }
        glEnd();
    }
    unbindTexture();
    glEndList();
}

void drawTerrain() {
    if (texGrass) glColor3f(1.0f, 1.0f, 1.0f);
    else glColor3f(0.25f, 0.65f, 0.25f);
    glCallList(terrainList);
}

// =====================================================================
//  RECURSIVE FRACTAL TREES
// =====================================================================

static GLuint fractalTreeLists[3] = { 0, 0, 0 };

// Draws one branch along +Y and then recursively draws 3 smaller branches at its tip.
// depth == 0 is the base case: a leaf cluster.
void drawFractalBranch(GLUquadric* q, float length, float radius, int depth, int variant) {
    // The branch itself (a tapered cylinder)
    glColor3f(0.36f, 0.24f, 0.12f);
    glPushMatrix();
    glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
    gluCylinder(q, radius, radius * 0.7f, length, 6, 1);
    glPopMatrix();

    glTranslatef(0.0f, length, 0.0f);        // move to the tip of this branch

    if (depth == 0) {                         // base case: leaves
        glColor3f(0.15f + 0.05f * variant, 0.45f + 0.08f * (variant % 2), 0.12f);
        glutSolidSphere(length * 1.1f, 7, 6);
        return;
    }

    for (int i = 0; i < 3; i++) {             // recursive case: 3 child branches
        glPushMatrix();
        glRotatef(i * 120.0f + variant * 37.0f + depth * 25.0f, 0.0f, 1.0f, 0.0f);  // spread around the trunk
        glRotatef(25.0f + (i % 2) * 10.0f, 0.0f, 0.0f, 1.0f);                         // tilt outwards
        drawFractalBranch(q, length * 0.72f, radius * 0.68f, depth - 1, variant);
        glPopMatrix();
    }
}

static void compileFractalTrees() {
    GLUquadric* q = gluNewQuadric();
    for (int v = 0; v < 3; v++) {
        fractalTreeLists[v] = glGenLists(1);
        glNewList(fractalTreeLists[v], GL_COMPILE);
        glPushMatrix();
        drawFractalBranch(q, 4.5f, 0.45f, 4, v);   // recursion depth 4 = 81 leaf clusters
        glPopMatrix();
        glEndList();
    }
    gluDeleteQuadric(q);
}

void drawFractalTree(float x, float z, float scale, int variant) {
    glPushMatrix();
    glTranslatef(x, getTerrainHeight(x, z), z);
    glScalef(scale, scale, scale);
    glCallList(fractalTreeLists[variant % 3]);
    registerLocalBox(0.0f, 6.5f, 0.0f, 9.0f, 13.0f, 9.0f);
    glPopMatrix();
}

// =====================================================================
//  RECURSIVE CLOUDS
// =====================================================================

const int NUM_CLOUDS = 14;
static GLuint cloudLists[NUM_CLOUDS];
static float cloudX[NUM_CLOUDS], cloudY[NUM_CLOUDS], cloudZ[NUM_CLOUDS];

static float seededRandom(unsigned int& seed) {
    seed = seed * 1103515245u + 12345u;      // simple linear congruential generator
    return ((seed >> 16) & 0x7FFF) / 32767.0f;
}

// Each puff draws a sphere and then recursively surrounds itself with 4 smaller puffs
void drawCloudPuff(float radius, int depth, unsigned int& seed) {
    glutSolidSphere(radius, 10, 8);
    if (depth == 0) return;                                  // base case
    for (int i = 0; i < 4; i++) {
        float angle = seededRandom(seed) * 2.0f * PI;
        float dist = radius * (0.7f + 0.4f * seededRandom(seed));
        float dy = radius * (seededRandom(seed) - 0.35f) * 0.5f;
        glPushMatrix();
        glTranslatef(std::cos(angle) * dist, dy, std::sin(angle) * dist * 0.6f);
        drawCloudPuff(radius * 0.62f, depth - 1, seed);      // recursive call
        glPopMatrix();
    }
}

static void compileClouds() {
    for (int c = 0; c < NUM_CLOUDS; c++) {
        unsigned int seed = 1000u + c * 7919u;
        cloudLists[c] = glGenLists(1);
        glNewList(cloudLists[c], GL_COMPILE);
        glPushMatrix();
        glScalef(1.6f, 0.7f, 1.0f);                         // flatten into a cloud shape
        drawCloudPuff(14.0f, 3, seed);
        glPopMatrix();
        glEndList();
        cloudX[c] = randomRange(-700.0f, 700.0f);
        cloudY[c] = randomRange(160.0f, 230.0f);
        cloudZ[c] = randomRange(-700.0f, 700.0f);
    }
}

void drawClouds() {
    if (isNightMode) glColor3f(0.25f, 0.27f, 0.32f);
    else glColor3f(1.0f, 1.0f, 1.0f);
    for (int c = 0; c < NUM_CLOUDS; c++) {
        glPushMatrix();
        glTranslatef(cloudX[c], cloudY[c], cloudZ[c]);
        glCallList(cloudLists[c]);
        glPopMatrix();
    }
}

// =====================================================================
//  LAYOUT GENERATION
// =====================================================================

static bool nearPoint(float x, float z, float px, float pz, float r) {
    return (x - px) * (x - px) + (z - pz) * (z - pz) < r * r;
}

void generateEnvironmentLayout() {
    srand(12345);
    buildTerrain();

    for (int i = 0; i < NUM_ENV_OBJECTS; i++) {
        float x, z;
        bool ok = false;
        while (!ok) {
            if (i < 70) {               // west side of the airfield, inside the fence
                x = randomRange(FENCE_MIN_X + 8.0f, -60.0f);
                z = randomRange(FENCE_MIN_Z + 8.0f, FENCE_MAX_Z - 8.0f);
            }
            else {                      // forest on the hills outside the fence
                x = randomRange(-480.0f, 480.0f);
                z = randomRange(-480.0f, 480.0f);
            }
            ok = true;
            if (nearPoint(x, z, -150.0f, 60.0f, 22.0f)) ok = false;            // tall building
            if (nearPoint(x, z, -130.0f, -130.0f, 10.0f)) ok = false;          // signal towers
            if (nearPoint(x, z, -150.0f, 160.0f, 10.0f)) ok = false;
            if (nearPoint(x, z, -34.0f, -120.0f, 8.0f)) ok = false;            // windsock
            if (std::fabs(z + 2.0f) < 14.0f && x > 200.0f) ok = false;        // access road
            if (x > -205.0f && x < -110.0f && z < -145.0f) ok = false;        // cargo terminal + apron
            if (x > -100.0f && x < -45.0f && z > -12.0f && z < 34.0f) ok = false;   // fire station
            if (x > CITY_X_MIN - 15.0f && x < CITY_X_MAX + 15.0f && z > CITY_Z_MIN - 15.0f && z < CITY_Z_MAX + 15.0f) ok = false;   // city
            if (i >= 70) {
                bool insideFence = x > FENCE_MIN_X - 15 && x < FENCE_MAX_X + 15 && z > FENCE_MIN_Z - 15 && z < FENCE_MAX_Z + 15;
                if (insideFence || std::fabs(x) < 110.0f) ok = false;
            }
        }
        envObjects[i].x = x;
        envObjects[i].z = z;
        envObjects[i].type = (i < 70) ? rand() % 4 : (rand() % 2 == 0 ? 1 : 3);
        envObjects[i].scale = 0.8f + randomRange(0.0f, 0.5f);
        envObjects[i].variant = rand() % 3;
    }

    compileTerrainList();
    compileFractalTrees();
    compileClouds();
}

// Jet bridge extension (0 = retracted, 1 = docked to the airplane door)
static float bridgeExtension[NUM_STANDS] = { 1.0f, 1.0f, 1.0f, 0.0f };

void updateEnvironment() {
    for (int c = 0; c < NUM_CLOUDS; c++) {
        cloudX[c] += 0.06f;                                  // wind drift
        if (cloudX[c] > 750.0f) cloudX[c] = -750.0f;
    }
    for (int s = 0; s < NUM_STANDS; s++) {
        int occupant = standOccupant[s];
        bool docked = occupant >= 0 && fleet[occupant].state == AC_PARKED;
        float target = docked ? 1.0f : 0.0f;
        if (bridgeExtension[s] < target) bridgeExtension[s] = std::min(target, bridgeExtension[s] + 0.008f);
        if (bridgeExtension[s] > target) bridgeExtension[s] = std::max(target, bridgeExtension[s] - 0.02f);
    }
}

// =====================================================================
//  RUNWAY
// =====================================================================

// Seven-segment style painted number. angleDeg rotates the digit on the ground
// so that it reads correctly for a pilot approaching from that direction.
void drawSevenSegmentDigit(int digit, float cx, float cz, float w, float h, float angleDeg) {
    //                          a  b  c  d  e  f  g
    static const int segs[10][7] = {
        {1,1,1,1,1,1,0}, {0,1,1,0,0,0,0}, {1,1,0,1,1,0,1}, {1,1,1,1,0,0,1}, {0,1,1,0,0,1,1},
        {1,0,1,1,0,1,1}, {1,0,1,1,1,1,1}, {1,1,1,0,0,0,0}, {1,1,1,1,1,1,1}, {1,1,1,1,0,1,1} };
    float t = w * 0.2f;   // stroke thickness
    // segment rectangles in (u = right, v = up) digit space: u1, v1, u2, v2
    float rects[7][4] = {
        { -w / 2, h / 2 - t, w / 2, h / 2 },     // a top
        { w / 2 - t, 0, w / 2, h / 2 },          // b upper right
        { w / 2 - t, -h / 2, w / 2, 0 },         // c lower right
        { -w / 2, -h / 2, w / 2, -h / 2 + t },   // d bottom
        { -w / 2, -h / 2, -w / 2 + t, 0 },       // e lower left
        { -w / 2, 0, -w / 2 + t, h / 2 },        // f upper left
        { -w / 2, -t / 2, w / 2, t / 2 } };      // g middle
    glPushMatrix();
    glTranslatef(cx, 0.12f, cz);
    glRotatef(angleDeg, 0.0f, 1.0f, 0.0f);
    // digit space: u -> -X (pilot's right when facing +Z), v -> +Z (forward)
    for (int s = 0; s < 7; s++) {
        if (!segs[digit][s]) continue;
        glBegin(GL_QUADS);
        glNormal3f(0.0f, 1.0f, 0.0f);
        glVertex3f(-rects[s][0], 0.0f, rects[s][1]);
        glVertex3f(-rects[s][0], 0.0f, rects[s][3]);
        glVertex3f(-rects[s][2], 0.0f, rects[s][3]);
        glVertex3f(-rects[s][2], 0.0f, rects[s][1]);
        glEnd();
    }
    glPopMatrix();
}

void drawRunway() {
    // Asphalt surface
    if (texAsphalt) glColor3f(0.85f, 0.85f, 0.88f);
    else glColor3f(0.2f, 0.2f, 0.22f);
    drawTexturedGroundQuad(-RUNWAY_HALF_WIDTH - 2.0f, RUNWAY_Z_START - 8.0f, RUNWAY_HALF_WIDTH + 2.0f, RUNWAY_Z_END + 8.0f, 0.05f, texAsphalt, 20.0f);

    glColor3f(0.95f, 0.95f, 0.95f);
    const float H = 0.12f;

    // Side stripes
    groundRect(-RUNWAY_HALF_WIDTH + 0.6f, RUNWAY_Z_START, -RUNWAY_HALF_WIDTH + 1.3f, RUNWAY_Z_END, H);
    groundRect(RUNWAY_HALF_WIDTH - 1.3f, RUNWAY_Z_START, RUNWAY_HALF_WIDTH - 0.6f, RUNWAY_Z_END, H);

    // Threshold "piano keys" at both ends
    for (int end = 0; end < 2; end++) {
        float z1 = end == 0 ? RUNWAY_Z_START + 2.0f : RUNWAY_Z_END - 22.0f;
        float z2 = z1 + 20.0f;
        for (int k = 0; k < 6; k++) {
            float x = 3.0f + k * 2.6f;
            groundRect(x, z1, x + 1.6f, z2, H);
            groundRect(-x - 1.6f, z1, -x, z2, H);
        }
    }

    // Runway designators: "36" at the south end, "18" at the north end
    drawSevenSegmentDigit(3, 4.5f, RUNWAY_Z_START + 34.0f, 6.0f, 12.0f, 0.0f);
    drawSevenSegmentDigit(6, -4.5f, RUNWAY_Z_START + 34.0f, 6.0f, 12.0f, 0.0f);
    drawSevenSegmentDigit(1, -4.5f, RUNWAY_Z_END - 34.0f, 6.0f, 12.0f, 180.0f);
    drawSevenSegmentDigit(8, 4.5f, RUNWAY_Z_END - 34.0f, 6.0f, 12.0f, 180.0f);

    // Centre line dashes
    for (float z = RUNWAY_Z_START + 50.0f; z < RUNWAY_Z_END - 50.0f; z += 24.0f) {
        groundRect(-0.45f, z, 0.45f, z + 12.0f, H);
    }

    // Aiming point and touchdown zone markings at both ends
    for (int end = 0; end < 2; end++) {
        float dir = end == 0 ? 1.0f : -1.0f;
        float zStart = end == 0 ? RUNWAY_Z_START : RUNWAY_Z_END;
        float aimZ = zStart + dir * 60.0f;
        groundRect(5.0f, std::min(aimZ, aimZ + dir * 15.0f), 8.5f, std::max(aimZ, aimZ + dir * 15.0f), H);
        groundRect(-8.5f, std::min(aimZ, aimZ + dir * 15.0f), -5.0f, std::max(aimZ, aimZ + dir * 15.0f), H);
        for (int k = 0; k < 2; k++) {
            float tz = zStart + dir * (90.0f + k * 20.0f);
            float za = std::min(tz, tz + dir * 8.0f), zb = std::max(tz, tz + dir * 8.0f);
            groundRect(5.0f, za, 6.2f, zb, H);
            groundRect(7.0f, za, 8.2f, zb, H);
            groundRect(-6.2f, za, -5.0f, zb, H);
            groundRect(-8.2f, za, -7.0f, zb, H);
        }
    }
}

// =====================================================================
//  TAXIWAYS, APRON AND MARKINGS
// =====================================================================

static void makePath(GroundPath& p, const float* xz, int n) {
    p.count = 0;
    for (int i = 0; i < n; i++) addPathPoint(p, xz[i * 2], xz[i * 2 + 1]);
    smoothPathRecursive(p, 3);
}

void drawTaxiwaysAndApron() {
    static bool built = false;
    static GroundPath entryPath, exitPath, departureLink, leadIn[NUM_STANDS], apronLane;
    if (!built) {
        float entry[] = { TAXIWAY_X, -140.0f, 56.0f, -156.0f, 48.0f, ENTRY_CONNECTOR_Z, 14.0f, ENTRY_CONNECTOR_Z, 2.0f, -154.0f, 0.0f, -146.0f };
        float exitXZ[] = { 0.0f, EXIT_RUNWAY_Z - 10.0f, 0.0f, EXIT_RUNWAY_Z, 8.0f, EXIT_RUNWAY_Z + 16.0f, 30.0f, EXIT_TAXIWAY_Z + 6.0f, 52.0f, EXIT_TAXIWAY_Z + 4.0f, TAXIWAY_X, EXIT_TAXIWAY_Z - 8.0f, TAXIWAY_X, EXIT_TAXIWAY_Z - 20.0f };
        float link[] = { 96.0f, -80.0f, 96.0f, -86.0f, 84.0f, -102.0f, 62.0f, -116.0f, TAXIWAY_X, -140.0f };
        float lane[] = { 96.0f, APRON_Z_MAX - 8.0f, 96.0f, -86.0f, 84.0f, -102.0f, 62.0f, -116.0f, TAXIWAY_X, -140.0f };
        makePath(entryPath, entry, 6);
        makePath(exitPath, exitXZ, 7);
        makePath(departureLink, link, 5);
        makePath(apronLane, lane, 5);
        for (int s = 0; s < NUM_STANDS; s++) {
            float sz = STAND_Z[s];
            float li[] = { TAXIWAY_X, sz + 12.0f, 66.0f, sz, 90.0f, sz, STAND_X + 12.0f, sz };
            makePath(leadIn[s], li, 4);
        }
        built = true;
    }

    // ---- Paved surfaces ----
    if (texAsphalt) glColor3f(0.8f, 0.8f, 0.82f);
    else glColor3f(0.22f, 0.22f, 0.24f);
    drawTexturedGroundQuad(TAXIWAY_X - TAXIWAY_HALF_WIDTH, TAXIWAY_Z_START, TAXIWAY_X + TAXIWAY_HALF_WIDTH, TAXIWAY_Z_END, 0.05f, texAsphalt, 20.0f);
    drawPathStrip(entryPath, TAXIWAY_HALF_WIDTH, 0.06f, texAsphalt, 20.0f);
    drawPathStrip(exitPath, TAXIWAY_HALF_WIDTH, 0.06f, texAsphalt, 20.0f);
    drawPathStrip(departureLink, TAXIWAY_HALF_WIDTH + 1.0f, 0.04f, texAsphalt, 20.0f);

    // Concrete apron
    if (texConcrete) glColor3f(0.95f, 0.95f, 0.95f);
    else glColor3f(0.55f, 0.56f, 0.58f);
    drawTexturedGroundQuad(APRON_X_MIN, APRON_Z_MIN, APRON_X_MAX + 8.0f, APRON_Z_MAX, 0.09f, texConcrete, 30.0f);

    // ---- Yellow guidance lines ----
    const float LINE_H = 0.14f;
    glColor3f(0.95f, 0.78f, 0.05f);
    groundRect(TAXIWAY_X - 0.25f, TAXIWAY_Z_START + 12.0f, TAXIWAY_X + 0.25f, TAXIWAY_Z_END, LINE_H);
    drawPathStrip(entryPath, 0.25f, LINE_H, 0, 1.0f);
    drawPathStrip(exitPath, 0.25f, LINE_H, 0, 1.0f);
    drawPathStrip(apronLane, 0.25f, LINE_H, 0, 1.0f);
    for (int s = 0; s < NUM_STANDS; s++) {
        drawPathStrip(leadIn[s], 0.25f, LINE_H, 0, 1.0f);
        // Stop bar where the nose wheel must stop, and stand number
        groundRect(STAND_X + 12.0f, STAND_Z[s] - 3.0f, STAND_X + 12.8f, STAND_Z[s] + 3.0f, LINE_H);
        drawSevenSegmentDigit(s + 1, STAND_X - 24.0f, STAND_Z[s] + 8.0f, 3.0f, 5.0f, 90.0f);
        // Red safety area outline around the stand
        glColor3f(0.8f, 0.1f, 0.1f);
        float zMin = STAND_Z[s] - 16.0f, zMax = STAND_Z[s] + 16.0f;
        groundRect(STAND_X - 16.0f, zMin, STAND_X + 16.0f, zMin + 0.4f, LINE_H);
        groundRect(STAND_X - 16.0f, zMax - 0.4f, STAND_X + 16.0f, zMax, LINE_H);
        glColor3f(0.95f, 0.78f, 0.05f);
    }

    // Holding position marking: 2 solid + 2 dashed lines across the entry taxiway
    float hx = HOLD_SHORT_X - 14.0f;
    float zA = ENTRY_CONNECTOR_Z - TAXIWAY_HALF_WIDTH, zB = ENTRY_CONNECTOR_Z + TAXIWAY_HALF_WIDTH;
    groundRect(hx, zA, hx + 0.3f, zB, LINE_H);
    groundRect(hx + 0.6f, zA, hx + 0.9f, zB, LINE_H);
    for (float z = zA; z < zB; z += 2.0f) {
        groundRect(hx - 0.9f, z, hx - 0.6f, z + 1.0f, LINE_H);
        groundRect(hx - 1.5f, z, hx - 1.2f, z + 1.0f, LINE_H);
    }

    // White dashed service road lines
    glColor3f(0.9f, 0.9f, 0.9f);
    for (float z = APRON_Z_MIN + 5.0f; z < APRON_Z_MAX - 5.0f; z += 6.0f) {
        groundRect(81.0f, z, 81.3f, z + 3.0f, LINE_H);
        groundRect(87.0f, z, 87.3f, z + 3.0f, LINE_H);
        groundRect(155.0f, z, 155.3f, z + 3.0f, LINE_H);
        groundRect(161.0f, z, 161.3f, z + 3.0f, LINE_H);
    }

    // ---- Taxiway edge lights (blue) and exit centreline lights (green) ----
    glDisable(GL_LIGHTING);
    for (float z = TAXIWAY_Z_START + 20.0f; z <= TAXIWAY_Z_END; z += 15.0f) {
        if (std::fabs(z - EXIT_TAXIWAY_Z) > 20.0f) drawLightBulb(TAXIWAY_X - TAXIWAY_HALF_WIDTH - 0.8f, 0.3f, z, 0.1f, 0.3f, 1.0f);
        if (z > APRON_Z_MAX + 8.0f) drawLightBulb(TAXIWAY_X + TAXIWAY_HALF_WIDTH + 0.8f, 0.3f, z, 0.1f, 0.3f, 1.0f);
    }
    for (int i = 0; i < exitPath.count; i += 4) drawLightBulb(exitPath.pts[i].x, 0.15f, exitPath.pts[i].z, 0.1f, 1.0f, 0.3f);
    for (int i = 0; i < entryPath.count; i += 4) drawLightBulb(entryPath.pts[i].x, 0.15f, entryPath.pts[i].z, 0.1f, 1.0f, 0.3f);
    // Stop bar lights (red) across the holding position: lit while an airplane holds short
    bool stopBarOn = false;
    for (int i = 0; i < NUM_AIRCRAFT; i++) if (fleet[i].state == AC_HOLD_SHORT) stopBarOn = true;
    for (float z = zA + 1.0f; z < zB; z += 2.5f) {
        if (stopBarOn) drawLightBulb(hx - 3.0f, 0.3f, z, 1.0f, 0.05f, 0.05f);
        else drawLightBulb(hx - 3.0f, 0.3f, z, 0.25f, 0.05f, 0.05f);
    }
    glEnable(GL_LIGHTING);
}

// =====================================================================
//  LIGHTS
// =====================================================================

void drawRunwayLights() {
    glDisable(GL_LIGHTING);
    // White edge lights
    for (float z = RUNWAY_Z_START; z <= RUNWAY_Z_END; z += 20.0f) {
        drawLightBulb(-RUNWAY_HALF_WIDTH - 1.5f, 0.4f, z, 1.0f, 1.0f, 0.85f);
        drawLightBulb(RUNWAY_HALF_WIDTH + 1.5f, 0.4f, z, 1.0f, 1.0f, 0.85f);
    }
    // Green threshold lights (start) and red runway end lights
    for (float x = -RUNWAY_HALF_WIDTH; x <= RUNWAY_HALF_WIDTH; x += 3.0f) {
        drawLightBulb(x, 0.35f, RUNWAY_Z_START - 1.5f, 0.1f, 1.0f, 0.2f);
        drawLightBulb(x, 0.35f, RUNWAY_Z_END + 1.5f, 1.0f, 0.1f, 0.1f);
    }
    // Centre line lights (shown at night)
    if (isNightMode) {
        for (float z = RUNWAY_Z_START + 10.0f; z < RUNWAY_Z_END; z += 15.0f) {
            drawLightBulb(1.2f, 0.12f, z, 0.9f, 0.9f, 1.0f);
        }
    }
    glEnable(GL_LIGHTING);
}

void drawApproachLights() {
    // Rows of lights on poles before the threshold, with a moving strobe ("the rabbit")
    int strobeRow = (int)(animTime * 12.0f) % 8;
    for (int row = 0; row < 7; row++) {
        float z = RUNWAY_Z_START - 12.0f - row * 10.0f;
        float poleH = 0.8f + row * 0.15f;
        glColor3f(0.4f, 0.4f, 0.4f);
        glPushMatrix();
        glTranslatef(0.0f, poleH / 2.0f, z);
        glScalef(0.2f, poleH, 0.2f);
        glutSolidCube(1.0);
        glPopMatrix();

        glDisable(GL_LIGHTING);
        for (float x = -2.0f; x <= 2.0f; x += 1.0f) drawLightBulb(x, poleH, z, 1.0f, 1.0f, 0.8f);
        if (row == 3) {                                       // cross bar
            for (float x = -12.0f; x <= 12.0f; x += 1.5f) {
                if (std::fabs(x) > 2.5f) drawLightBulb(x, poleH, z, 1.0f, 1.0f, 0.8f);
            }
        }
        if (row == 6 - strobeRow) {                           // strobe travels towards the runway
            glColor3f(1.0f, 1.0f, 1.0f);
            glPushMatrix();
            glTranslatef(0.0f, poleH + 0.6f, z);
            glutSolidSphere(1.0, 8, 8);
            glPopMatrix();
        }
        glEnable(GL_LIGHTING);
    }
}

// Precision Approach Path Indicator: 4 lights beside the touchdown zone.
// Each light shows WHITE if the viewer is above its angle and RED if below.
// On the correct glide path you see 2 white + 2 red.
void drawPAPI() {
    const float angles[4] = { 6.5f, 6.17f, 5.83f, 5.5f };   // inner -> outer (degrees)
    for (int i = 0; i < 4; i++) {
        float x = -RUNWAY_HALF_WIDTH - 6.0f - i * 3.0f;
        float z = TOUCHDOWN_Z;
        glColor3f(0.3f, 0.3f, 0.3f);
        glPushMatrix();
        glTranslatef(x, 0.6f, z);
        glScalef(2.2f, 1.2f, 1.2f);
        glutSolidCube(1.0);
        glPopMatrix();

        float dx = camX - x, dz = camZ - z;
        float horizontal = std::sqrt(dx * dx + dz * dz);
        float viewAngle = std::atan2(camY - 1.0f, horizontal) / DEG2RAD;
        glDisable(GL_LIGHTING);
        if (viewAngle > angles[i]) glColor3f(1.0f, 1.0f, 1.0f);
        else glColor3f(1.0f, 0.1f, 0.1f);
        glPushMatrix();
        glTranslatef(x, 0.8f, z - 0.65f);
        glutSolidSphere(0.45, 8, 8);
        glPopMatrix();
        glEnable(GL_LIGHTING);
    }
}

void drawLighting() {
    if (!isNightMode) {
        // --- DAY TIME LIGHTING ---
        glClearColor(0.53f, 0.81f, 0.92f, 1.0f); // Bright blue sky

        GLfloat lightPos[] = { 300.0f, 500.0f, 200.0f, 0.0f }; // Sun (directional light)
        GLfloat lightAmbient[] = { 0.4f, 0.4f, 0.4f, 1.0f };
        GLfloat lightDiffuse[] = { 0.9f, 0.9f, 0.8f, 1.0f };

        glLightfv(GL_LIGHT0, GL_POSITION, lightPos);
        glLightfv(GL_LIGHT0, GL_AMBIENT, lightAmbient);
        glLightfv(GL_LIGHT0, GL_DIFFUSE, lightDiffuse);
    }
    else {
        // --- NIGHT TIME LIGHTING ---
        glClearColor(0.02f, 0.02f, 0.08f, 1.0f); // Dark night sky

        GLfloat lightPos[] = { -100.0f, 150.0f, -100.0f, 0.0f }; // Moon
        GLfloat lightAmbient[] = { 0.08f, 0.08f, 0.15f, 1.0f };  // Dim cool ambient light
        GLfloat lightDiffuse[] = { 0.2f, 0.25f, 0.4f, 1.0f };    // Soft blue moonlight

        glLightfv(GL_LIGHT0, GL_POSITION, lightPos);
        glLightfv(GL_LIGHT0, GL_AMBIENT, lightAmbient);
        glLightfv(GL_LIGHT0, GL_DIFFUSE, lightDiffuse);
    }

    glEnable(GL_LIGHT0);
    glEnable(GL_LIGHTING);
}

// =====================================================================
//  BUILDINGS
// =====================================================================

void drawControlTower(float x, float y, float z) {
    glPushMatrix();
    glTranslatef(x, y, z);
    setColliderName("Control tower");

    // Tower Body Shaft
    glColor3f(0.88f, 0.87f, 0.83f);
    solidBox(0.0f, 20.0f, 0.0f, 6.0f, 40.0f, 6.0f);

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

    //  windows on tower body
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

    // Cab floor
    glColor3f(0.85f, 0.85f, 0.85f);
    solidBox(0.0f, 40.5f, 0.0f, 8.5f, 1.0f, 8.5f);

    // Glass cab (8 sided)
    glColor3f(0.35f, 0.6f, 0.7f);
    GLUquadric* q = gluNewQuadric();
    glPushMatrix();
    glTranslatef(0.0f, 41.0f, 0.0f);
    glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
    gluCylinder(q, 4.6, 5.0, 3.5, 8, 1);
    glPopMatrix();
    gluDeleteQuadric(q);
    registerLocalBox(0.0f, 43.0f, 0.0f, 10.0f, 4.0f, 10.0f);

    // Roof
    glColor3f(0.2f, 0.45f, 0.55f);
    glPushMatrix();
    glTranslatef(0.0f, 44.5f, 0.0f);
    glRotatef(-90, 1.0, 0.0, 0.0);
    glutSolidCone(5.4, 3.0, 8, 4);
    glPopMatrix();

    // Rotating airport beacon (alternating green and white beams)
    glPushMatrix();
    glTranslatef(0.0f, 48.2f, 0.0f);
    glColor3f(0.2f, 0.2f, 0.2f);
    glPushMatrix(); glTranslatef(0.0f, -0.6f, 0.0f); glScalef(0.6f, 1.2f, 0.6f); glutSolidCube(1.0); glPopMatrix();
    glRotatef(beaconAngle, 0.0f, 1.0f, 0.0f);
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);          // additive glow
    glDepthMask(GL_FALSE);
    for (int beam = 0; beam < 2; beam++) {
        if (beam == 0) glColor4f(0.2f, 1.0f, 0.3f, isNightMode ? 0.45f : 0.15f);
        else glColor4f(1.0f, 1.0f, 1.0f, isNightMode ? 0.45f : 0.15f);
        glPushMatrix();
        glRotatef(beam * 180.0f, 0.0f, 1.0f, 0.0f);
        glTranslatef(0.0f, 0.0f, 25.0f);
        glRotatef(180.0f, 0.0f, 1.0f, 0.0f);
        glutSolidCone(3.0, 25.0, 12, 1);          // apex at the lamp, opening outwards
        glPopMatrix();
    }
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glColor3f(1.0f, 1.0f, 0.8f);
    glutSolidSphere(0.5, 8, 8);
    glEnable(GL_LIGHTING);
    glPopMatrix();

    glPopMatrix();
}

void drawTallBuilding(float x, float y, float z) {
    glPushMatrix();
    glTranslatef(x, y, z);
    setColliderName("Office tower");

    // Main Concrete Skyscraper Body with window facade texture
    if (texFacade) glColor3f(0.9f, 0.9f, 0.95f);
    else glColor3f(0.25f, 0.27f, 0.30f);
    texturedSolidBox(0.0f, 30.0f, 0.0f, 18.0f, 60.0f, 18.0f, texFacade, 3.0f, 10.0f);

    // Roof top equipment
    glColor3f(0.4f, 0.4f, 0.42f);
    solidBox(0.0f, 61.5f, 0.0f, 8.0f, 3.0f, 8.0f);

    // Lit windows at night
    if (isNightMode) {
        glDisable(GL_LIGHTING);
        glColor3f(0.95f, 0.90f, 0.50f); // Warm glowing window color
        float windowSize = 1.0f;
        for (float wy = 8.0f; wy <= 54.0f; wy += 4.0f) {
            for (float offset = -5.0f; offset <= 5.0f; offset += 4.0f) {
                if (((int)(wy + offset * 3)) % 3 == 0) continue;     // some windows dark
                glPushMatrix(); glTranslatef(offset, wy, 9.1f);  glScalef(windowSize, windowSize, 0.1f); glutSolidCube(1.0); glPopMatrix();
                glPushMatrix(); glTranslatef(offset, wy, -9.1f); glScalef(windowSize, windowSize, 0.1f); glutSolidCube(1.0); glPopMatrix();
                glPushMatrix(); glTranslatef(9.1f, wy, offset);  glScalef(0.1f, windowSize, windowSize); glutSolidCube(1.0); glPopMatrix();
                glPushMatrix(); glTranslatef(-9.1f, wy, offset); glScalef(0.1f, windowSize, windowSize); glutSolidCube(1.0); glPopMatrix();
            }
        }
        glEnable(GL_LIGHTING);
    }

    glPopMatrix();
}

// Glass concourse in front of the terminal with one jet bridge per gate
void drawConcourseAndJetBridges() {
    setColliderName("Gate concourse");
    if (texGlass) glColor3f(0.95f, 0.95f, 1.0f);
    else glColor3f(0.3f, 0.45f, 0.55f);
    texturedSolidBox(CONCOURSE_X + 5.0f, 4.5f, 0.0f, 10.0f, 9.0f, 190.0f, texGlass, 30.0f, 1.0f);
    glColor3f(0.75f, 0.75f, 0.78f);
    solidBox(CONCOURSE_X + 5.0f, 9.3f, 0.0f, 11.0f, 0.6f, 191.0f);         // roof
    // Link corridor to the main terminal
    if (texGlass) glColor3f(0.95f, 0.95f, 1.0f);
    float linkX1 = CONCOURSE_X + 10.0f, linkX2 = TERMINAL_X - TERMINAL_HALF_DEPTH;
    texturedSolidBox((linkX1 + linkX2) / 2.0f, 3.0f, 0.0f, linkX2 - linkX1, 6.0f, 8.0f, texGlass, 2.0f, 1.0f);

    // Jet bridges
    for (int s = 0; s < NUM_STANDS; s++) {
        float bz = STAND_Z[s] - 3.8f;
        float startX = CONCOURSE_X;
        float endX = 162.0f - bridgeExtension[s] * 13.5f;     // 162 retracted, 148.5 docked
        float length = startX - endX;

        // Tunnel
        glColor3f(0.78f, 0.78f, 0.8f);
        glPushMatrix();
        glTranslatef((startX + endX) / 2.0f, 5.0f, bz);
        glScalef(length, 2.8f, 2.6f);
        glutSolidCube(1.0);
        glPopMatrix();
        // Window strip
        glColor3f(0.2f, 0.3f, 0.4f);
        glPushMatrix();
        glTranslatef((startX + endX) / 2.0f, 5.4f, bz - 1.31f);
        glScalef(length - 1.0f, 0.8f, 0.05f);
        glutSolidCube(1.0);
        glPopMatrix();
        // Cab at the end
        glColor3f(0.55f, 0.55f, 0.6f);
        glPushMatrix();
        glTranslatef(endX + 0.8f, 5.0f, bz + 0.3f);
        glScalef(1.6f, 3.2f, 3.2f);
        glutSolidCube(1.0);
        glPopMatrix();
        // Support leg with wheels
        glColor3f(0.3f, 0.3f, 0.3f);
        glPushMatrix();
        glTranslatef(endX + 3.0f, 1.8f, bz);
        glScalef(0.4f, 3.6f, 0.4f);
        glutSolidCube(1.0);
        glPopMatrix();
        glColor3f(0.05f, 0.05f, 0.05f);
        glPushMatrix();
        glTranslatef(endX + 3.0f, 0.4f, bz);
        glScalef(1.6f, 0.8f, 1.0f);
        glutSolidCube(1.0);
        glPopMatrix();
    }
}

void drawHangarBay(float width, float depth, float height) {
    int slices = 24;
    float radius = width / 2.0f;

    // Arched Roof Outer Surface (corrugated metal texture)
    if (texHangar) glColor3f(0.95f, 0.95f, 1.0f);
    else glColor3f(0.55f, 0.58f, 0.62f);
    bindTexture(texHangar);
    glBegin(GL_QUAD_STRIP);
    for (int i = 0; i <= slices; i++) {
        float theta = (PI * i) / slices;
        float x = radius * std::cos(theta);
        float y = radius * std::sin(theta) + height;
        glNormal3f(std::cos(theta), std::sin(theta), 0.0f);
        glTexCoord2f(i * 0.5f, 0.0f);
        glVertex3f(x, y, -depth / 2.0f);
        glTexCoord2f(i * 0.5f, depth / 10.0f);
        glVertex3f(x, y, depth / 2.0f);
    }
    glEnd();

    // Side walls below the arch
    glBegin(GL_QUADS);
    for (int side = -1; side <= 1; side += 2) {
        glNormal3f((float)side, 0.0f, 0.0f);
        glTexCoord2f(0, 0);                glVertex3f(side * radius, 0.0f, -depth / 2.0f);
        glTexCoord2f(depth / 10.0f, 0);    glVertex3f(side * radius, 0.0f, depth / 2.0f);
        glTexCoord2f(depth / 10.0f, 1.0f); glVertex3f(side * radius, height, depth / 2.0f);
        glTexCoord2f(0, 1.0f);             glVertex3f(side * radius, height, -depth / 2.0f);
    }
    glEnd();
    unbindTexture();

    // Back Wall
    glColor3f(0.40f, 0.42f, 0.45f);
    glBegin(GL_POLYGON);
    glNormal3f(0.0f, 0.0f, -1.0f);
    for (int i = 0; i <= slices; i++) {
        float theta = (PI * i) / slices;
        glVertex3f(radius * std::cos(theta), radius * std::sin(theta) + height, -depth / 2.0f);
    }
    glVertex3f(-radius, 0.0f, -depth / 2.0f);
    glVertex3f(radius, 0.0f, -depth / 2.0f);
    glEnd();

    // Hangar colliders: the inside is hollow so the camera can fly in through the door.
    // The curved roof is approximated by boxes (side walls, shoulders, roof top).
    registerLocalBox(0.0f, (height + radius) / 2.0f, -depth / 2.0f, width, height + radius, 1.0f);     // back wall
    for (int side = -1; side <= 1; side += 2) {
        registerLocalBox(side * radius * 0.925f, (height + radius * 0.53f) / 2.0f, 0.0f, radius * 0.15f + 1.0f, height + radius * 0.53f, depth);
        registerLocalBox(side * radius * 0.675f, height + radius * 0.7f, 0.0f, radius * 0.35f, radius * 0.34f, depth);
    }
    registerLocalBox(0.0f, height + radius * 0.935f, 0.0f, radius, radius * 0.13f + 0.5f, depth);
}

void drawMaintenanceAreaAndHangars() {
    // Concrete Maintenance Apron
    if (texConcrete) glColor3f(0.85f, 0.85f, 0.85f);
    else glColor3f(0.40f, 0.42f, 0.44f);
    drawTexturedGroundQuad(APRON_X_MIN, MAINT_Z_MIN, 175.0f, MAINT_Z_MAX, 0.09f, texConcrete, 30.0f);

    // 2 Arched Hangars, doors open towards the taxiway (-X)
    float hangarZ[2] = { 130.0f, 180.0f };
    for (int i = 0; i < 2; i++) {
        setColliderName(i == 0 ? "Hangar 1" : "Hangar 2");
        glPushMatrix();
        glTranslatef(150.0f, 0.0f, hangarZ[i]);
        glRotatef(-90.0f, 0.0f, 1.0f, 0.0f);
        drawHangarBay(40.0f, 36.0f, 6.0f);
        glPopMatrix();
    }

    // Airplane under maintenance inside Hangar 2 (static, so it is a static collider)
    setColliderName("Maintenance airplane");
    glPushMatrix();
    glTranslatef(148.0f, AIRCRAFT_GROUND_Y, 180.0f);
    glRotatef(270.0f, 0.0f, 1.0f, 0.0f);
    drawAirplane(0.0f, true, false, 3, false);
    registerLocalBox(0.0f, -0.8f, 0.25f, 4.8f, 6.4f, 24.5f);    // fuselage
    registerLocalBox(0.0f, -0.6f, -0.5f, 28.0f, 2.0f, 5.4f);    // wings
    registerLocalBox(0.0f, 2.55f, -9.55f, 12.4f, 5.7f, 4.5f);   // tail
    glPopMatrix();
}

void drawTerminalAccessRoad() {
    glColor3f(0.75f, 0.75f, 0.78f);
    if (!texAsphalt) glColor3f(0.18f, 0.18f, 0.2f);
    drawTexturedGroundQuad(TERMINAL_X + TERMINAL_HALF_DEPTH + 18.0f, -6.0f, WORLD_HALF_SIZE, 2.0f, 0.06f, texAsphalt, 15.0f);

    glColor3f(0.9f, 0.9f, 0.9f);
    for (float x = TERMINAL_X + TERMINAL_HALF_DEPTH + 24.0f; x <= WORLD_HALF_SIZE; x += 12.0f) {
        groundRect(x - 3.0f, -2.3f, x + 3.0f, -1.7f, 0.12f);
    }
}

void drawSignalTower(float x, float z) {
    glPushMatrix();
    glTranslatef(x, 0.0f, z);
    setColliderName("Radar tower");

    // Lattice Tower Structure (Truss)
    glColor3f(0.7f, 0.15f, 0.15f); // Red/White Aviation Color Scheme

    float postOffset = 1.5f;
    float towerHeight = 35.0f;
    registerLocalBox(0.0f, towerHeight / 2.0f, 0.0f, 3.0f, towerHeight, 3.0f);

    glDisable(GL_LIGHTING);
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
    glEnable(GL_LIGHTING);

    // Top Equipment Platform
    glColor3f(0.3f, 0.3f, 0.3f);
    solidBox(0.0f, towerHeight, 0.0f, 3.0f, 0.4f, 3.0f);

    // Rotating Radar Dish / Antenna Assembly
    glPushMatrix();
    glTranslatef(0.0f, towerHeight + 1.5f, 0.0f);
    glRotatef(antennaAngle, 0.0f, 1.0f, 0.0f); // Continuous rotation around Y-axis

    glColor3f(0.2f, 0.2f, 0.2f);
    glPushMatrix();
    glScalef(0.6f, 2.0f, 0.6f);
    glutSolidCube(1.0);
    glPopMatrix();

    glColor3f(0.9f, 0.9f, 0.95f);
    glPushMatrix();
    glTranslatef(0.0f, 1.0f, 0.5f);
    glRotatef(15.0f, 1.0f, 0.0f, 0.0f);
    glScalef(4.0f, 1.5f, 0.4f);
    glutSolidSphere(1.0, 12, 12);
    glPopMatrix();

    // Red obstruction light on the tip (blinks)
    glDisable(GL_LIGHTING);
    if (std::fmod(animTime, 1.5f) < 0.75f) glColor3f(1.0f, 0.1f, 0.1f);
    else glColor3f(0.3f, 0.0f, 0.0f);
    glPushMatrix();
    glTranslatef(0.0f, 1.2f, 2.2f);
    glutSolidSphere(0.3, 8, 8);
    glPopMatrix();
    glEnable(GL_LIGHTING);

    glPopMatrix(); // End rotation
    glPopMatrix();
}

void drawLampTower(float x, float z) {
    glPushMatrix();
    glTranslatef(x, 0.0f, z);
    setColliderName("Flood light mast");

    // High Mast Pole
    glColor3f(0.35f, 0.38f, 0.40f);
    solidBox(0.0f, 10.0f, 0.0f, 0.8f, 20.0f, 0.8f);

    // Top Floodlight Bar
    solidBox(0.0f, 20.0f, 0.0f, 4.0f, 0.5f, 1.0f);

    // 3 Light Bulbs / Fixtures
    float lampOffsets[3] = { -1.5f, 0.0f, 1.5f };
    glDisable(GL_LIGHTING);
    for (int i = 0; i < 3; i++) {
        if (isNightMode) glColor3f(1.0f, 1.0f, 0.8f);
        else glColor3f(0.75f, 0.75f, 0.65f);
        glPushMatrix();
        glTranslatef(lampOffsets[i], 19.5f, 0.4f);
        glutSolidSphere(0.4, 8, 8);
        glPopMatrix();
    }
    glEnable(GL_LIGHTING);

    glPopMatrix();
}

// Windsock: the sock points downwind and flutters (wind blows from the north, so planes use runway 36)
void drawWindsock(float x, float z) {
    glPushMatrix();
    glTranslatef(x, 0.0f, z);
    setColliderName("Windsock");

    glColor3f(0.85f, 0.85f, 0.85f);
    solidBox(0.0f, 4.0f, 0.0f, 0.3f, 8.0f, 0.3f);

    glTranslatef(0.0f, 7.6f, 0.0f);
    float flutter = 8.0f * std::sin(animTime * 4.0f);
    glRotatef(180.0f + flutter, 0.0f, 1.0f, 0.0f);       // points towards -Z (downwind)
    glRotatef(10.0f + 3.0f * std::sin(animTime * 7.0f), 1.0f, 0.0f, 0.0f);

    // 5 orange/white bands, getting narrower towards the tail
    GLUquadric* q = gluNewQuadric();
    for (int band = 0; band < 5; band++) {
        if (band % 2 == 0) glColor3f(1.0f, 0.4f, 0.05f);
        else glColor3f(1.0f, 1.0f, 1.0f);
        float r1 = 0.8f - band * 0.1f, r2 = 0.8f - (band + 1) * 0.1f;
        gluCylinder(q, r1, r2, 0.9, 12, 1);
        glTranslatef(0.0f, 0.0f, 0.9f);
    }
    gluDeleteQuadric(q);
    glPopMatrix();
}

void drawPerimeterFenceAndGates() {
    float minX = FENCE_MIN_X, maxX = FENCE_MAX_X;
    float minZ = FENCE_MIN_Z, maxZ = FENCE_MAX_Z;
    float fenceHeight = 4.0f;
    float roadZ = -2.0f;
    setColliderName("Perimeter fence");

    // Function to draw a continuous steel fence section (and register it as a thin wall)
    auto drawFenceSection = [&](float x1, float z1, float x2, float z2) {
        float cx = (x1 + x2) / 2.0f, cz = (z1 + z2) / 2.0f;
        float sx = std::fabs(x2 - x1) + 0.6f, sz = std::fabs(z2 - z1) + 0.6f;
        registerLocalBox(cx, fenceHeight / 2.0f, cz, sx, fenceHeight, sz);

        glDisable(GL_LIGHTING);
        glColor3f(0.5f, 0.5f, 0.5f);
        glLineWidth(3.0f);
        glBegin(GL_LINES);
        glVertex3f(x1, 0.1f, z1);
        glVertex3f(x2, 0.1f, z2);

        // Steel Top and Bottom Rails
        glColor3f(0.3f, 0.32f, 0.35f);
        glVertex3f(x1, 0.5f, z1); glVertex3f(x2, 0.5f, z2);
        glVertex3f(x1, fenceHeight, z1); glVertex3f(x2, fenceHeight, z2);
        glVertex3f(x1, fenceHeight * 0.5f, z1); glVertex3f(x2, fenceHeight * 0.5f, z2);
        glEnd();

        // Vertical Fence Posts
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
        glEnable(GL_LIGHTING);
    };

    drawFenceSection(minX, minZ, maxX, minZ); // South Wall
    drawFenceSection(minX, maxZ, maxX, maxZ); // North Wall
    drawFenceSection(minX, minZ, minX, maxZ); // West Wall
    // East Wall (split to leave space for the entrance gate on the access road)
    drawFenceSection(maxX, minZ, maxX, roadZ - 10.0f);
    drawFenceSection(maxX, roadZ + 10.0f, maxX, maxZ);

    // --- ENTRANCE SECURITY GATE ---
    setColliderName("Security gate");
    glColor3f(0.8f, 0.8f, 0.82f);
    solidBox(maxX - 5.0f, 1.75f, roadZ - 10.0f, 3.0f, 3.5f, 3.0f);   // guard booth

    glColor3f(0.2f, 0.2f, 0.2f);
    solidBox(maxX, 2.5f, roadZ - 7.0f, 1.0f, 5.0f, 1.0f);           // gate posts
    solidBox(maxX, 2.5f, roadZ + 7.0f, 1.0f, 5.0f, 1.0f);

    // Red & White Striped Barrier Boom (raised, so the road is open)
    for (int k = 0; k < 6; k++) {
        if (k % 2 == 0) glColor3f(0.9f, 0.1f, 0.1f);
        else glColor3f(0.95f, 0.95f, 0.95f);
        glPushMatrix();
        glTranslatef(maxX, 3.0f + k * 1.6f, roadZ - 7.0f);
        glScalef(0.4f, 1.6f, 0.4f);
        glutSolidCube(1.0);
        glPopMatrix();
    }
}

// =====================================================================
//  TREES
// =====================================================================

void drawTree(float x, float z, float scale) {
    glPushMatrix();
    glTranslatef(x, getTerrainHeight(x, z), z);
    glScalef(scale, scale, scale);
    registerLocalBox(0.0f, 5.0f, 0.0f, 3.6f, 10.0f, 3.6f);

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
    glTranslatef(x, getTerrainHeight(x, z), z);
    glScalef(scale, scale, scale);
    registerLocalBox(0.0f, 6.5f, 0.0f, 3.2f, 13.0f, 3.2f);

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
    glTranslatef(x, getTerrainHeight(x, z), z);
    glScalef(scale, scale, scale);
    registerLocalBox(0.0f, 1.25f, 0.0f, 3.0f, 2.5f, 3.0f);

    // Foliage Body
    glColor3f(0.20f, 0.60f, 0.20f);
    glPushMatrix();
    glTranslatef(0.0f, 1.0f, 0.0f);
    glutSolidSphere(1.5, 10, 10);
    glPopMatrix();

    // Small Flowers
    for (int i = 0; i < 6; i++) {
        float angle = i * (PI / 3.0f);
        float fx = 1.1f * std::cos(angle);
        float fz = 1.1f * std::sin(angle);

        if (i % 2 == 0) glColor3f(0.95f, 0.20f, 0.20f);
        else glColor3f(0.95f, 0.85f, 0.10f);

        glPushMatrix();
        glTranslatef(fx, 1.3f, fz);
        glutSolidSphere(0.3, 6, 6);
        glPopMatrix();
    }

    glPopMatrix();
}

void drawEnvironmentObjects() {
    setColliderName("Tree");
    for (int i = 0; i < NUM_ENV_OBJECTS; i++) {
        const EnvironmentObject& o = envObjects[i];
        if (o.type == 0) drawTree(o.x, o.z, o.scale);
        else if (o.type == 1) drawPineTree(o.x, o.z, o.scale);
        else if (o.type == 2) drawFloweredBush(o.x, o.z, o.scale);
        else drawFractalTree(o.x, o.z, o.scale, o.variant);
    }
}

// =====================================================================
//  WHOLE SCENE
// =====================================================================

// Structures that can be collided with. Called every frame for drawing, and once
// at start-up inside the registration pass to record their bounding boxes.
static void drawSolidStructures() {
    drawAllBuildings();                        // terminal, hotel, cargo, fire station, offices
    drawControlTower(TOWER_X, 0.0f, TOWER_Z);
    drawConcourseAndJetBridges();
    drawMaintenanceAreaAndHangars();

    drawSignalTower(-130.0f, -130.0f);
    drawSignalTower(-150.0f, 160.0f);

    drawLampTower(125.0f, -110.0f);
    drawLampTower(125.0f, 104.0f);
    drawLampTower(-45.0f, -100.0f);
    drawLampTower(-45.0f, 100.0f);

    drawTallBuilding(-150.0f, 0.0f, 60.0f);
    drawWindsock(-34.0f, -120.0f);
    drawPerimeterFenceAndGates();
    drawEnvironmentObjects();
}

void registerAirportColliders() {
    beginColliderRegistration();
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();            // so the modelview matrix holds only the object transforms
    drawSolidStructures();
    glPopMatrix();
    endColliderRegistration();   // builds the recursive BVH
}

void drawAirportScene() {
    drawTerrain();
    drawRunway();
    drawTaxiwaysAndApron();
    drawTerminalAccessRoad();
    drawRunwayLights();
    drawApproachLights();
    drawPAPI();
    drawSolidStructures();
    drawClouds();
}
