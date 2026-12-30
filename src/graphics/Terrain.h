#pragma once

#include <vector>
#include "Mesh.h"

/**
 * @brief Mapa wysokosci i nawierzchni zbudowana z trojkatow swiata.
 *
 * Przy starcie gry wysokosc ziemi jest liczona w punktach siatki co jedna jednostke. W trakcie jazdy wystarczy
 * odczytac cztery sasiednie punkty i polaczyc je interpolacja dwuliniowa, bez przeszukiwania tysiecy trojkatow.
 */
class Terrain
{
public:
    void build(const std::vector<Mesh>& meshes);
    [[nodiscard]] float height(float x, float z, float fallback) const;
    [[nodiscard]] bool isRoad(float x, float z) const;

private:
    void addTriangle(const Vertex& a, const Vertex& b, const Vertex& c, const std::string& material);

    static constexpr float noGround = -1.0e9f; ///< punkt siatki, pod ktorym nie ma ziemi

    float minX = 0.0f;
    float minZ = 0.0f;
    int width = 0; ///< liczba punktow siatki po X
    int depth = 0; ///< liczba punktow siatki po Z
    std::vector<float> heights; ///< wysokosc ziemi w kazdym punkcie
    std::vector<char> road; ///< 1, gdy w punkcie jest droga
};
