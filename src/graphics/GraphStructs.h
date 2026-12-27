#pragma once

#include <QVector2D>
#include <QVector3D>
#include <string>
#include <vector>


/**
 * @brief Jeden wierzcholek modelu 3D.
 *
 * Trzyma wszystko, czego OpenGL potrzebuje do narysowania punktu: gdzie jest, w ktora strone "patrzy" powierzchnia
 * (potrzebne do swiatla) i ktory kawalek tekstury na nim lezy.
 */
struct Vertex
{
    QVector3D Position; ///< polozenie w przestrzeni (x, y, z)
    QVector3D Normal; ///< wektor normalny, kierunek powierzchni dla oswietlenia
    QVector2D TexCoords; ///< wspolrzedne tekstury (u, v)
};

/**
 * @brief Opis tekstury przypisanej do mesha.
 */
struct Texture
{
    uint id; ///< identyfikator tekstury w OpenGL
    std::string type; ///< rodzaj tekstury, np. diffuse
    std::string path; ///< sciezka do pliku z obrazem
};

/// Tablica wierzcholkow mesha
using VecVrtx = std::vector<Vertex>;
/// Tablica indeksow, co trzy kolejne tworza jeden trojkat
using VecUI = std::vector<uint>;
/// Tablica tekstur mesha
using VecTxt = std::vector<Texture>;
