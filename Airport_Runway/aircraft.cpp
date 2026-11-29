#include "aircraft.h"
#include "airplane.h"
#include "vehicles.h"
#include "globals.h"
#include <cmath>
#include <cstdio>
#include <cstring>

Aircraft fleet[NUM_AIRCRAFT];
int followedAircraft = 0;
int standOccupant[NUM_STANDS];      // aircraft index parked at / reserved for each stand, -1 = free

// Flight constants
const float TAXI_SPEED = 0.80f;        // ground taxi (gate <-> runway)
const float PUSHBACK_SPEED = 0.24f;
const float LINEUP_SPEED = 0.25f;
const float APPROACH_SPEED = 1.5f;
const float GLIDE_SLOPE_DEG = 6.0f;     // steeper than real life (3 deg) so it fits the scene
const float APPROACH_DISTANCE = 420.0f;
const float FLARE_DISTANCE = 60.0f;
const int   DEADLOCK_FRAMES = 480;      // 8 seconds

// =====================================================================
//  PATH HELPERS
// =====================================================================

void addPathPoint(GroundPath& path, float x, float z) {
    if (path.count < MAX_PATH_POINTS) {
        path.pts[path.count].x = x;
        path.pts[path.count].z = z;
        path.count++;
    }
}

// RECURSIVE CHAIKIN CORNER CUTTING
// Every segment P(i) -> P(i+1) is replaced by two points at 1/4 and 3/4 of its length.
// Repeating this (recursion) turns sharp corners into smooth curves, which makes the
// airplanes turn gradually like real aircraft instead of pivoting on the spot.
void smoothPathRecursive(GroundPath& path, int levels) {
    if (levels <= 0 || path.count < 3 || path.count * 2 > MAX_PATH_POINTS) return;   // base case

    static GroundPath smoothed;     // static: avoids a large object on the stack
    smoothed.count = 0;
    addPathPoint(smoothed, path.pts[0].x, path.pts[0].z);          // keep the start point
    for (int i = 0; i < path.count - 1; i++) {
        PathPoint p = path.pts[i], q = path.pts[i + 1];
        addPathPoint(smoothed, 0.75f * p.x + 0.25f * q.x, 0.75f * p.z + 0.25f * q.z);
        addPathPoint(smoothed, 0.25f * p.x + 0.75f * q.x, 0.25f * p.z + 0.75f * q.z);
    }
    addPathPoint(smoothed, path.pts[path.count - 1].x, path.pts[path.count - 1].z); // keep the end point
    path = smoothed;

    smoothPathRecursive(path, levels - 1);                         // recursive step
}

static void startPath(Aircraft& a, bool reverse, float targetSpeed) {
    smoothPathRecursive(a.path, 3);
    a.pathIndex = 0;
    a.pathReverse = reverse;
    a.targetSpeed = targetSpeed;
}

static float wrapAngle(float a) {
    while (a > 180.0f) a -= 360.0f;
    while (a < -180.0f) a += 360.0f;
    return a;
}

// Moves the airplane exactly along its path. Returns true when the end is reached.
static bool followPath(Aircraft& a) {
    float move = a.speed;
    while (move > 0.0f && a.pathIndex < a.path.count - 1) {
        PathPoint t = a.path.pts[a.pathIndex + 1];
        float dx = t.x - a.x, dz = t.z - a.z;
        float d = std::sqrt(dx * dx + dz * dz);
        if (d <= move) {
            a.x = t.x; a.z = t.z;
            move -= d;
            a.pathIndex++;
        }
        else {
            a.x += dx / d * move;
            a.z += dz / d * move;
            move = 0.0f;
        }
    }

    // Turn the nose smoothly towards the direction of the current segment
    if (a.pathIndex < a.path.count - 1) {
        PathPoint p = a.path.pts[a.pathIndex], q = a.path.pts[a.pathIndex + 1];
        float desired = std::atan2(q.x - p.x, q.z - p.z) / DEG2RAD;
        if (a.pathReverse) desired += 180.0f;          // pushback: tail goes first
        float diff = wrapAngle(desired - a.heading);
        float maxTurn = 2.5f + a.speed * 5.0f;      // faster planes need to turn faster on curves
        if (diff > maxTurn) diff = maxTurn;
        if (diff < -maxTurn) diff = -maxTurn;
        a.heading = wrapAngle(a.heading + diff);
    }
    return a.pathIndex >= a.path.count - 1;
}

static float distanceToPathEnd(const Aircraft& a) {
    PathPoint e = a.path.pts[a.path.count - 1];
    return std::sqrt((e.x - a.x) * (e.x - a.x) + (e.z - a.z) * (e.z - a.z));
}

// =====================================================================
//  FLEET SET-UP
// =====================================================================

static void parkAtStand(Aircraft& a, int index, int stand) {
    a.stand = stand;
    standOccupant[stand] = index;
    a.x = STAND_X; a.y = AIRCRAFT_GROUND_Y; a.z = STAND_Z[stand];
    a.heading = 90.0f;              // nose towards the terminal (+X)
    a.pitch = 0.0f;
    a.speed = 0.0f;
    a.state = AC_PARKED;
    a.gearDown = true;
    a.enginesOn = false;
    a.isHolding = false;
}

void initFleet() {
    const char* names[NUM_AIRCRAFT] = { "AR-101", "AR-202", "AR-303", "AR-404" };
    for (int s = 0; s < NUM_STANDS; s++) standOccupant[s] = -1;

    for (int i = 0; i < NUM_AIRCRAFT; i++) {
        Aircraft& a = fleet[i];
        memset(&a, 0, sizeof(Aircraft));
        strcpy_s(a.callsign, sizeof(a.callsign), names[i]);
        a.livery = i;
        a.stand = -1;
        a.path.count = 0;
    }
    // Three airplanes at the gates, one is away (it can be called in with L)
    parkAtStand(fleet[0], 0, 0);
    parkAtStand(fleet[1], 1, 1);
    parkAtStand(fleet[2], 2, 2);
    fleet[3].state = AC_AWAY;
    fleet[3].enginesOn = true;
    followedAircraft = 0;
}

bool isAircraftVisible(int i) {
    return fleet[i].state != AC_AWAY && fleet[i].state != AC_WAIT_APPROACH;
}

static bool isTaxiing(const Aircraft& a) {
    return a.state == AC_PUSHBACK || a.state == AC_TAXI_OUT || a.state == AC_LINEUP || a.state == AC_TAXI_IN;
}

// Collision shape of an airplane: three boxes in the airplane's own space (nose = +Z)
void getAircraftBody(int i, CollisionBody& body) {
    const Aircraft& a = fleet[i];
    body.x = a.x; body.y = a.y; body.z = a.z;
    body.heading = a.heading;
    body.pitch = a.pitch;
    body.numParts = 3;
    body.localParts[0] = { -2.4f, -4.0f, -12.0f, 2.4f, 2.4f, 12.5f };   // fuselage + landing gear
    body.localParts[1] = { -14.0f, -1.6f, -3.2f, 14.0f, 0.4f, 2.2f };   // wings + engines
    body.localParts[2] = { -6.2f, -0.3f, -11.8f, 6.2f, 5.4f, -7.3f };   // tail fin + stabilisers
}

// A box in front of (or behind, during pushback) a taxiing airplane
bool getAircraftProbe(int i, AABB& probe) {
    const Aircraft& a = fleet[i];
    if (!isTaxiing(a)) return false;
    CollisionBody body;
    getAircraftBody(i, body);
    float len = 12.0f + a.speed * 30.0f;
    AABB local;
    if (a.pathReverse) local = { -14.0f, -4.0f, -12.0f - len, 14.0f, 3.0f, -12.0f };
    else               local = { -14.0f, -4.0f, 12.5f, 14.0f, 3.0f, 12.5f + len };
    probe = localBoxToWorldAABB(body, local);
    return true;
}

const char* aircraftStateName(AircraftState s) {
    switch (s) {
    case AC_PARKED: return "Parked at gate";
    case AC_PUSHBACK: return "Pushback";
    case AC_TAXI_OUT: return "Taxiing to runway";
    case AC_HOLD_SHORT: return "Holding short";
    case AC_LINEUP: return "Lining up";
    case AC_TAKEOFF_ROLL: return "Takeoff roll";
    case AC_CLIMB: return "Climbing";
    case AC_AWAY: return "Away";
    case AC_WAIT_APPROACH: return "Waiting to land";
    case AC_APPROACH: return "Final approach";
    case AC_ROLLOUT: return "Landing rollout";
    case AC_TAXI_IN: return "Taxiing to gate";
    }
    return "";
}

// Is any OTHER airplane using the runway right now?
static bool isRunwayBusy(int exclude) {
    for (int j = 0; j < NUM_AIRCRAFT; j++) {
        if (j == exclude) continue;
        const Aircraft& b = fleet[j];
        if (b.state == AC_LINEUP || b.state == AC_TAKEOFF_ROLL || b.state == AC_APPROACH || b.state == AC_ROLLOUT) return true;
        if (b.state == AC_CLIMB && b.y < AIRCRAFT_GROUND_Y + 60.0f) return true;
        if (b.state == AC_TAXI_IN && std::fabs(b.x) < RUNWAY_HALF_WIDTH + 16.0f) return true;
    }
    return false;
}

// =====================================================================
//  ROUTES
// =====================================================================

static void beginDeparture(int i) {
    Aircraft& a = fleet[i];
    float sz = STAND_Z[a.stand];
    standOccupant[a.stand] = -1;          // the gate becomes free
    a.stand = -1;
    a.enginesOn = true;

    // Pushback: tug pushes the plane backwards and swings the tail north
    a.path.count = 0;
    addPathPoint(a.path, a.x, a.z);
    addPathPoint(a.path, 114.0f, sz);
    addPathPoint(a.path, 102.0f, sz + 6.0f);
    addPathPoint(a.path, 97.0f, sz + 18.0f);
    startPath(a, true, PUSHBACK_SPEED);
    a.state = AC_PUSHBACK;
    followedAircraft = i;
}

static void beginTaxiOut(Aircraft& a) {
    a.path.count = 0;
    addPathPoint(a.path, a.x, a.z);
    addPathPoint(a.path, 96.0f, a.z - 14.0f);
    addPathPoint(a.path, 96.0f, -86.0f);
    addPathPoint(a.path, 84.0f, -102.0f);
    addPathPoint(a.path, 62.0f, -116.0f);
    addPathPoint(a.path, TAXIWAY_X, -140.0f);
    addPathPoint(a.path, 56.0f, -156.0f);
    addPathPoint(a.path, 48.0f, ENTRY_CONNECTOR_Z);
    addPathPoint(a.path, HOLD_SHORT_X, ENTRY_CONNECTOR_Z);
    startPath(a, false, TAXI_SPEED);
    a.state = AC_TAXI_OUT;
}

static void beginLineUp(Aircraft& a) {
    a.path.count = 0;
    addPathPoint(a.path, a.x, a.z);
    addPathPoint(a.path, 14.0f, ENTRY_CONNECTOR_Z);
    addPathPoint(a.path, 2.0f, -154.0f);
    addPathPoint(a.path, 0.0f, -146.0f);
    addPathPoint(a.path, 0.0f, -142.0f);
    startPath(a, false, LINEUP_SPEED);
    a.state = AC_LINEUP;
}

static void beginApproach(int i) {
    Aircraft& a = fleet[i];
    a.x = 0.0f;
    a.z = TOUCHDOWN_Z - APPROACH_DISTANCE;
    a.y = AIRCRAFT_GROUND_Y + APPROACH_DISTANCE * std::tan(GLIDE_SLOPE_DEG * DEG2RAD);
    a.heading = 0.0f;
    a.pitch = 3.0f;
    a.speed = APPROACH_SPEED;
    a.gearDown = false;
    a.enginesOn = true;
    a.state = AC_APPROACH;
    a.isHolding = false;
    char msg[96];
    sprintf_s(msg, sizeof(msg), "%s on final approach to runway 36, gate %d", a.callsign, a.stand + 1);
    setStatusMessage(msg);
}

static void beginTaxiIn(Aircraft& a) {
    float sz = STAND_Z[a.stand];
    a.path.count = 0;
    addPathPoint(a.path, a.x, a.z);
    addPathPoint(a.path, 0.0f, EXIT_RUNWAY_Z);
    addPathPoint(a.path, 8.0f, EXIT_RUNWAY_Z + 16.0f);
    addPathPoint(a.path, 30.0f, EXIT_TAXIWAY_Z + 6.0f);
    addPathPoint(a.path, 52.0f, EXIT_TAXIWAY_Z + 4.0f);
    addPathPoint(a.path, TAXIWAY_X, EXIT_TAXIWAY_Z - 8.0f);
    addPathPoint(a.path, TAXIWAY_X, sz + 12.0f);
    addPathPoint(a.path, 66.0f, sz);
    addPathPoint(a.path, 90.0f, sz);
    addPathPoint(a.path, STAND_X, sz);
    startPath(a, false, TAXI_SPEED);
    a.state = AC_TAXI_IN;
}

// =====================================================================
//  KEYBOARD COMMANDS
// =====================================================================

static int findFreeStand() {
    for (int s = 0; s < NUM_STANDS; s++) if (standOccupant[s] == -1) return s;
    return -1;
}

// F1-F4: choose which airplane the T / L commands (and the cameras) work with
void selectAircraft(int i) {
    if (i < 0 || i >= NUM_AIRCRAFT) return;
    followedAircraft = i;
    char msg[96];
    sprintf_s(msg, sizeof(msg), "Selected %s (%s)", fleet[i].callsign, aircraftStateName(fleet[i].state));
    setStatusMessage(msg);
}

// T: only the SELECTED airplane departs, and only if it is parked at a gate
void commandTakeoff() {
    int i = followedAircraft;
    char msg[96];
    if (fleet[i].state != AC_PARKED) {
        sprintf_s(msg, sizeof(msg), "%s cannot take off - it is not parked (%s)", fleet[i].callsign, aircraftStateName(fleet[i].state));
        setStatusMessage(msg);
        return;
    }
    beginDeparture(i);
    sprintf_s(msg, sizeof(msg), "%s: pushback approved, taxi to runway 36", fleet[i].callsign);
    setStatusMessage(msg);
}

// L: only the SELECTED airplane lands, and only if it is away (in the air)
void commandLanding() {
    int i = followedAircraft;
    char msg[96];
    if (fleet[i].state != AC_AWAY) {
        sprintf_s(msg, sizeof(msg), "%s cannot land - it is not in the air (%s)", fleet[i].callsign, aircraftStateName(fleet[i].state));
        setStatusMessage(msg);
        return;
    }
    int stand = findFreeStand();
    if (stand < 0) { setStatusMessage("No free gate for an arriving airplane."); return; }
    Aircraft& a = fleet[i];
    a.stand = stand;
    standOccupant[stand] = i;             // reserve the gate
    if (isRunwayBusy(i)) {
        a.state = AC_WAIT_APPROACH;       // lands automatically when the runway is free
        sprintf_s(msg, sizeof(msg), "%s holding in the air - runway busy", a.callsign);
        setStatusMessage(msg);
    }
    else {
        beginApproach(i);
    }
}

void cycleFollowedAircraft() {
    for (int k = 1; k <= NUM_AIRCRAFT; k++) {
        int i = (followedAircraft + k) % NUM_AIRCRAFT;
        if (isAircraftVisible(i)) { followedAircraft = i; return; }
    }
}

// =====================================================================
//  COLLISION AVOIDANCE BETWEEN MOVING OBJECTS
// =====================================================================

static void updateHoldStates() {
    for (int i = 0; i < NUM_AIRCRAFT; i++) {
        Aircraft& a = fleet[i];
        a.isHolding = false;
        a.hitStructure = false;
        if (!isAircraftVisible(i)) continue;

        CollisionBody myBody;
        getAircraftBody(i, myBody);

        // Airplane vs static structures: test each part's world box against the BVH
        for (int p = 0; p < myBody.numParts; p++) {
            if (findStaticCollision(localBoxToWorldAABB(myBody, myBody.localParts[p])) >= 0) a.hitStructure = true;
        }

        AABB probe;
        if (!getAircraftProbe(i, probe)) continue;

        // 1. Other airplanes in front of us?
        for (int j = 0; j < NUM_AIRCRAFT; j++) {
            if (j == i || !isAircraftVisible(j)) continue;
            CollisionBody other;
            getAircraftBody(j, other);
            if (!boxHitsBody(probe, other)) continue;

            // If both see each other, the lower index has right of way (prevents deadlock)
            AABB otherProbe;
            bool mutual = getAircraftProbe(j, otherProbe) && boxHitsBody(otherProbe, myBody);
            if (mutual && i < j) continue;

            a.isHolding = true;
            sprintf_s(a.holdReason, sizeof(a.holdReason), "waiting for %s", fleet[j].callsign);
        }

        // 2. Vehicles in front of us?
        for (int v = 0; v < NUM_VEHICLES; v++) {
            CollisionBody vb;
            getVehicleBody(v, vb);
            if (boxHitsBody(probe, vb)) {
                a.isHolding = true;
                strcpy_s(a.holdReason, sizeof(a.holdReason), "vehicle in the way");
            }
        }

        // 3. Structures in front of us?
        int c = findStaticCollision(probe);
        if (c >= 0) {
            a.isHolding = true;
            sprintf_s(a.holdReason, sizeof(a.holdReason), "blocked by %s", colliders[c].name);
        }

        // Deadlock breaker: after holding for a long time, continue slowly
        if (a.isHolding) a.holdFrames++;
        else a.holdFrames = 0;
        if (a.holdFrames > DEADLOCK_FRAMES) {
            a.isHolding = false;
            if (a.holdFrames > DEADLOCK_FRAMES + 120) a.holdFrames = 0;
        }
    }
}

// =====================================================================
//  PER-FRAME UPDATE (state machine)
// =====================================================================

static void updateAircraft(int i) {
    Aircraft& a = fleet[i];
    const float G = AIRCRAFT_GROUND_Y;

    if (a.enginesOn) a.propAngle = std::fmod(a.propAngle + 25.0f, 360.0f);

    // Ground taxi speed control (slow down near the end, stop when holding)
    if (isTaxiing(a)) {
        float wanted = a.targetSpeed;
        float remaining = distanceToPathEnd(a);
        if (remaining < 20.0f) wanted *= (0.25f + 0.75f * remaining / 20.0f);
        if (a.isHolding) wanted = 0.0f;
        if (a.speed < wanted) a.speed = std::fmin(wanted, a.speed + 0.008f);
        else a.speed = std::fmax(wanted, a.speed - 0.02f);
    }

    switch (a.state) {
    case AC_PARKED:
    case AC_AWAY:
        break;

    case AC_PUSHBACK:
        if (followPath(a)) {
            a.speed = 0.0f;
            beginTaxiOut(a);
        }
        break;

    case AC_TAXI_OUT:
        if (followPath(a)) {
            a.speed = 0.0f;
            a.state = AC_HOLD_SHORT;
        }
        break;

    case AC_HOLD_SHORT:
        if (!isRunwayBusy(i)) {
            beginLineUp(a);
            char msg[96];
            sprintf_s(msg, sizeof(msg), "%s: line up and wait, runway 36", a.callsign);
            setStatusMessage(msg);
        }
        else {
            a.isHolding = true;
            strcpy_s(a.holdReason, sizeof(a.holdReason), "runway occupied");
        }
        break;

    case AC_LINEUP:
        if (followPath(a)) {
            a.timer++;
            a.speed = 0.0f;
            if (a.timer > 45) {         // short pause on the runway
                a.timer = 0;
                a.heading = 0.0f;
                a.x = 0.0f;
                a.state = AC_TAKEOFF_ROLL;
                char msg[96];
                sprintf_s(msg, sizeof(msg), "%s: cleared for takeoff", a.callsign);
                setStatusMessage(msg);
            }
        }
        break;

    case AC_TAKEOFF_ROLL:
        a.speed = std::fmin(a.speed + 0.010f, 1.8f);
        a.z += a.speed;
        if (a.speed > 1.25f) a.pitch = std::fmin(a.pitch + 0.25f, 9.0f);   // rotate
        if (a.pitch > 4.0f) {
            a.y += a.speed * std::sin(a.pitch * DEG2RAD) * 0.6f;
            if (a.y > G + 1.0f) a.state = AC_CLIMB;
        }
        break;

    case AC_CLIMB:
        a.pitch = std::fmin(a.pitch + 0.05f, 12.0f);
        a.speed = std::fmin(a.speed + 0.008f, 2.4f);
        a.y += a.speed * std::sin(a.pitch * DEG2RAD);
        a.z += a.speed * std::cos(a.pitch * DEG2RAD);
        if (a.y > G + 12.0f) a.gearDown = false;
        if (a.z > 950.0f) {
            a.state = AC_AWAY;
            char msg[96];
            sprintf_s(msg, sizeof(msg), "%s has departed. Press L to bring it back.", a.callsign);
            setStatusMessage(msg);
        }
        break;

    case AC_WAIT_APPROACH:
        if (!isRunwayBusy(i)) beginApproach(i);
        break;

    case AC_APPROACH: {
        a.z += a.speed;
        float d = TOUCHDOWN_Z - a.z;                      // distance to touchdown point
        float slope = std::tan(GLIDE_SLOPE_DEG * DEG2RAD);
        if (d < 300.0f) a.gearDown = true;
        if (d > FLARE_DISTANCE) {
            a.y = G + d * slope;                           // straight glide path
            a.pitch += (3.0f - a.pitch) * 0.05f;
        }
        else if (d > 0.0f) {
            float t = d / FLARE_DISTANCE;                  // 1 -> 0 during the flare
            a.y = G + FLARE_DISTANCE * slope * t * t;      // curve flattens before touchdown
            a.pitch += ((3.0f + 4.0f * (1.0f - t)) - a.pitch) * 0.1f;
            a.speed *= 0.998f;
        }
        else {
            a.y = G;
            a.state = AC_ROLLOUT;
            char msg[96];
            sprintf_s(msg, sizeof(msg), "%s touchdown!", a.callsign);
            setStatusMessage(msg);
        }
        break;
    }

    case AC_ROLLOUT:
        a.pitch = std::fmax(0.0f, a.pitch - 0.08f);        // nose wheel comes down
        a.speed = std::fmax(0.45f, a.speed - 0.007f);       // braking down to exit speed
        a.z += a.speed;
        if (a.z >= EXIT_RUNWAY_Z - 12.0f) beginTaxiIn(a);
        break;

    case AC_TAXI_IN:
        if (followPath(a)) {
            a.speed = 0.0f;
            a.state = AC_PARKED;
            a.enginesOn = false;
            a.heading = 90.0f;
            char msg[96];
            sprintf_s(msg, sizeof(msg), "%s parked at gate %d", a.callsign, a.stand + 1);
            setStatusMessage(msg);
        }
        break;
    }
}

void updateFleet() {
    updateHoldStates();
    for (int i = 0; i < NUM_AIRCRAFT; i++) updateAircraft(i);
}

// =====================================================================
//  DRAWING
// =====================================================================

static void drawPushbackTug() {
    // Small yellow tug in front of the nose wheel
    glColor3f(0.95f, 0.75f, 0.1f);
    glPushMatrix();
    glTranslatef(0.0f, -3.2f, 15.5f);
    glScalef(2.4f, 1.4f, 3.5f);
    glutSolidCube(1.0);
    glPopMatrix();
    glColor3f(0.2f, 0.2f, 0.2f);
    glPushMatrix();
    glTranslatef(0.0f, -2.2f, 16.3f);
    glScalef(1.8f, 1.0f, 1.2f);
    glutSolidCube(1.0);
    glPopMatrix();
    // tow bar
    glPushMatrix();
    glTranslatef(0.0f, -3.4f, 13.0f);
    glScalef(0.2f, 0.2f, 2.5f);
    glutSolidCube(1.0);
    glPopMatrix();
}

void drawFleet() {
    for (int i = 0; i < NUM_AIRCRAFT; i++) {
        const Aircraft& a = fleet[i];
        if (!isAircraftVisible(i)) continue;
        if (cameraMode == 3 && i == followedAircraft) continue;   // cockpit view: we are inside this plane
        glPushMatrix();
        glTranslatef(a.x, a.y, a.z);
        glRotatef(a.heading, 0.0f, 1.0f, 0.0f);
        glRotatef(-a.pitch, 1.0f, 0.0f, 0.0f);
        drawAirplane(a.propAngle, a.gearDown, areHeadlightsOn && i == followedAircraft, a.livery, a.enginesOn);
        if (a.state == AC_PUSHBACK) drawPushbackTug();
        glPopMatrix();
    }
}
