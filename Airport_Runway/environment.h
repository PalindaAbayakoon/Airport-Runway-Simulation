#pragma once
#ifndef ENVIRONMENT_H
#define ENVIRONMENT_H

#include "globals.h"

// ----- Drawing helpers (boxes that are also registered as colliders) -----
void solidBox(float cx, float cy, float cz, float sx, float sy, float sz);
void texturedSolidBox(float cx, float cy, float cz, float sx, float sy, float sz, GLuint tex, float u, float v);

// ----- Set-up -----
void generateEnvironmentLayout();   // trees, recursive terrain, display lists, clouds
void registerAirportColliders();    // collision registration pass (see collision.h)
void updateEnvironment();           // clouds drifting, jet bridges moving

// ----- Recursive scenery -----
float getTerrainHeight(float x, float z);                         // height of the hills at (x, z)
void  subdivideTerrain(int x0, int z0, int x1, int z1, float roughness);    // recursive midpoint displacement
void  drawFractalBranch(GLUquadric* q, float length, float radius, int depth, int variant);  // recursive tree
void  drawCloudPuff(float radius, int depth, unsigned int& seed);           // recursive cloud
void  drawTerrain();
void  drawClouds();

// ----- Whole static scene -----
void drawAirportScene();

// ----- Ground surfaces and markings -----
void drawRunway();
void drawTaxiwaysAndApron();
void drawSevenSegmentDigit(int digit, float cx, float cz, float width, float height, float angleDeg);

// ----- Lights -----
void drawLighting();
void drawRunwayLights();
void drawApproachLights();
void drawPAPI();

// ----- Buildings & structures -----
void drawControlTower(float x, float y, float z);
void drawConcourseAndJetBridges();
void drawHangarBay(float width, float depth, float height);
void drawMaintenanceAreaAndHangars();
void drawTerminalAccessRoad();
void drawTallBuilding(float x, float y, float z);
void drawSignalTower(float x, float z);
void drawLampTower(float x, float z);
void drawWindsock(float x, float z);
void drawPerimeterFenceAndGates();

// ----- Trees -----
void drawTree(float x, float z, float scale);
void drawPineTree(float x, float z, float scale);
void drawFloweredBush(float x, float z, float scale);
void drawFractalTree(float x, float z, float scale, int variant);
void drawEnvironmentObjects();

#endif
