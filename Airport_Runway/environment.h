#pragma once
#ifndef ENVIRONMENT_H
#define ENVIRONMENT_H

#ifdef _WIN32
#include <windows.h>
#endif
#include <glut.h>

// Environment, Foliage, Airport Terminal, Control Tower, Hangars, Maintenance Stands, Roads, Lighting
void generateEnvironmentLayout();
GLuint createCheckerboardTexture();
void drawTree(float x, float z, float scale);
void drawPineTree(float x, float z, float scale);
void drawFloweredBush(float x, float z, float scale);
void drawControlTower(float x, float y, float z);
void drawAirportTerminal(float x, float y, float z);
void drawHangarBay(float width, float depth, float height);
void drawMaintenanceStandAndHangars();
void drawTerminalAccessRoad();
void drawLighting();
void drawTallBuilding(float x, float y, float z);
void drawSignalTower(float x, float z);
void drawLampTower(float x, float z);
void drawFenceSegment(float x1, float z1, float x2, float z2);
void drawEntranceGate(float x, float z);
void drawPerimeterFenceAndGates();


#endif 