#pragma once
#ifndef VEHICLES_H
#define VEHICLES_H

#include "aircraft.h"

// =====================================================================
//  GROUND SERVICE VEHICLES
//  A fuel truck and a follow-me car drive a loop around the apron.
//  They use collision detection to give way: a vehicle stops when the
//  box in front of it touches an airplane or another vehicle.
// =====================================================================

struct GroundVehicle {
    int   type;              // 0 = fuel truck, 1 = follow-me car
    float x, z, heading;
    float speed;
    float distanceAlong;     // position along the loop route
    bool  isHolding;
};

const int NUM_VEHICLES = 2;
extern GroundVehicle vehicles[NUM_VEHICLES];
extern GroundPath vehicleRoute;

void initVehicles();
void updateVehicles();
void drawVehicles();
void getVehicleBody(int i, CollisionBody& body);
void getVehicleProbe(int i, AABB& probe);

#endif
