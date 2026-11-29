#pragma once
#ifndef AIRCRAFT_H
#define AIRCRAFT_H

#include "collision.h"
#include "layout.h"

// =====================================================================
//  AIRCRAFT FLEET & ANIMATION STATE MACHINE
//
//  Departure (T):  PARKED -> PUSHBACK -> TAXI_OUT -> HOLD_SHORT -> LINEUP
//                  -> TAKEOFF_ROLL -> CLIMB -> AWAY
//  Arrival   (L):  AWAY -> WAIT_APPROACH -> APPROACH -> ROLLOUT -> TAXI_IN -> PARKED
//  Each command moves ONLY the airplane selected with F1-F4. The runway is
//  shared one plane at a time: departures hold short and arrivals wait in
//  the air until the runway is free.
// =====================================================================

enum AircraftState {
    AC_PARKED, AC_PUSHBACK, AC_TAXI_OUT, AC_HOLD_SHORT, AC_LINEUP,
    AC_TAKEOFF_ROLL, AC_CLIMB, AC_AWAY,
    AC_WAIT_APPROACH, AC_APPROACH, AC_ROLLOUT, AC_TAXI_IN
};

// A ground route: list of (x, z) points that the plane follows exactly
const int MAX_PATH_POINTS = 400;
struct PathPoint { float x, z; };
struct GroundPath {
    PathPoint pts[MAX_PATH_POINTS];
    int count;
};

struct Aircraft {
    char  callsign[12];
    int   livery;                 // colour scheme index
    float x, y, z;
    float heading, pitch;         // degrees
    float speed;                  // world units per frame
    AircraftState state;
    int   stand;                  // gate index, -1 if none

    GroundPath path;              // current ground route
    int   pathIndex;              // we are moving from pts[pathIndex] to pts[pathIndex+1]
    bool  pathReverse;            // true during pushback (moving backwards)
    float targetSpeed;

    bool  gearDown;
    bool  enginesOn;
    float propAngle;
    bool  isHolding;              // stopped by collision avoidance
    bool  hitStructure;           // its box overlaps a static structure
    char  holdReason[40];
    int   timer;                  // frame counter used by some states
    int   holdFrames;             // how long we have been holding (deadlock breaker)
};

const int NUM_AIRCRAFT = 4;
extern Aircraft fleet[NUM_AIRCRAFT];
extern int followedAircraft;          // aircraft the chase / tower cameras look at
extern int standOccupant[NUM_STANDS];

void initFleet();
void updateFleet();
void drawFleet();

// Keyboard commands
void selectAircraft(int i);        // F1-F4
void commandTakeoff();             // T: selected airplane departs
void commandLanding();             // L: selected airplane lands
void cycleFollowedAircraft();

// Collision helpers
bool isAircraftVisible(int i);
void getAircraftBody(int i, CollisionBody& body);
bool getAircraftProbe(int i, AABB& probe);   // world box just ahead of a moving plane
const char* aircraftStateName(AircraftState s);

// Recursive Chaikin corner-cutting used to turn straight-line routes into smooth curves
void smoothPathRecursive(GroundPath& path, int levels);
void addPathPoint(GroundPath& path, float x, float z);

#endif
