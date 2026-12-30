#pragma once

#include <vector>

#include "Collision.h"

/**
 * @brief Beczki, ktore traktor moze przepychac.
 *
 * Zderzenie liczymy z zachowania pedu: traktor zwalnia, a beczka dostaje predkosc i sunie, az zatrzyma ja tarcie.
 */
class Barrels
{
public:
    void build(const std::vector<Mesh>& meshes, const Terrain& terrain);
    void update(const Collision& walls);
    void hit(float x, float z, float radius, float& velX, float& velZ);
    void draw(const Terrain& terrain) const;
    void reset();

private:
    /// jedna beczka
    struct Barrel
    {
        int shape; ///< numer mesha w shapes
        float x, z; ///< aktualny srodek
        float velX = 0.0f;
        float velZ = 0.0f;
        float startX = 0.0f; ///< miejsce na poczatku wyscigu
        float startZ = 0.0f;
    };

    /// wyglad beczki i miejsce, w ktorym lezy w modelu mapy
    struct Shape
    {
        Mesh mesh;
        float x, z; ///< srodek mesha
        float bottom; ///< Y spodu mesha
    };

    std::vector<Shape> shapes;
    std::vector<Barrel> barrels;

    static constexpr float radius = 0.7f;
    static constexpr float tractorMass = 2000.0f; ///< m1
    static constexpr float barrelMass = 500.0f; ///< m2
    static constexpr float restitution = 0.3f; ///< e, sprezystosc zderzenia od 0 do 1
    static constexpr float friction = 0.02f; ///< tarcie beczki o ziemie
};
