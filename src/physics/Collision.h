#pragma once

#include <vector>

#include "graphics/Terrain.h"

/**
 * @brief Sciany, ploty i slupy jako odcinki w plaszczyznie XZ.
 *
 * Mapa jest podzielona na kwadratowe obszary. Kazdy obszar pamieta swoje odcinki, wiec sprawdzamy tylko te, ktore
 * leza blisko obiektu, a nie wszystkie na mapie. Traktor i beczki to okregi.
 */
class Collision
{
public:
    void build(const std::vector<Mesh>& meshes, const Terrain& terrain, bool allMeshes = false);
    [[nodiscard]] bool hits(float oldX, float oldZ, float x, float z, float radius) const;

private:
    /// odcinek od A do B
    struct Segment
    {
        float ax, az, bx, bz;
    };

    static float distance(const Segment& s, float x, float z);

    static constexpr float areaSize = 8.0f; ///< bok jednego obszaru w jednostkach swiata
    float minX = 0.0f;
    float minZ = 0.0f;
    int width = 0; ///< liczba obszarow po X
    int depth = 0; ///< liczba obszarow po Z
    std::vector<std::vector<Segment>> areas;
};
