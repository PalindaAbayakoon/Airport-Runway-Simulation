#pragma once
#ifndef STRUCTURES_H
#define STRUCTURES_H

struct EnvironmentObject {
    float x, z;
    int type; // 0: Cone Tree, 1: Pine Tree, 2: Flower Bush
    float scale;
};

const int NUM_ENV_OBJECTS = 45;
extern EnvironmentObject envObjects[NUM_ENV_OBJECTS];

#endif