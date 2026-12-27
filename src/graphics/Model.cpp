#include "Model.h"
#include "GraphStructs.h"
#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <QDebug>
#include <QString>
#include <QImage>
#include <QFileInfo>
#include <QHash>
#include <GL/gl.h>

static QHash<QString, GLuint> textureCache; ///< pamiec podreczna: sciezka pliku -> id tekstury, zeby nie wczytywac dwa razy
static QString currentModelDir; ///< folder aktualnie wczytywanego modelu, tam leza jego tekstury

/**
 * @brief Wczytuje obraz z dysku jako teksture OpenGL, z pamiecia podreczna.
 *
 * Ta sama tekstura bywa uzyta przez kilka meshy, wiec zapamietujemy juz wczytane i oddajemy gotowe id zamiast ladowac
 * plik drugi raz. Krowy i ziemia dostaja filtr GL_NEAREST, zeby piksele w stylu Minecrafta zostaly ostre.
 *
 * //? 1. zwroc id z pamieci podrecznej, jesli juz jest
 * //? 2. wczytaj obraz i odwroc go w pionie (Qt i OpenGL liczą Y z przeciwnych stron)
 * //? 3. utworz teksture OpenGL, ustaw powtarzanie i filtr
 * //? 4. zapisz id w pamieci podrecznej
 *
 * @param fullPath pelna sciezka do pliku z obrazem
 * @return id tekstury w OpenGL, 0 gdy nie udalo sie wczytac pliku
 */
static GLuint loadTextureFromFile(const QString& fullPath)
{
    if (textureCache.contains(fullPath))
    {
        return textureCache.value(fullPath);
    }

    QImage img(fullPath);
    if (img.isNull())
    {
        qWarning() << "Nie udalo sie wczytac tekstury:" << fullPath;
        return 0;
    }

    // Qt ma (0,0) w lewym górnym rogu a OpenGL w lewym dolnym
    img = img.convertToFormat(QImage::Format_RGBA8888).mirrored();

    GLuint texId = 0;
    glGenTextures(1, &texId);
    glBindTexture(GL_TEXTURE_2D, texId);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

    const QString lowerName = QFileInfo(fullPath).fileName().toLower();
    const GLint filter = (lowerName.contains("cow") || lowerName.contains("dirt"))
                         ? GL_NEAREST
                         : GL_LINEAR;

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);

    glTexImage2D(
        GL_TEXTURE_2D, 0, GL_RGBA,
        img.width(), img.height(), 0,
        GL_RGBA, GL_UNSIGNED_BYTE, img.constBits()
    );

    glBindTexture(GL_TEXTURE_2D, 0);
    textureCache.insert(fullPath, texId);
    qDebug() << "Zaladowano teksture:" << fullPath << "-> ID:" << texId;
    return texId;
}

/**
 * @brief Wczytuje model z pliku (np. .obj) biblioteka Assimp i zamienia go na meshe.
 *
 * Assimp sam rozbija model na trojkaty i liczy brakujace normalne, wiec nie parsujemy pliku recznie. Zapamietujemy
 * folder modelu, bo tekstury leza obok niego.
 *
 * //? 1. wczytaj plik z trojkatyzacja i gladkimi normalnymi
 * //? 2. sprawdz, czy scena jest kompletna
 * //? 3. zapamietaj folder i przejdz po wezlach sceny
 *
 * @param path sciezka do pliku modelu
 * @return true, gdy model wczytano poprawnie
 *
 * @example
 * Model m;
 * if (!m.loadModel("../assets/c330.obj")) { ... }
 */
bool Model::loadModel(const std::string& path)
{
    Assimp::Importer importer;
    const aiScene* scene = importer.ReadFile(
        path,
        aiProcess_Triangulate | aiProcess_GenSmoothNormals | aiProcess_JoinIdenticalVertices
    );

    if (!scene || scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE || !scene->mRootNode)
    {
        qWarning() << "ERROR::ASSIMP::" << importer.GetErrorString() << "\n";
        return false;
    }

    currentModelDir = QFileInfo(QString::fromStdString(path)).absolutePath();

    meshes.clear();
    processNode(scene->mRootNode, scene);
    qDebug() << "Zaladowano model: " << QString::fromStdString(path) << " | Ilosc meshy: " << meshes.size();
    return true;
}

/**
 * @brief Rysuje wszystkie meshe modelu jeden po drugim.
 */
void Model::draw() const
{
    for (const auto& mesh : meshes) mesh.draw();
}

/**
 * @brief Przechodzi rekurencyjnie po drzewie wezlow sceny i zamienia kazdy mesh na nasz Mesh.
 *
 * Model z Blendera to drzewo: wezel moze miec meshe i dzieci. Dlatego zaczynamy od korzenia, bierzemy meshe z
 * biezacego wezla, a potem wywolujemy te sama funkcje dla kazdego dziecka.
 *
 * @param node biezacy wezel drzewa sceny
 * @param scene cala scena z Assimpa, trzyma tablice meshy i materialow
 */
void Model::processNode(const aiNode* node, const aiScene* scene)
{
    for (uint i = 0; i < node->mNumMeshes; i++)
    {
        aiMesh* mesh = scene->mMeshes[node->mMeshes[i]];
        meshes.push_back(processMesh(mesh, scene));
    }

    for (uint i = 0; i < node->mNumChildren; i++)
    {
        processNode(node->mChildren[i], scene);
    }
}

/**
 * @brief Zamienia jednego mesha z Assimpa na nasz Mesh (wierzcholki, indeksy, kolor, tekstura).
 *
 * Gdy w pliku brakuje normalnych lub wspolrzednych tekstury, wstawiamy wartosci domyslne, zeby rysowanie sie nie
 * wywalilo. Kolor bierzemy z materialu, a teksture ladujemy tylko wtedy, gdy material ja ma.
 *
 * //? 1. przepisz wierzcholki (pozycja, normalna, wspolrzedne tekstury)
 * //? 2. przepisz indeksy trojkatow
 * //? 3. odczytaj kolor i teksture z materialu
 * //? 4. zloz Mesh i ustaw mu kolor oraz id tekstury
 *
 * @param mesh mesh z Assimpa do przepisania
 * @param scene cala scena, potrzebna do materialow
 * @return gotowy Mesh do rysowania
 */
Mesh Model::processMesh(aiMesh* mesh, const aiScene* scene)
{
    VecVrtx vertices;
    VecUI   indices;
    VecTxt  textures;

    for (uint i = 0; i < mesh->mNumVertices; i++)
    {
        Vertex v;
        const auto mmVi = mesh->mVertices[i];
        v.Position = QVector3D(mmVi.x, mmVi.y, mmVi.z);

        if (mesh->HasNormals())
        {
            const auto mmNi = mesh->mNormals[i];
            v.Normal = QVector3D(mmNi.x, mmNi.y, mmNi.z);
        }
        else
        {
            v.Normal = QVector3D(0.0f, 1.0f, 0.0f);
        }

        if (mesh->HasTextureCoords(0))
        {
            v.TexCoords = QVector2D(mesh->mTextureCoords[0][i].x, mesh->mTextureCoords[0][i].y);
        }
        else
        {
            v.TexCoords = QVector2D(0.0f, 0.0f);
        }

        vertices.push_back(v);
    }

    for (uint i = 0; i < mesh->mNumFaces; i++)
    {
        aiFace face = mesh->mFaces[i];
        for (uint j = 0; j < face.mNumIndices; j++)
        {
            indices.push_back(face.mIndices[j]);
        }
    }

    QVector3D diffuseColor(0.8f, 0.8f, 0.8f);
    GLuint texId = 0;

    if (mesh->mMaterialIndex >= 0)
    {
        aiMaterial* mat = scene->mMaterials[mesh->mMaterialIndex];
        aiColor3D kd(0.8f, 0.8f, 0.8f);
        if (mat->Get(AI_MATKEY_COLOR_DIFFUSE, kd) == AI_SUCCESS)
        {
            diffuseColor = QVector3D(kd.r, kd.g, kd.b);
        }

        if (mat->GetTextureCount(aiTextureType_DIFFUSE) > 0)
        {
            aiString texPath;
            if (mat->GetTexture(aiTextureType_DIFFUSE, 0, &texPath) == AI_SUCCESS)
            {
                const QString fileName = QFileInfo(QString::fromUtf8(texPath.C_Str())).fileName();
                texId = loadTextureFromFile(currentModelDir + "/" + fileName);
            }
        }
    }

    Mesh result(vertices, indices, textures);
    result.diffuseColor = diffuseColor;
    result.textureID = texId;
    return result;
}