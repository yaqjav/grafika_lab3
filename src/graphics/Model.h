#pragma once

#include <string>
#include <vector>
#include <assimp/scene.h>
#include "Mesh.h"

/**
 * @brief Model 3D zlozony z meshy, wczytywany z pliku (np. traktor, swiat).
 *
 * Klasa chowa Assimpa w srodku: na zewnatrz wystarcza loadModel i draw.
 */
class Model
{
    std::vector<Mesh> meshes; ///< meshe, z ktorych sklada sie model

    void processNode(const aiNode* node, const aiScene* scene);
    Mesh processMesh(aiMesh* mesh, const aiScene* scene);

public:
    Model() = default;
    explicit Model(const std::string& path) { loadModel(path); }

    bool loadModel(const std::string& path);
    std::vector<Mesh> takeMeshes(const std::string& material);
    void draw() const;
    [[nodiscard]] const std::vector<Mesh>& getMeshes() const { return meshes; }
    void drawParts(const std::vector<std::string>& names, bool onList) const;
};