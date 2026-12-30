#include "Barrels.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>

/**
 * @brief Rozdziela mesh z beczkami na pojedyncze beczki i dostawia kilka na drodze.
 *
 * W pliku mapy wszystkie beczki sa jednym meshem. Trojkaty ze wspolnymi wierzcholkami naleza do tej samej beczki,
 * wiec laczymy je w grupy.
 *
 * @param meshes meshe z materialem beczek
 * @param terrain wysokosc ziemi
 */
void Barrels::build(const std::vector<Mesh>& meshes, const Terrain& terrain)
{
    shapes.clear();
    barrels.clear();
    for (const auto& mesh : meshes)
    {
        std::map<std::tuple<long, long, long>, int> ids; // ten sam punkt w przestrzeni = ten sam numer
        std::vector<int> parent;
        std::vector<int> pointOf(mesh.vertices.size());
        for (size_t i = 0; i < mesh.vertices.size(); i++)
        {
            const QVector3D& p = mesh.vertices[i].Position;
            const std::tuple<long, long, long> key(
                std::lround(p.x() * 100.0f), std::lround(p.y() * 100.0f), std::lround(p.z() * 100.0f)
            );
            const auto [it, added] = ids.try_emplace(key, static_cast<int>(parent.size()));
            if (added) parent.push_back(it->second);
            pointOf[i] = it->second;
        }

        const auto root = [&parent](int a)
        {
            while (parent[a] != a) a = parent[a] = parent[parent[a]];
            return a;
        };
        for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3)
        {
            const int first = root(pointOf[mesh.indices[i]]);
            parent[root(pointOf[mesh.indices[i + 1]])] = first;
            parent[root(pointOf[mesh.indices[i + 2]])] = first;
        }

        std::map<int, VecUI> groups;
        for (const uint index : mesh.indices) groups[root(pointOf[index])].push_back(index);

        for (const auto& [group, indices] : groups)
        {
            VecVrtx vertices;
            VecUI order;
            QVector3D low(1.0e9f, 1.0e9f, 1.0e9f);
            QVector3D high = -low;
            for (const uint index : indices)
            {
                const Vertex& v = mesh.vertices[index];
                order.push_back(static_cast<uint>(vertices.size()));
                vertices.push_back(v);
                for (int axis = 0; axis < 3; axis++)
                {
                    low[axis] = std::min(low[axis], v.Position[axis]);
                    high[axis] = std::max(high[axis], v.Position[axis]);
                }
            }
            Mesh barrel(vertices, order, {});
            barrel.textureID = mesh.textureID;
            barrel.diffuseColor = mesh.diffuseColor;
            const float x = (low.x() + high.x()) / 2.0f;
            const float z = (low.z() + high.z()) / 2.0f;
            barrels.push_back({static_cast<int>(shapes.size()), x, z});
            shapes.push_back({barrel, x, z, low.y()});
        }
    }
    if (shapes.empty()) return;

    // dodatkowe beczki na drodze, wygladaja jak pierwsza
    const float onRoad[][2] = {
        {-55.0f, 214.0f}, {-148.0f, 108.0f}, {-22.0f, 38.0f}, {127.0f, 15.0f}, {215.0f, 100.0f}, {-191.0f, -95.0f}
    };
    for (const auto& p : onRoad) barrels.push_back({0, p[0], p[1]});

    for (auto& b : barrels)
    {
        b.startX = b.x;
        b.startZ = b.z;
    }
}

/**
 * @brief Ustawia beczki z powrotem na miejsca i zatrzymuje je.
 */
void Barrels::reset()
{
    for (auto& b : barrels)
    {
        b.x = b.startX;
        b.z = b.startZ;
        b.velX = 0.0f;
        b.velZ = 0.0f;
    }
}

/**
 * @brief Przesuwa beczki o jeden tik, hamuje je tarciem i zatrzymuje na scianach.
 */
void Barrels::update(const Collision& walls)
{
    for (auto& b : barrels)
    {
        if (b.velX == 0.0f && b.velZ == 0.0f) continue;
        b.velX *= 1.0f - friction;
        b.velZ *= 1.0f - friction;
        if (walls.hits(b.x, b.z, b.x + b.velX, b.z + b.velZ, radius) || std::hypot(b.velX, b.velZ) < 0.002f)
        {
            b.velX = 0.0f;
            b.velZ = 0.0f;
            continue;
        }
        b.x += b.velX;
        b.z += b.velZ;
    }
}

/**
 * @brief Sprawdza zderzenie okregu traktora z beczkami i rozdziela ped miedzy nich.
 *
 * Liczymy wzdluz linii laczacej srodki (nx, nz). u1 i u2 to predkosci przed zderzeniem, w1 i w2 po nim.
 *
 * @param x srodek okregu traktora, os X
 * @param z srodek okregu traktora, os Z
 * @param tractorRadius promien okregu traktora
 * @param velX predkosc traktora po X, po zderzeniu mniejsza
 * @param velZ predkosc traktora po Z, po zderzeniu mniejsza
 */
void Barrels::hit(float x, float z, float tractorRadius, float& velX, float& velZ)
{
    for (auto& b : barrels)
    {
        const float dx = b.x - x;
        const float dz = b.z - z;
        const float dist = std::hypot(dx, dz);
        const float reach = tractorRadius + radius;
        if (dist >= reach || dist < 1.0e-4f) continue;

        const float nx = dx / dist;
        const float nz = dz / dist;
        const float u1 = velX * nx + velZ * nz;
        const float u2 = b.velX * nx + b.velZ * nz;
        if (u1 <= u2) continue; // oddalaja sie od siebie

        const float w1 = (tractorMass * u1 + barrelMass * u2 - barrelMass * restitution * (u1 - u2))
            / (tractorMass + barrelMass);
        const float w2 = w1 + restitution * (u1 - u2);
        velX += (w1 - u1) * nx;
        velZ += (w1 - u1) * nz;
        b.velX += (w2 - u2) * nx;
        b.velZ += (w2 - u2) * nz;
    }
}

/**
 * @brief Rysuje beczki w ich aktualnych miejscach, postawione na ziemi.
 */
void Barrels::draw(const Terrain& terrain) const
{
    for (const auto& b : barrels)
    {
        const Shape& s = shapes[b.shape];
        glPushMatrix();
        glTranslatef(b.x - s.x, terrain.height(b.x, b.z, s.bottom) - s.bottom, b.z - s.z);
        s.mesh.draw();
        glPopMatrix();
    }
}
