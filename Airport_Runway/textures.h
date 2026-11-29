#pragma once
#ifndef TEXTURES_H
#define TEXTURES_H

#include "globals.h"

// Texture IDs (0 = image not found, objects are then drawn with plain colours)
extern GLuint texGrass, texAsphalt, texConcrete, texFacade, texGlass, texHangar;

// Loads all .bmp images from the textures/ folder
void loadAllTextures();

// Loads one uncompressed 24-bit BMP file and returns an OpenGL texture ID (0 on failure)
GLuint loadBMPTexture(const char* fileName);

// Enables/disables 2D texturing with the given texture
void bindTexture(GLuint texID);
void unbindTexture();

// Box centred at the origin with texture coordinates on every face.
// uRepeat/vRepeat = how many times the image repeats across each face.
void drawTexturedBox(float sizeX, float sizeY, float sizeZ, GLuint texID, float uRepeat, float vRepeat);

// Flat textured rectangle on the ground (y = height) between two corners
void drawTexturedGroundQuad(float x1, float z1, float x2, float z2, float height, GLuint texID, float tileSize);

#endif
