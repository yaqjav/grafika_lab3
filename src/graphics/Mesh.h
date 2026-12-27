#pragma once

#include "GraphStructs.h"
#include <GL/gl.h>

/**
 * @brief Jeden kawalek modelu 3D, czyli zestaw trojkatow z jednym materialem.
 *
 * Model sklada sie z wielu meshy (np. kolo, kabina), a kazdy ma wlasny kolor albo teksture. Dzieki temu mozna
 * narysowac je jeden po drugim bez przelaczania materialu w srodku trojkata.
 */
class Mesh
{
public:
    VecVrtx vertices; ///< wierzcholki mesha
    VecUI   indices; ///< indeksy, po trzy na trojkat
    VecTxt  textures; ///< tekstury mesha

    QVector3D diffuseColor; ///< kolor, uzywany gdy mesh nie ma tekstury
    GLuint    textureID = 0; ///< id tekstury w OpenGL, 0 oznacza brak tekstury

    Mesh(VecVrtx vertices, VecUI indices, VecTxt textures);

    void draw() const;
};