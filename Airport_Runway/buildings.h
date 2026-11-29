#pragma once
#ifndef BUILDINGS_H
#define BUILDINGS_H

// =====================================================================
//  BUILDINGS WITH WINDOWS AND NIGHT LIGHTS
//  Every building has its own window style:
//    Passenger terminal : 3-storey glass curtain wall + wave roof + lit canopy
//    Airport hotel      : balcony rows, rounded ends, coloured room lights
//    Cargo terminal     : horizontal ribbon windows + loading doors
//    Fire station       : white-framed square windows + garage doors
//    Office towers      : square grid / round glass rings / stepped vertical strips
// =====================================================================

// Shared window helper: a grid of window panes on one flat face of a building.
//   (ox, oy, oz) = bottom-left corner of the grid, (ux, uz) = direction along the face,
//   (nx, nz) = outward normal of the face. At night a percentage of windows glow.
void drawWindowGrid(float ox, float oy, float oz, float ux, float uz, float nx, float nz,
                    int cols, int rows, float spacingU, float spacingV, float winW, float winH,
                    int seed, float litR, float litG, float litB, int litPercent);

// Soft additive light halo, only drawn at night
void drawGlow(float x, float y, float z, float radius, float r, float g, float b);

// 3D text with the GLUT stroke font, centred on the origin, in the X-Y plane
void drawStrokeText(const char* text, float height);

void drawPassengerTerminal();
void drawAirportHotel(float x, float z);
void drawCargoTerminal(float x, float z);
void drawFireStation(float x, float z);
void drawOfficeGridTower(float x, float z);
void drawOfficeRoundTower(float x, float z);
void drawOfficeSteppedTower(float x, float z);
void drawAllBuildings();

#endif
