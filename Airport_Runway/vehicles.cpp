#include "vehicles.h"
#include "globals.h"
#include "layout.h"
#include <cmath>

GroundVehicle vehicles[NUM_VEHICLES];
GroundPath vehicleRoute;
static float routeLength[MAX_PATH_POINTS];   // distance from the start to each route point
static float totalRouteLength = 0.0f;

const float VEHICLE_SPEED = 0.30f;

// Service road loop around the apron (smoothed with the same recursive Chaikin function)
void initVehicles() {
    vehicleRoute.count = 0;
    // Extra points close to each corner keep the smoothed curves tight,
    // so the road does not cut across the parked airplanes.
    const float corners[][2] = {
        { 84.0f, 0.0f }, { 84.0f, 89.0f }, { 84.0f, 95.0f }, { 90.0f, 95.0f },
        { 152.0f, 95.0f }, { 158.0f, 95.0f }, { 158.0f, 89.0f },
        { 158.0f, -89.0f }, { 158.0f, -95.0f }, { 152.0f, -95.0f },
        { 90.0f, -95.0f }, { 84.0f, -95.0f }, { 84.0f, -89.0f }, { 84.0f, 0.0f } };
    for (int i = 0; i < 14; i++) addPathPoint(vehicleRoute, corners[i][0], corners[i][1]);
    smoothPathRecursive(vehicleRoute, 3);

    routeLength[0] = 0.0f;
    for (int i = 1; i < vehicleRoute.count; i++) {
        float dx = vehicleRoute.pts[i].x - vehicleRoute.pts[i - 1].x;
        float dz = vehicleRoute.pts[i].z - vehicleRoute.pts[i - 1].z;
        routeLength[i] = routeLength[i - 1] + std::sqrt(dx * dx + dz * dz);
    }
    totalRouteLength = routeLength[vehicleRoute.count - 1];

    for (int i = 0; i < NUM_VEHICLES; i++) {
        vehicles[i].type = i;
        vehicles[i].speed = VEHICLE_SPEED;
        vehicles[i].distanceAlong = i * totalRouteLength * 0.5f;   // half a loop apart
        vehicles[i].isHolding = false;
    }
}

// Position and heading at a given distance along the loop
static void routePosition(float dist, float& x, float& z, float& heading) {
    dist = std::fmod(dist, totalRouteLength);
    if (dist < 0) dist += totalRouteLength;
    int i = 1;
    while (i < vehicleRoute.count - 1 && routeLength[i] < dist) i++;
    PathPoint a = vehicleRoute.pts[i - 1], b = vehicleRoute.pts[i];
    float segLen = routeLength[i] - routeLength[i - 1];
    float t = segLen > 0.0f ? (dist - routeLength[i - 1]) / segLen : 0.0f;
    x = a.x + (b.x - a.x) * t;
    z = a.z + (b.z - a.z) * t;
    heading = std::atan2(b.x - a.x, b.z - a.z) / DEG2RAD;
}

void getVehicleBody(int i, CollisionBody& body) {
    const GroundVehicle& v = vehicles[i];
    body.x = v.x; body.y = 0.0f; body.z = v.z;
    body.heading = v.heading;
    body.pitch = 0.0f;
    body.numParts = 1;
    if (v.type == 0) body.localParts[0] = { -1.5f, 0.0f, -4.2f, 1.5f, 3.4f, 4.2f };  // fuel truck
    else             body.localParts[0] = { -1.1f, 0.0f, -2.2f, 1.1f, 2.2f, 2.2f };  // follow-me car
}

void getVehicleProbe(int i, AABB& probe) {
    CollisionBody body;
    getVehicleBody(i, body);
    float front = body.localParts[0].maxZ;
    AABB local = { -1.6f, 0.0f, front, 1.6f, 3.0f, front + 9.0f };
    probe = localBoxToWorldAABB(body, local);
}

static AABB expandAABB(AABB b, float m) {
    b.minX -= m; b.minY -= m; b.minZ -= m;
    b.maxX += m; b.maxY += m; b.maxZ += m;
    return b;
}

void updateVehicles() {
    for (int i = 0; i < NUM_VEHICLES; i++) {
        GroundVehicle& v = vehicles[i];
        routePosition(v.distanceAlong, v.x, v.z, v.heading);

        AABB probe;
        getVehicleProbe(i, probe);
        CollisionBody myBody;
        getVehicleBody(i, myBody);
        v.isHolding = false;

        // 1. Give way to airplanes (keep a safety margin around them)
        for (int a = 0; a < NUM_AIRCRAFT; a++) {
            if (!isAircraftVisible(a) || fleet[a].y > AIRCRAFT_GROUND_Y + 3.0f) continue;
            CollisionBody plane;
            getAircraftBody(a, plane);
            AABB planeProbe;
            bool planeMoving = getAircraftProbe(a, planeProbe);       // only taxiing planes have a probe
            float margin = planeMoving ? 3.0f : 0.0f;                  // keep extra distance from moving planes
            bool planeAhead = false;
            for (int p = 0; p < plane.numParts; p++) {
                if (aabbOverlap(probe, expandAABB(localBoxToWorldAABB(plane, plane.localParts[p]), margin))) planeAhead = true;
            }
            if (!planeAhead) continue;

            // If we are already standing in the airplane's path, keep driving to clear it
            bool inPlanesWay = planeMoving && boxHitsBody(planeProbe, myBody);
            if (!inPlanesWay) v.isHolding = true;
        }

        // 2. Do not drive into the vehicle in front
        for (int j = 0; j < NUM_VEHICLES; j++) {
            if (j == i) continue;
            CollisionBody other;
            getVehicleBody(j, other);
            if (boxHitsBody(probe, other)) v.isHolding = true;
        }

        if (v.isHolding) v.speed = std::fmax(0.0f, v.speed - 0.03f);
        else v.speed = std::fmin(VEHICLE_SPEED, v.speed + 0.01f);
        v.distanceAlong += v.speed;
    }
}

static void drawVehicleWheels(float halfWidth, float frontZ, float backZ) {
    glColor3f(0.05f, 0.05f, 0.05f);
    float zs[2] = { frontZ, backZ };
    for (int s = -1; s <= 1; s += 2) {
        for (int k = 0; k < 2; k++) {
            glPushMatrix();
            glTranslatef(s * halfWidth, 0.5f, zs[k]);
            glRotatef(90.0f, 0.0f, 1.0f, 0.0f);
            glutSolidTorus(0.2, 0.35, 6, 10);
            glPopMatrix();
        }
    }
}

static void drawFuelTruck() {
    // Cab
    glColor3f(0.85f, 0.15f, 0.12f);
    glPushMatrix();
    glTranslatef(0.0f, 1.6f, 2.9f);
    glScalef(2.8f, 2.4f, 2.4f);
    glutSolidCube(1.0);
    glPopMatrix();
    // Windscreen
    glColor3f(0.15f, 0.2f, 0.3f);
    glPushMatrix();
    glTranslatef(0.0f, 2.2f, 4.11f);
    glScalef(2.4f, 0.9f, 0.05f);
    glutSolidCube(1.0);
    glPopMatrix();
    // Chassis
    glColor3f(0.2f, 0.2f, 0.2f);
    glPushMatrix();
    glTranslatef(0.0f, 0.6f, 0.0f);
    glScalef(2.6f, 0.4f, 8.2f);
    glutSolidCube(1.0);
    glPopMatrix();
    // Fuel tank (cylinder with end caps)
    glColor3f(0.82f, 0.84f, 0.86f);
    GLUquadric* q = gluNewQuadric();
    glPushMatrix();
    glTranslatef(0.0f, 2.1f, -3.9f);
    gluCylinder(q, 1.3, 1.3, 5.2, 16, 1);
    gluDisk(q, 0.0, 1.3, 16, 1);
    glTranslatef(0.0f, 0.0f, 5.2f);
    gluDisk(q, 0.0, 1.3, 16, 1);
    glPopMatrix();
    gluDeleteQuadric(q);
    drawVehicleWheels(1.3f, 2.8f, -2.8f);
}

static void drawFollowMeCar() {
    glColor3f(0.95f, 0.8f, 0.05f);
    glPushMatrix();
    glTranslatef(0.0f, 0.9f, 0.0f);
    glScalef(2.2f, 1.0f, 4.4f);
    glutSolidCube(1.0);
    glPopMatrix();
    glColor3f(0.15f, 0.2f, 0.3f);    // cabin glass
    glPushMatrix();
    glTranslatef(0.0f, 1.7f, -0.3f);
    glScalef(2.0f, 0.8f, 2.4f);
    glutSolidCube(1.0);
    glPopMatrix();
    // Black/yellow checkered "FOLLOW ME" sign on the roof
    for (int k = 0; k < 4; k++) {
        if (k % 2 == 0) glColor3f(0.05f, 0.05f, 0.05f);
        else glColor3f(0.95f, 0.8f, 0.05f);
        glPushMatrix();
        glTranslatef(-0.75f + k * 0.5f, 2.45f, -0.3f);
        glScalef(0.5f, 0.6f, 0.15f);
        glutSolidCube(1.0);
        glPopMatrix();
    }
    // Flashing amber light
    glDisable(GL_LIGHTING);
    if (std::fmod(animTime * 2.0f, 1.0f) < 0.5f) glColor3f(1.0f, 0.6f, 0.0f);
    else glColor3f(0.4f, 0.25f, 0.0f);
    glPushMatrix();
    glTranslatef(0.0f, 2.25f, 0.6f);
    glutSolidSphere(0.25, 8, 8);
    glPopMatrix();
    glEnable(GL_LIGHTING);
    drawVehicleWheels(1.1f, 1.4f, -1.4f);
}

void drawVehicles() {
    for (int i = 0; i < NUM_VEHICLES; i++) {
        const GroundVehicle& v = vehicles[i];
        glPushMatrix();
        glTranslatef(v.x, 0.0f, v.z);
        glRotatef(v.heading, 0.0f, 1.0f, 0.0f);
        if (v.type == 0) drawFuelTruck();
        else drawFollowMeCar();
        glPopMatrix();
    }
}
