#include "Mesh.h"
#include <cmath>
#include <algorithm>
#include <GL/gl.h>

/**
 * @brief Tworzy mesha z gotowych tablic wierzcholkow, indeksow i tekstur.
 *
 * Tablice przyjmujemy przez wartosc i przenosimy (std::move), zeby ich nie kopiowac, bo modele maja tysiace wierzcholkow.
 *
 * @param vertices wierzcholki mesha
 * @param indices indeksy trojkatow
 * @param textures tekstury mesha
 */
Mesh::Mesh(VecVrtx vertices, VecUI indices, VecTxt textures)
    : vertices(std::move(vertices)),
      indices(std::move(indices)),
      textures(std::move(textures)) {}

/**
 * @brief Rysuje mesha trojkat po trojkacie.
 *
 * Gdy mesh ma teksture, uzywamy jej, a kolor ustawiamy na bialy, zeby nie zafarbowac obrazu. Gdy nie ma, uzywamy koloru
 * materialu z korekcja gamma (pow 1/2.2), bo kolory z pliku .obj sa liniowe, a ekran pokazuje je jasniej.
 *
 * //? 1. wlacz teksture albo ustaw kolor materialu
 * //? 2. narysuj trojkaty po indeksach (normalna, tekstura, wierzcholek)
 * //? 3. odepnij teksture, zeby nie wplynela na kolejne obiekty
 */
void Mesh::draw() const
{
    if (textureID != 0)
    {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, textureID);
        glColor3f(1.0f, 1.0f, 1.0f);
    }
    else
    {
        glDisable(GL_TEXTURE_2D);
        float r = std::pow(std::max(diffuseColor.x(), 0.0f), 1.0f / 2.2f);
        float g = std::pow(std::max(diffuseColor.y(), 0.0f), 1.0f / 2.2f);
        float b = std::pow(std::max(diffuseColor.z(), 0.0f), 1.0f / 2.2f);
        glColor3f(r, g, b);
    }

    glBegin(GL_TRIANGLES);
    for (uint i : indices)
    {
        const Vertex& v = vertices[i];

        const auto& nrm = v.Normal;
        const auto& pos = v.Position;

        glNormal3f(nrm.x(), nrm.y(), nrm.z());
        if (textureID != 0)
        {
            glTexCoord2f(v.TexCoords.x(), v.TexCoords.y());
        }
        glVertex3f(pos.x(), pos.y(), pos.z());
    }
    glEnd();

    if (textureID != 0)
    {
        glBindTexture(GL_TEXTURE_2D, 0);
        glDisable(GL_TEXTURE_2D);
    }
}