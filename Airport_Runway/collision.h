#pragma once
#ifndef COLLISION_H
#define COLLISION_H

// =====================================================================
//  COLLISION DETECTION
//
//  1. Static airport structures are approximated by Axis-Aligned
//     Bounding Boxes (AABBs). They are recorded once at start-up by
//     drawing the scene in a "registration pass" and reading back the
//     current modelview matrix (so boxes always match the geometry).
//
//  2. All static AABBs are stored in a Bounding Volume Hierarchy (BVH),
//     a binary tree that is BUILT RECURSIVELY and SEARCHED RECURSIVELY.
//     A query only visits branches whose bounds overlap the query box,
//     so we do not have to test every object every frame.
//
//  3. Moving objects (airplanes, vehicles) are made of a few boxes in
//     their own LOCAL space (Oriented Bounding Boxes). To test a point or
//     sphere against them we transform it into the object's local space,
//     where the box is axis-aligned again.
//
//  4. The camera is a sphere. Sphere-vs-box tests find the closest point
//     on the box; if it is nearer than the radius the camera is pushed
//     out along that direction (this gives "sliding" along walls).
// =====================================================================

struct AABB {
    float minX, minY, minZ;
    float maxX, maxY, maxZ;
};

struct Collider {
    AABB  box;
    char  name[32];
    float hitTimer;        // > 0 while recently hit (drawn red in debug view)
};

// A moving object made of up to 4 local-space boxes
const int MAX_BODY_PARTS = 4;
struct CollisionBody {
    float x, y, z;         // world position
    float heading;         // rotation about Y in degrees (0 = facing +Z)
    float pitch;           // nose-up rotation in degrees
    int   numParts;
    AABB  localParts[MAX_BODY_PARTS];
};

const float CAMERA_RADIUS = 2.0f;
const int   MAX_COLLIDERS = 800;

extern Collider colliders[MAX_COLLIDERS];
extern int numColliders;
extern char lastCameraHitName[32];
extern float cameraHitTimer;

// ---------- Basic tests ----------
bool aabbOverlap(const AABB& a, const AABB& b);
AABB makeAABB(float cx, float cy, float cz, float sx, float sy, float sz);
// Pushes a sphere out of a box. Returns true if they were intersecting.
bool pushSphereOutOfAABB(const AABB& box, float& cx, float& cy, float& cz, float radius);

// ---------- Oriented bodies ----------
void bodyWorldToLocal(const CollisionBody& b, float wx, float wy, float wz, float& lx, float& ly, float& lz);
void bodyLocalToWorld(const CollisionBody& b, float lx, float ly, float lz, float& wx, float& wy, float& wz);
AABB localBoxToWorldAABB(const CollisionBody& b, const AABB& local);
AABB bodyWorldAABB(const CollisionBody& b);
bool pushSphereOutOfBody(const CollisionBody& b, float& cx, float& cy, float& cz, float radius);
bool boxHitsBody(const AABB& worldBox, const CollisionBody& b);

// ---------- Registration of static colliders ----------
void beginColliderRegistration();
void endColliderRegistration();            // builds the BVH
bool isRegisteringColliders();
void setColliderName(const char* name);
// Box given in the CURRENT modelview (object) space, transformed to a world AABB
void registerLocalBox(float cx, float cy, float cz, float sx, float sy, float sz);

// ---------- Recursive BVH ----------
int  buildBVH(int first, int count, int depth);                       // recursive
void queryBVH(int nodeIndex, const AABB& query, int* results, int& numResults, int maxResults); // recursive
int  queryStaticColliders(const AABB& query, int* results, int maxResults);
// Returns index of a static collider overlapping the box, or -1
int  findStaticCollision(const AABB& worldBox);
void getBVHStats(int& nodeCount, int& treeDepth);

// ---------- Camera ----------
// Pushes the camera sphere out of structures, airplanes, vehicles and the ground.
// ignoreAircraft = index of an airplane to skip (-1 for none). Returns true if something was hit.
bool resolveCameraCollision(float& x, float& y, float& z, int ignoreAircraft);
// Moves the camera in small sub-steps so it can never tunnel through thin walls
void moveCameraWithCollision(float dx, float dy, float dz);

// ---------- Debug drawing (B key) ----------
void updateCollisionTimers(float dt);
void drawCollisionDebug();
void drawWireAABB(const AABB& box);

#endif
