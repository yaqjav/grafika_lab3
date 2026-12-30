#include "Terrain.h"

#include <algorithm>
#include <cmath>

/**
 * @brief Sprawdza, czy material jest ziemia, po ktorej mozna jechac (trawa, droga, strumyk).
 *
 * Dachy, bale i plony maja inne tekstury, wiec traktor na nie nie wjezdza.
 */
static bool isGroundMaterial(const std::string& material)
{
    static const char* names[] = {
        "0001", "0002", "0003", "0004", "0005", "0006", "0013", "0014", "0016",
        "0018", "0019", "0020", "0021", "0022", "0024", "0027", "0028"
    };
    for (const char* name : names)
        if (material == std::string("farm_Tex_") + name + "_0") return true;
    return false;
}

/**
 * @brief Buduje siatke wysokosci ze wszystkich trojkatow ziemi.
 *
 * @param meshes meshe modelu swiata
 */
void Terrain::build(const std::vector<Mesh>& meshes)
{
    float maxX = -1.0e9f;
    float maxZ = -1.0e9f;
    minX = 1.0e9f;
    minZ = 1.0e9f;
    for (const auto& mesh : meshes)
    {
        if (!isGroundMaterial(mesh.material)) continue;
        for (const auto& v : mesh.vertices)
        {
            minX = std::min(minX, v.Position.x());
            maxX = std::max(maxX, v.Position.x());
            minZ = std::min(minZ, v.Position.z());
            maxZ = std::max(maxZ, v.Position.z());
        }
    }
    if (maxX < minX) return;

    width = static_cast<int>(maxX - minX) + 2;
    depth = static_cast<int>(maxZ - minZ) + 2;
    heights.assign(static_cast<size_t>(width) * depth, noGround);
    road.assign(heights.size(), 0);

    for (const auto& mesh : meshes)
    {
        if (!isGroundMaterial(mesh.material)) continue;
        for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3)
        {
            addTriangle(mesh.vertices[mesh.indices[i]], mesh.vertices[mesh.indices[i + 1]],
                        mesh.vertices[mesh.indices[i + 2]], mesh.material);
        }
    }
}

/**
 * @brief Wpisuje do siatki punkty lezace pod jednym trojkatem.
 *
 * Wspolrzedne barycentryczne mowia, czy punkt lezy w trojkacie i z jakimi wagami policzyc jego wysokosc. Pasy
 * brzegowe drogi maja na teksturze czesciowo trawe, wiec o drodze decyduje tam wspolrzedna u tekstury.
 *
 * @param a pierwszy wierzcholek
 * @param b drugi wierzcholek
 * @param c trzeci wierzcholek
 * @param material nazwa materialu trojkata
 */
void Terrain::addTriangle(const Vertex& a, const Vertex& b, const Vertex& c, const std::string& material)
{
    const QVector3D& p = a.Position;
    const QVector3D& q = b.Position;
    const QVector3D& r = c.Position;
    const float den = (q.z() - r.z()) * (p.x() - r.x()) + (r.x() - q.x()) * (p.z() - r.z());
    if (std::abs(den) < 1.0e-6f) return; // trojkat pionowy, to nie ziemia

    const int x0 = static_cast<int>(std::ceil(std::min({p.x(), q.x(), r.x()}) - minX));
    const int x1 = static_cast<int>(std::floor(std::max({p.x(), q.x(), r.x()}) - minX));
    const int z0 = static_cast<int>(std::ceil(std::min({p.z(), q.z(), r.z()}) - minZ));
    const int z1 = static_cast<int>(std::floor(std::max({p.z(), q.z(), r.z()}) - minZ));

    for (int iz = z0; iz <= z1; iz++)
    {
        for (int ix = x0; ix <= x1; ix++)
        {
            const float x = minX + static_cast<float>(ix);
            const float z = minZ + static_cast<float>(iz);
            const float wa = ((q.z() - r.z()) * (x - r.x()) + (r.x() - q.x()) * (z - r.z())) / den;
            const float wb = ((r.z() - p.z()) * (x - r.x()) + (p.x() - r.x()) * (z - r.z())) / den;
            const float wc = 1.0f - wa - wb;
            if (wa < -0.001f || wb < -0.001f || wc < -0.001f) continue;

            const size_t cell = static_cast<size_t>(iz) * width + ix;
            heights[cell] = std::max(heights[cell], wa * p.y() + wb * q.y() + wc * r.y());

            float u = wa * a.TexCoords.x() + wb * b.TexCoords.x() + wc * c.TexCoords.x();
            u -= std::floor(u);
            if (material == "farm_Tex_0016_0" || material == "farm_Tex_0024_0" // 0024 to linia startu
                || material == "farm_Tex_0018_0" || material == "farm_Tex_0019_0" // 0018-0027 to bruk na skrocie
                || material == "farm_Tex_0021_0" || material == "farm_Tex_0022_0" || material == "farm_Tex_0027_0"
                || ((material == "farm_Tex_0020_0" || material == "farm_Tex_0028_0") && u < 0.45f) // brzegi bruku
                || (material == "farm_Tex_0013_0" && u < 0.41f)
                || (material == "farm_Tex_0014_0" && u > 0.82f))
                road[cell] = 1;
        }
    }
}

/**
 * @brief Zwraca wysokosc ziemi w dowolnym punkcie (interpolacja dwuliniowa).
 *
 * @param x polozenie na osi X
 * @param z polozenie na osi Z
 * @param fallback wartosc, gdy punkt jest poza mapa
 * @return wysokosc ziemi
 */
float Terrain::height(float x, float z, float fallback) const
{
    const float gx = x - minX;
    const float gz = z - minZ;
    const int ix = static_cast<int>(std::floor(gx));
    const int iz = static_cast<int>(std::floor(gz));
    if (ix < 0 || iz < 0 || ix + 1 >= width || iz + 1 >= depth) return fallback;

    const size_t cell = static_cast<size_t>(iz) * width + ix;
    const float h00 = heights[cell];
    const float h10 = heights[cell + 1];
    const float h01 = heights[cell + width];
    const float h11 = heights[cell + width + 1];
    if (std::min({h00, h10, h01, h11}) <= noGround) return fallback;

    const float tx = gx - static_cast<float>(ix);
    const float tz = gz - static_cast<float>(iz);
    const float front = h00 + (h10 - h00) * tx;
    const float back = h01 + (h11 - h01) * tx;
    return front + (back - front) * tz;
}

/**
 * @brief Mowi, czy punkt lezy na drodze (patrzy na najblizszy punkt siatki).
 */
bool Terrain::isRoad(float x, float z) const
{
    const int ix = static_cast<int>(std::lround(x - minX));
    const int iz = static_cast<int>(std::lround(z - minZ));
    if (ix < 0 || iz < 0 || ix >= width || iz >= depth) return false;
    return road[static_cast<size_t>(iz) * width + ix] != 0;
}
