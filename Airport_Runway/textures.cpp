#include <cstdio>
#include <cstdlib>       // before glut.h, otherwise glut redefines exit()
#include "textures.h"

GLuint texGrass = 0, texAsphalt = 0, texConcrete = 0, texFacade = 0, texGlass = 0, texHangar = 0;

// ---------------------------------------------------------------------
// BMP LOADER
// A BMP file = 54 byte header + raw pixel rows (bottom row first, BGR order,
// each row padded to a multiple of 4 bytes).
// ---------------------------------------------------------------------
static GLuint loadBMPFromPath(const char* path) {
    FILE* file = nullptr;
    if (fopen_s(&file, path, "rb") != 0 || file == nullptr) return 0;

    unsigned char header[54];
    if (fread(header, 1, 54, file) != 54 || header[0] != 'B' || header[1] != 'M') {
        fclose(file);
        return 0;
    }

    int dataOffset = *(int*)&header[10];
    int width = *(int*)&header[18];
    int height = *(int*)&header[22];
    short bitsPerPixel = *(short*)&header[28];
    if (bitsPerPixel != 24 || width <= 0 || height <= 0) {
        fclose(file);
        return 0;
    }

    int rowSize = (width * 3 + 3) & ~3;
    unsigned char* rowBuffer = (unsigned char*)malloc(rowSize);
    unsigned char* pixels = (unsigned char*)malloc(width * height * 3);
    fseek(file, dataOffset, SEEK_SET);

    for (int y = 0; y < height; y++) {
        fread(rowBuffer, 1, rowSize, file);
        for (int x = 0; x < width; x++) {
            // BGR -> RGB. Rows are already bottom-up which matches OpenGL's t=0 at the bottom.
            pixels[(y * width + x) * 3 + 0] = rowBuffer[x * 3 + 2];
            pixels[(y * width + x) * 3 + 1] = rowBuffer[x * 3 + 1];
            pixels[(y * width + x) * 3 + 2] = rowBuffer[x * 3 + 0];
        }
    }
    fclose(file);
    free(rowBuffer);

    GLuint texID;
    glGenTextures(1, &texID);
    glBindTexture(GL_TEXTURE_2D, texID);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    gluBuild2DMipmaps(GL_TEXTURE_2D, GL_RGB, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels);
    glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE); // texture colour x lighting

    free(pixels);
    return texID;
}

GLuint loadBMPTexture(const char* fileName) {
    // Visual Studio runs the program from the project folder, but the .exe may also be
    // started from Debug/ so we try a few relative folders.
    const char* folders[] = { "textures/", "../textures/", "../../textures/" };
    char path[256];
    for (int i = 0; i < 3; i++) {
        sprintf_s(path, sizeof(path), "%s%s", folders[i], fileName);
        GLuint id = loadBMPFromPath(path);
        if (id != 0) return id;
    }
    printf("Texture not found: %s (using plain colour)\n", fileName);
    return 0;
}

void loadAllTextures() {
    texGrass = loadBMPTexture("grass.bmp");
    texAsphalt = loadBMPTexture("asphalt.bmp");
    texConcrete = loadBMPTexture("concrete.bmp");
    texFacade = loadBMPTexture("facade.bmp");
    texGlass = loadBMPTexture("glass.bmp");
    texHangar = loadBMPTexture("hangar.bmp");
}

void bindTexture(GLuint texID) {
    if (texID == 0) return;
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, texID);
}

void unbindTexture() {
    glDisable(GL_TEXTURE_2D);
}

void drawTexturedBox(float sx, float sy, float sz, GLuint texID, float uRep, float vRep) {
    float x = sx / 2.0f, y = sy / 2.0f, z = sz / 2.0f;
    bindTexture(texID);
    glBegin(GL_QUADS);
    // Front (+Z)
    glNormal3f(0, 0, 1);
    glTexCoord2f(0, 0);       glVertex3f(-x, -y, z);
    glTexCoord2f(uRep, 0);    glVertex3f(x, -y, z);
    glTexCoord2f(uRep, vRep); glVertex3f(x, y, z);
    glTexCoord2f(0, vRep);    glVertex3f(-x, y, z);
    // Back (-Z)
    glNormal3f(0, 0, -1);
    glTexCoord2f(0, 0);       glVertex3f(x, -y, -z);
    glTexCoord2f(uRep, 0);    glVertex3f(-x, -y, -z);
    glTexCoord2f(uRep, vRep); glVertex3f(-x, y, -z);
    glTexCoord2f(0, vRep);    glVertex3f(x, y, -z);
    // Right (+X)
    glNormal3f(1, 0, 0);
    glTexCoord2f(0, 0);       glVertex3f(x, -y, z);
    glTexCoord2f(uRep, 0);    glVertex3f(x, -y, -z);
    glTexCoord2f(uRep, vRep); glVertex3f(x, y, -z);
    glTexCoord2f(0, vRep);    glVertex3f(x, y, z);
    // Left (-X)
    glNormal3f(-1, 0, 0);
    glTexCoord2f(0, 0);       glVertex3f(-x, -y, -z);
    glTexCoord2f(uRep, 0);    glVertex3f(-x, -y, z);
    glTexCoord2f(uRep, vRep); glVertex3f(-x, y, z);
    glTexCoord2f(0, vRep);    glVertex3f(-x, y, -z);
    // Top (+Y) and bottom (-Y) use a small repeat so roofs are not stretched
    glNormal3f(0, 1, 0);
    glTexCoord2f(0, 0); glVertex3f(-x, y, z);
    glTexCoord2f(1, 0); glVertex3f(x, y, z);
    glTexCoord2f(1, 1); glVertex3f(x, y, -z);
    glTexCoord2f(0, 1); glVertex3f(-x, y, -z);
    glNormal3f(0, -1, 0);
    glTexCoord2f(0, 0); glVertex3f(-x, -y, -z);
    glTexCoord2f(1, 0); glVertex3f(x, -y, -z);
    glTexCoord2f(1, 1); glVertex3f(x, -y, z);
    glTexCoord2f(0, 1); glVertex3f(-x, -y, z);
    glEnd();
    unbindTexture();
}

void drawTexturedGroundQuad(float x1, float z1, float x2, float z2, float h, GLuint texID, float tile) {
    bindTexture(texID);
    glBegin(GL_QUADS);
    glNormal3f(0.0f, 1.0f, 0.0f);
    glTexCoord2f(x1 / tile, z2 / tile); glVertex3f(x1, h, z2);
    glTexCoord2f(x2 / tile, z2 / tile); glVertex3f(x2, h, z2);
    glTexCoord2f(x2 / tile, z1 / tile); glVertex3f(x2, h, z1);
    glTexCoord2f(x1 / tile, z1 / tile); glVertex3f(x1, h, z1);
    glEnd();
    unbindTexture();
}
