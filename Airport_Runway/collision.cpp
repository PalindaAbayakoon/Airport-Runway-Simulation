#include "collision.h"
#include "globals.h"
#include "aircraft.h"
#include "vehicles.h"
#include "environment.h"
#include <cmath>
#include <cstring>
#include <cstdio>
#include <algorithm>

Collider colliders[MAX_COLLIDERS];
int numColliders = 0;
char lastCameraHitName[32] = "";
float cameraHitTimer = 0.0f;

static bool registering = false;
static char currentColliderName[32] = "Structure";

// =====================================================================
//  BASIC TESTS
// =====================================================================

// Two boxes overlap only if they overlap on ALL three axes (Separating Axis idea)
bool aabbOverlap(const AABB& a, const AABB& b) {
    return (a.minX <= b.maxX && a.maxX >= b.minX) &&
        (a.minY <= b.maxY && a.maxY >= b.minY) &&
        (a.minZ <= b.maxZ && a.maxZ >= b.minZ);
}

AABB makeAABB(float cx, float cy, float cz, float sx, float sy, float sz) {
    AABB b = { cx - sx / 2, cy - sy / 2, cz - sz / 2, cx + sx / 2, cy + sy / 2, cz + sz / 2 };
    return b;
}

static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

// Sphere vs AABB:
//   1. Find the point on the box closest to the sphere centre (clamp each axis).
//   2. If the distance to that point is smaller than the radius -> collision.
//   3. Push the centre away from the closest point by the overlap amount.
bool pushSphereOutOfAABB(const AABB& box, float& cx, float& cy, float& cz, float r) {
    float px = clampf(cx, box.minX, box.maxX);
    float py = clampf(cy, box.minY, box.maxY);
    float pz = clampf(cz, box.minZ, box.maxZ);
    float dx = cx - px, dy = cy - py, dz = cz - pz;
    float distSq = dx * dx + dy * dy + dz * dz;

    if (distSq >= r * r) return false;          // no contact

    if (distSq > 1e-6f) {
        // Centre outside the box: push along the contact normal
        float dist = std::sqrt(distSq);
        float push = (r - dist) / dist;
        cx += dx * push;
        cy += dy * push;
        cz += dz * push;
    }
    else {
        // Centre is inside the box: leave through the nearest face
        float dists[6] = {
            cx - box.minX, box.maxX - cx,
            cy - box.minY, box.maxY - cy,
            cz - box.minZ, box.maxZ - cz };
        int best = 0;
        for (int i = 1; i < 6; i++) if (dists[i] < dists[best]) best = i;
        switch (best) {
        case 0: cx = box.minX - r; break;
        case 1: cx = box.maxX + r; break;
        case 2: cy = box.minY - r; break;
        case 3: cy = box.maxY + r; break;
        case 4: cz = box.minZ - r; break;
        case 5: cz = box.maxZ + r; break;
        }
    }
    return true;
}

// =====================================================================
//  ORIENTED BODIES (airplanes and vehicles)
//  Local -> World:  rotate by pitch (about X), then heading (about Y), then translate.
//  World -> Local:  the exact inverse in reverse order.
// =====================================================================

void bodyLocalToWorld(const CollisionBody& b, float lx, float ly, float lz, float& wx, float& wy, float& wz) {
    float p = b.pitch * DEG2RAD, h = b.heading * DEG2RAD;
    // pitch (nose up): rotate in the Y-Z plane
    float y1 = ly * std::cos(p) + lz * std::sin(p);
    float z1 = -ly * std::sin(p) + lz * std::cos(p);
    // heading: rotate in the X-Z plane
    wx = lx * std::cos(h) + z1 * std::sin(h) + b.x;
    wz = -lx * std::sin(h) + z1 * std::cos(h) + b.z;
    wy = y1 + b.y;
}

void bodyWorldToLocal(const CollisionBody& b, float wx, float wy, float wz, float& lx, float& ly, float& lz) {
    float p = b.pitch * DEG2RAD, h = b.heading * DEG2RAD;
    float tx = wx - b.x, ty = wy - b.y, tz = wz - b.z;
    // undo heading
    float x1 = tx * std::cos(h) - tz * std::sin(h);
    float z1 = tx * std::sin(h) + tz * std::cos(h);
    // undo pitch
    lx = x1;
    ly = ty * std::cos(p) - z1 * std::sin(p);
    lz = ty * std::sin(p) + z1 * std::cos(p);
}

// World AABB that encloses a rotated local box: transform its 8 corners
AABB localBoxToWorldAABB(const CollisionBody& b, const AABB& L) {
    AABB out = { 1e9f, 1e9f, 1e9f, -1e9f, -1e9f, -1e9f };
    for (int i = 0; i < 8; i++) {
        float lx = (i & 1) ? L.maxX : L.minX;
        float ly = (i & 2) ? L.maxY : L.minY;
        float lz = (i & 4) ? L.maxZ : L.minZ;
        float wx, wy, wz;
        bodyLocalToWorld(b, lx, ly, lz, wx, wy, wz);
        out.minX = std::min(out.minX, wx); out.maxX = std::max(out.maxX, wx);
        out.minY = std::min(out.minY, wy); out.maxY = std::max(out.maxY, wy);
        out.minZ = std::min(out.minZ, wz); out.maxZ = std::max(out.maxZ, wz);
    }
    return out;
}

AABB bodyWorldAABB(const CollisionBody& b) {
    AABB out = localBoxToWorldAABB(b, b.localParts[0]);
    for (int i = 1; i < b.numParts; i++) {
        AABB p = localBoxToWorldAABB(b, b.localParts[i]);
        out.minX = std::min(out.minX, p.minX); out.maxX = std::max(out.maxX, p.maxX);
        out.minY = std::min(out.minY, p.minY); out.maxY = std::max(out.maxY, p.maxY);
        out.minZ = std::min(out.minZ, p.minZ); out.maxZ = std::max(out.maxZ, p.maxZ);
    }
    return out;
}

// Sphere vs Oriented Box: move the sphere into the body's local space where
// each part is an ordinary AABB, resolve there, then move the result back.
bool pushSphereOutOfBody(const CollisionBody& b, float& cx, float& cy, float& cz, float r) {
    float lx, ly, lz;
    bodyWorldToLocal(b, cx, cy, cz, lx, ly, lz);
    bool hit = false;
    for (int i = 0; i < b.numParts; i++) {
        if (pushSphereOutOfAABB(b.localParts[i], lx, ly, lz, r)) hit = true;
    }
    if (hit) bodyLocalToWorld(b, lx, ly, lz, cx, cy, cz);
    return hit;
}

// Used for "is there something in front of me?" probes
bool boxHitsBody(const AABB& worldBox, const CollisionBody& b) {
    for (int i = 0; i < b.numParts; i++) {
        if (aabbOverlap(worldBox, localBoxToWorldAABB(b, b.localParts[i]))) return true;
    }
    return false;
}

// =====================================================================
//  REGISTRATION OF STATIC COLLIDERS
// =====================================================================

void beginColliderRegistration() {
    numColliders = 0;
    registering = true;
}

bool isRegisteringColliders() { return registering; }

void setColliderName(const char* name) {
    strncpy_s(currentColliderName, sizeof(currentColliderName), name, _TRUNCATE);
}

// Reads the current modelview matrix (the object's transform, because the
// registration pass starts from the identity matrix) and converts the 8
// corners of the local box into world space.
void registerLocalBox(float cx, float cy, float cz, float sx, float sy, float sz) {
    if (!registering || numColliders >= MAX_COLLIDERS) return;

    GLfloat m[16];
    glGetFloatv(GL_MODELVIEW_MATRIX, m);   // column-major 4x4

    AABB box = { 1e9f, 1e9f, 1e9f, -1e9f, -1e9f, -1e9f };
    for (int i = 0; i < 8; i++) {
        float lx = cx + ((i & 1) ? sx : -sx) / 2.0f;
        float ly = cy + ((i & 2) ? sy : -sy) / 2.0f;
        float lz = cz + ((i & 4) ? sz : -sz) / 2.0f;
        float wx = m[0] * lx + m[4] * ly + m[8] * lz + m[12];
        float wy = m[1] * lx + m[5] * ly + m[9] * lz + m[13];
        float wz = m[2] * lx + m[6] * ly + m[10] * lz + m[14];
        box.minX = std::min(box.minX, wx); box.maxX = std::max(box.maxX, wx);
        box.minY = std::min(box.minY, wy); box.maxY = std::max(box.maxY, wy);
        box.minZ = std::min(box.minZ, wz); box.maxZ = std::max(box.maxZ, wz);
    }

    Collider& c = colliders[numColliders++];
    c.box = box;
    c.hitTimer = 0.0f;
    strncpy_s(c.name, sizeof(c.name), currentColliderName, _TRUNCATE);
}

// =====================================================================
//  BOUNDING VOLUME HIERARCHY (recursive build + recursive query)
// =====================================================================

struct BVHNode {
    AABB bounds;
    int left, right;      // child node indices (-1 for a leaf)
    int first, count;     // range in the colliderOrder[] array (leaves only)
};

const int MAX_BVH_NODES = MAX_COLLIDERS * 2;
static BVHNode bvhNodes[MAX_BVH_NODES];
static int numBVHNodes = 0;
static int colliderOrder[MAX_COLLIDERS];
static int bvhRoot = -1;
static int bvhDepth = 0;
const int LEAF_SIZE = 2;

static float centreOnAxis(int colliderIndex, int axis) {
    const AABB& b = colliders[colliderIndex].box;
    if (axis == 0) return (b.minX + b.maxX) * 0.5f;
    if (axis == 1) return (b.minY + b.maxY) * 0.5f;
    return (b.minZ + b.maxZ) * 0.5f;
}

// RECURSIVE BUILD
//  - compute a box that encloses all colliders in [first, first+count)
//  - if only a few colliders remain -> make a leaf (base case)
//  - otherwise sort them along the longest axis, split in half and
//    recursively build the left and right sub-trees.
int buildBVH(int first, int count, int depth) {
    int nodeIndex = numBVHNodes++;
    BVHNode& node = bvhNodes[nodeIndex];
    if (depth > bvhDepth) bvhDepth = depth;

    node.bounds = colliders[colliderOrder[first]].box;
    for (int i = first + 1; i < first + count; i++) {
        const AABB& b = colliders[colliderOrder[i]].box;
        node.bounds.minX = std::min(node.bounds.minX, b.minX); node.bounds.maxX = std::max(node.bounds.maxX, b.maxX);
        node.bounds.minY = std::min(node.bounds.minY, b.minY); node.bounds.maxY = std::max(node.bounds.maxY, b.maxY);
        node.bounds.minZ = std::min(node.bounds.minZ, b.minZ); node.bounds.maxZ = std::max(node.bounds.maxZ, b.maxZ);
    }

    // Base case: leaf node
    if (count <= LEAF_SIZE) {
        node.left = node.right = -1;
        node.first = first;
        node.count = count;
        return nodeIndex;
    }

    // Choose the longest axis of the bounds
    float ex = node.bounds.maxX - node.bounds.minX;
    float ey = node.bounds.maxY - node.bounds.minY;
    float ez = node.bounds.maxZ - node.bounds.minZ;
    int axis = (ex > ey && ex > ez) ? 0 : (ey > ez ? 1 : 2);

    std::sort(colliderOrder + first, colliderOrder + first + count,
        [axis](int a, int b) { return centreOnAxis(a, axis) < centreOnAxis(b, axis); });

    int half = count / 2;
    node.first = first;
    node.count = 0;
    // Recursive calls (note: 'node' reference may move, so index the array again)
    int leftChild = buildBVH(first, half, depth + 1);
    int rightChild = buildBVH(first + half, count - half, depth + 1);
    bvhNodes[nodeIndex].left = leftChild;
    bvhNodes[nodeIndex].right = rightChild;
    return nodeIndex;
}

// RECURSIVE QUERY
//  - if the query box misses this node's bounds, nothing inside can be hit -> stop
//  - leaf: test the actual colliders
//  - otherwise: search both children
void queryBVH(int nodeIndex, const AABB& query, int* results, int& numResults, int maxResults) {
    if (nodeIndex < 0 || numResults >= maxResults) return;
    const BVHNode& node = bvhNodes[nodeIndex];
    if (!aabbOverlap(node.bounds, query)) return;   // prune the whole branch

    if (node.left < 0) {
        for (int i = node.first; i < node.first + node.count; i++) {
            int c = colliderOrder[i];
            if (aabbOverlap(colliders[c].box, query) && numResults < maxResults) {
                results[numResults++] = c;
            }
        }
        return;
    }
    queryBVH(node.left, query, results, numResults, maxResults);
    queryBVH(node.right, query, results, numResults, maxResults);
}

void endColliderRegistration() {
    registering = false;
    numBVHNodes = 0;
    bvhDepth = 0;
    for (int i = 0; i < numColliders; i++) colliderOrder[i] = i;
    bvhRoot = (numColliders > 0) ? buildBVH(0, numColliders, 0) : -1;
}

int queryStaticColliders(const AABB& query, int* results, int maxResults) {
    int n = 0;
    queryBVH(bvhRoot, query, results, n, maxResults);
    return n;
}

void getBVHStats(int& nodeCount, int& treeDepth) {
    nodeCount = numBVHNodes;
    treeDepth = bvhDepth;
}

int findStaticCollision(const AABB& worldBox) {
    int results[8];
    int n = queryStaticColliders(worldBox, results, 8);
    if (n > 0) {
        colliders[results[0]].hitTimer = 0.5f;
        return results[0];
    }
    return -1;
}

// =====================================================================
//  CAMERA COLLISION
// =====================================================================

bool resolveCameraCollision(float& x, float& y, float& z, int ignoreAircraft) {
    bool hitAnything = false;

    // A few iterations so that being pushed out of one box into another is also fixed
    for (int iteration = 0; iteration < 4; iteration++) {
        bool hitThisPass = false;

        // 1. Static structures (only those the BVH says are nearby)
        AABB query = { x - CAMERA_RADIUS, y - CAMERA_RADIUS, z - CAMERA_RADIUS,
                       x + CAMERA_RADIUS, y + CAMERA_RADIUS, z + CAMERA_RADIUS };
        int results[32];
        int n = queryStaticColliders(query, results, 32);
        for (int i = 0; i < n; i++) {
            Collider& c = colliders[results[i]];
            if (pushSphereOutOfAABB(c.box, x, y, z, CAMERA_RADIUS)) {
                c.hitTimer = 0.5f;
                strncpy_s(lastCameraHitName, sizeof(lastCameraHitName), c.name, _TRUNCATE);
                hitThisPass = true;
            }
        }

        // 2. Airplanes (oriented boxes)
        for (int i = 0; i < NUM_AIRCRAFT; i++) {
            if (i == ignoreAircraft || !isAircraftVisible(i)) continue;
            CollisionBody body;
            getAircraftBody(i, body);
            if (pushSphereOutOfBody(body, x, y, z, CAMERA_RADIUS)) {
                sprintf_s(lastCameraHitName, sizeof(lastCameraHitName), "Airplane %s", fleet[i].callsign);
                hitThisPass = true;
            }
        }

        // 3. Ground vehicles
        for (int i = 0; i < NUM_VEHICLES; i++) {
            CollisionBody body;
            getVehicleBody(i, body);
            if (pushSphereOutOfBody(body, x, y, z, CAMERA_RADIUS)) {
                strncpy_s(lastCameraHitName, sizeof(lastCameraHitName),
                    vehicles[i].type == 0 ? "Fuel truck" : "Follow-me car", _TRUNCATE);
                hitThisPass = true;
            }
        }

        // 4. Ground / hills (height field): never go below the terrain
        float groundY = getTerrainHeight(x, z) + CAMERA_RADIUS;
        if (y < groundY) y = groundY;

        if (!hitThisPass) break;
        hitAnything = true;
    }

    if (hitAnything) cameraHitTimer = 1.0f;
    return hitAnything;
}

void moveCameraWithCollision(float dx, float dy, float dz) {
    // Sub-stepping: never move more than half the radius at once,
    // otherwise a fast camera could jump straight over a thin fence.
    float length = std::sqrt(dx * dx + dy * dy + dz * dz);
    int steps = (int)std::ceil(length / (CAMERA_RADIUS * 0.5f));
    if (steps < 1) steps = 1;
    for (int s = 0; s < steps; s++) {
        camX += dx / steps;
        camY += dy / steps;
        camZ += dz / steps;
        resolveCameraCollision(camX, camY, camZ, -1);
    }
}

// =====================================================================
//  DEBUG DRAWING
// =====================================================================

void updateCollisionTimers(float dt) {
    for (int i = 0; i < numColliders; i++) {
        if (colliders[i].hitTimer > 0.0f) colliders[i].hitTimer -= dt;
    }
    if (cameraHitTimer > 0.0f) cameraHitTimer -= dt;
}

void drawWireAABB(const AABB& b) {
    glBegin(GL_LINES);
    // bottom rectangle
    glVertex3f(b.minX, b.minY, b.minZ); glVertex3f(b.maxX, b.minY, b.minZ);
    glVertex3f(b.maxX, b.minY, b.minZ); glVertex3f(b.maxX, b.minY, b.maxZ);
    glVertex3f(b.maxX, b.minY, b.maxZ); glVertex3f(b.minX, b.minY, b.maxZ);
    glVertex3f(b.minX, b.minY, b.maxZ); glVertex3f(b.minX, b.minY, b.minZ);
    // top rectangle
    glVertex3f(b.minX, b.maxY, b.minZ); glVertex3f(b.maxX, b.maxY, b.minZ);
    glVertex3f(b.maxX, b.maxY, b.minZ); glVertex3f(b.maxX, b.maxY, b.maxZ);
    glVertex3f(b.maxX, b.maxY, b.maxZ); glVertex3f(b.minX, b.maxY, b.maxZ);
    glVertex3f(b.minX, b.maxY, b.maxZ); glVertex3f(b.minX, b.maxY, b.minZ);
    // vertical edges
    glVertex3f(b.minX, b.minY, b.minZ); glVertex3f(b.minX, b.maxY, b.minZ);
    glVertex3f(b.maxX, b.minY, b.minZ); glVertex3f(b.maxX, b.maxY, b.minZ);
    glVertex3f(b.maxX, b.minY, b.maxZ); glVertex3f(b.maxX, b.maxY, b.maxZ);
    glVertex3f(b.minX, b.minY, b.maxZ); glVertex3f(b.minX, b.maxY, b.maxZ);
    glEnd();
}

// Draws an oriented body as wire boxes using the same transform as the model
static void drawWireBody(const CollisionBody& b) {
    glPushMatrix();
    glTranslatef(b.x, b.y, b.z);
    glRotatef(b.heading, 0.0f, 1.0f, 0.0f);
    glRotatef(-b.pitch, 1.0f, 0.0f, 0.0f);
    for (int i = 0; i < b.numParts; i++) drawWireAABB(b.localParts[i]);
    glPopMatrix();
}

// Recursive: draws each BVH level in a different colour
static void drawBVHNode(int nodeIndex, int depth) {
    if (nodeIndex < 0 || depth > 6) return;
    const BVHNode& node = bvhNodes[nodeIndex];
    float t = depth / 6.0f;
    glColor3f(1.0f - t, 0.3f + 0.5f * t, 1.0f);
    drawWireAABB(node.bounds);
    drawBVHNode(node.left, depth + 1);
    drawBVHNode(node.right, depth + 1);
}

void drawCollisionDebug() {
    if (debugDrawMode == 0) return;
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glLineWidth(1.5f);

    // Static colliders: green, red when recently hit
    for (int i = 0; i < numColliders; i++) {
        if (colliders[i].hitTimer > 0.0f) glColor3f(1.0f, 0.1f, 0.1f);
        else glColor3f(0.1f, 1.0f, 0.2f);
        drawWireAABB(colliders[i].box);
    }

    // Airplanes: oriented parts (white / red), world AABB (yellow), probe (cyan / red)
    for (int i = 0; i < NUM_AIRCRAFT; i++) {
        if (!isAircraftVisible(i)) continue;
        CollisionBody body;
        getAircraftBody(i, body);
        if (fleet[i].hitStructure) glColor3f(1.0f, 0.1f, 0.1f);
        else glColor3f(1.0f, 1.0f, 1.0f);
        drawWireBody(body);
        glColor3f(1.0f, 0.9f, 0.1f);
        drawWireAABB(bodyWorldAABB(body));
        AABB probe;
        if (getAircraftProbe(i, probe)) {
            if (fleet[i].isHolding) glColor3f(1.0f, 0.2f, 0.2f);
            else glColor3f(0.1f, 0.9f, 1.0f);
            drawWireAABB(probe);
        }
    }

    // Vehicles
    for (int i = 0; i < NUM_VEHICLES; i++) {
        CollisionBody body;
        getVehicleBody(i, body);
        glColor3f(1.0f, 1.0f, 1.0f);
        drawWireBody(body);
        AABB probe;
        getVehicleProbe(i, probe);
        if (vehicles[i].isHolding) glColor3f(1.0f, 0.2f, 0.2f);
        else glColor3f(0.1f, 0.9f, 1.0f);
        drawWireAABB(probe);
    }

    // Mode 2: show the BVH tree levels as well
    if (debugDrawMode == 2) drawBVHNode(bvhRoot, 0);

    glLineWidth(1.0f);
    glEnable(GL_LIGHTING);
}
