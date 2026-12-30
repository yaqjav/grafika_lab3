#include "Collision.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <string>
#include <tuple>

/**
 * @brief Sprawdza, czy material nalezy do przeszkody: stodoly, domy, ploty, slupy, maszyny i wieza wiatraka.
 *
 * Trawa i krzaki maja inne materialy, wiec mozna przez nie przejechac. Beczki (0017) sa osobno, bo sie ruszaja.
 */
static bool isWallMaterial(const std::string& material)
{
    static const char* names[] = {
        "farm_Tex_0009_0", "farm_Tex_0010_0", "farm_Tex_0011_0", "farm_Tex_0012_0", "farm_Tex_0015_0",
        "farm_Tex_0023_0", "farm_Tex_0025_0", "farm_Tex_0026_0", "farm_m2i1_uv", "farm_tlo_21"
    };
    return std::any_of(std::begin(names), std::end(names), [&](const char* name) { return material == name; });
}

/**
 * @brief Zamienia trojkaty przeszkod na odcinki i rozklada je po obszarach.
 *
 * Bierzemy tylko trojkaty na wysokosci traktora. Dzieki temu dach albo belka nad brama nie zatrzymuja, a przez
 * otwarta stodole da sie przejechac. Powtarzajace sie odcinki zapisujemy raz.
 *
 * @param meshes meshe modelu swiata
 * @param terrain wysokosc ziemi
 * @param allMeshes true bierze wszystkie trojkaty, bez patrzenia na material i wysokosc (granica mapy)
 */
void Collision::build(const std::vector<Mesh>& meshes, const Terrain& terrain, const bool allMeshes)
{
    constexpr float low = 0.5f; // nizsze rzeczy traktor przejezdza
    constexpr float high = 2.5f; // wyzsze sa nad traktorem
    constexpr float snap = 5.0f; // punkty zaokraglamy do 0.2 jednostki

    std::set<std::tuple<int, int, int, int>> unique;
    for (const auto& mesh : meshes)
    {
        if (!allMeshes && !isWallMaterial(mesh.material)) continue;
        for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3)
        {
            const QVector3D p[3] = {
                mesh.vertices[mesh.indices[i]].Position,
                mesh.vertices[mesh.indices[i + 1]].Position,
                mesh.vertices[mesh.indices[i + 2]].Position
            };
            const float ground = terrain.height(
                (p[0].x() + p[1].x() + p[2].x()) / 3.0f, (p[0].z() + p[1].z() + p[2].z()) / 3.0f, 1.0e6f
            );
            if (!allMeshes && std::max({p[0].y(), p[1].y(), p[2].y()}) < ground + low) continue;
            if (!allMeshes && std::min({p[0].y(), p[1].y(), p[2].y()}) > ground + high) continue;

            for (int e = 0; e < 3; e++)
            {
                std::pair<int, int> a(std::lround(p[e].x() * snap), std::lround(p[e].z() * snap));
                std::pair<int, int> b(std::lround(p[(e + 1) % 3].x() * snap), std::lround(p[(e + 1) % 3].z() * snap));
                if (a == b) continue; // pionowa krawedz, z gory to punkt
                if (b < a) std::swap(a, b);
                unique.insert({a.first, a.second, b.first, b.second});
            }
        }
    }
    if (unique.empty()) return;

    std::vector<Segment> segments;
    float maxX = -1.0e9f;
    float maxZ = -1.0e9f;
    minX = 1.0e9f;
    minZ = 1.0e9f;
    for (const auto& [ax, az, bx, bz] : unique)
    {
        const Segment s{ax / snap, az / snap, bx / snap, bz / snap};
        segments.push_back(s);
        minX = std::min({minX, s.ax, s.bx});
        maxX = std::max({maxX, s.ax, s.bx});
        minZ = std::min({minZ, s.az, s.bz});
        maxZ = std::max({maxZ, s.az, s.bz});
    }

    width = static_cast<int>((maxX - minX) / areaSize) + 1;
    depth = static_cast<int>((maxZ - minZ) / areaSize) + 1;
    areas.assign(static_cast<size_t>(width) * depth, {});
    for (const auto& s : segments)
    {
        const int x0 = static_cast<int>((std::min(s.ax, s.bx) - minX) / areaSize);
        const int x1 = static_cast<int>((std::max(s.ax, s.bx) - minX) / areaSize);
        const int z0 = static_cast<int>((std::min(s.az, s.bz) - minZ) / areaSize);
        const int z1 = static_cast<int>((std::max(s.az, s.bz) - minZ) / areaSize);
        for (int iz = z0; iz <= z1; iz++)
            for (int ix = x0; ix <= x1; ix++)
                areas[static_cast<size_t>(iz) * width + ix].push_back(s);
    }
}

/**
 * @brief Liczy odleglosc punktu od odcinka.
 *
 * t mowi, gdzie na odcinku AB lezy rzut punktu: 0 to A, 1 to B. Ograniczamy je, zeby nie wyjsc poza konce.
 */
float Collision::distance(const Segment& s, float x, float z)
{
    const float dx = s.bx - s.ax;
    const float dz = s.bz - s.az;
    const float t = std::clamp(((x - s.ax) * dx + (z - s.az) * dz) / (dx * dx + dz * dz), 0.0f, 1.0f);
    return std::hypot(x - (s.ax + t * dx), z - (s.az + t * dz));
}

/**
 * @brief Mowi, czy okrag po ruchu wchodzi w przeszkode.
 *
 * Kolizja liczy sie tylko wtedy, gdy przez ten ruch zblizamy sie do odcinka. Dzieki temu od sciany zawsze da sie
 * odjechac i nie mozna w niej utknac.
 *
 * @param oldX pozycja przed ruchem, os X
 * @param oldZ pozycja przed ruchem, os Z
 * @param x pozycja po ruchu, os X
 * @param z pozycja po ruchu, os Z
 * @param radius promien okregu
 * @return true, gdy ruch trzeba zatrzymac
 */
bool Collision::hits(float oldX, float oldZ, float x, float z, float radius) const
{
    const int x0 = std::max(static_cast<int>(std::floor((x - radius - minX) / areaSize)), 0);
    const int x1 = std::min(static_cast<int>(std::floor((x + radius - minX) / areaSize)), width - 1);
    const int z0 = std::max(static_cast<int>(std::floor((z - radius - minZ) / areaSize)), 0);
    const int z1 = std::min(static_cast<int>(std::floor((z + radius - minZ) / areaSize)), depth - 1);

    for (int iz = z0; iz <= z1; iz++)
    {
        for (int ix = x0; ix <= x1; ix++)
        {
            for (const auto& s : areas[static_cast<size_t>(iz) * width + ix])
            {
                const float now = distance(s, x, z);
                if (now <= radius && now < distance(s, oldX, oldZ) - 1.0e-5f) return true;
            }
        }
    }
    return false;
}
