#pragma once

#include "GraphStructs.h"
#include <GL/gl.h>
#include <string>

/**
 * @brief Jeden kawalek modelu 3D, czyli zestaw trojkatow z jednym materialem.
 *
 * Model sklada sie z wielu meshy (np. kolo, kabina), a kazdy ma wlasny kolor albo teksture. Dzieki temu mozna
 * narysowac je jeden po drugim bez przelaczania materialu w srodku trojkata.
 */
class Mesh
{
public:
    std::string name;
    std::string material; ///< nazwa materialu z pliku .mtl
    VecVrtx vertices;
    VecUI indices;
    VecTxt textures;

    QVector3D diffuseColor;
    GLuint textureID = 0;

    Mesh(VecVrtx vertices, VecUI indices, VecTxt textures);

    void draw() const;
};