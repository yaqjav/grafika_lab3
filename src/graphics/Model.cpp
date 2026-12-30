#include "Model.h"
#include "GraphStructs.h"
#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <QString>
#include <QImage>
#include <QFileInfo>
#include <QHash>
#include <GL/gl.h>
#include <vector>
#include <algorithm>

static QHash<QString, GLuint> textureCache; ///< pamiec podreczna: sciezka pliku -> id tekstury, zeby nie wczytywac dwa razy
static QString currentModelDir; ///< folder aktualnie wczytywanego modelu, tam leza jego tekstury

/**
 * @brief Ustawia przezroczystosc (kanal alfa) tekstury na podstawie maski z pliku .mtl.
 *
 * Gra nie ma alfy w .bmp. Gdy maska to ten sam plik, tlem jest kolor z rogu obrazka.
 * Gdy to osobny plik, czarny znaczy przezroczysty, a bialy widoczny.
 *
 * @param img obraz w formacie RGBA8888, juz odwrocony w pionie, zmieniany w miejscu
 * @param texPath sciezka tekstury
 * @param maskPath sciezka maski, pusta gdy material jej nie ma
 *
 * @example
 * applyAlpha(img, currentModelDir + "/korn_uv.bmp", currentModelDir + "/korn_uv.bmp");
 */
static void applyAlpha(QImage& img, const QString& texPath, const QString& maskPath)
{
    if (maskPath.isEmpty()) return;

    if (maskPath == texPath)
    {
        const QRgb key = img.pixel(0, 0);
        for (int y = 0; y < img.height(); y++)
        {
            for (int x = 0; x < img.width(); x++)
            {
                const QRgb c = img.pixel(x, y);
                if (c == key)
                    img.setPixel(x, y, qRgba(qRed(c), qGreen(c), qBlue(c), 0));
            }
        }
    }
    else
    {
        QImage mask(maskPath);
        if (mask.isNull())
        {
            qWarning() << "Nie udalo sie wczytac maski:" << maskPath;
            return;
        }

        mask = mask.flipped(Qt::Vertical);

        for (int y = 0; y < img.height(); y++)
        {
            for (int x = 0; x < img.width(); x++)
            {
                const QRgb c = img.pixel(x, y);
                img.setPixel(x, y, qRgba(qRed(c), qGreen(c), qBlue(c), qGray(mask.pixel(x, y))));
            }
        }
    }
}

/**
 * @brief Wczytuje obraz z dysku jako teksture OpenGL, z pamiecia podreczna.
 *
 * Ta sama tekstura bywa uzyta przez kilka meshy, wiec zapamietujemy juz wczytane i oddajemy gotowe id zamiast ladowac
 * plik drugi raz. Krowy i ziemia dostaja filtr GL_NEAREST, zeby piksele w stylu Minecrafta zostaly ostre.
 * @param fullPath pelna sciezka do pliku z obrazem
 * @param maskPath pelna sciezka do maski, pusta gdy material jej nie ma
 * @return id tekstury w OpenGL, 0 gdy nie udalo sie wczytac pliku
 */
static GLuint loadTextureFromFile(const QString& fullPath, const QString& maskPath)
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
    img = img.convertToFormat(QImage::Format_RGBA8888).flipped(Qt::Vertical);
    applyAlpha(img, fullPath, maskPath);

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
 * @brief Wyjmuje z modelu meshe o podanym materiale, zeby mozna bylo ruszac nimi osobno.
 *
 * @param material nazwa materialu z pliku .mtl
 * @return wyjete meshe, model juz ich nie rysuje
 */
std::vector<Mesh> Model::takeMeshes(const std::string& material)
{
    std::vector<Mesh> taken;
    for (auto it = meshes.begin(); it != meshes.end();)
    {
        if (it->material == material)
        {
            taken.push_back(*it);
            it = meshes.erase(it);
        }
        else ++it;
    }
    return taken;
}

/**
 * @brief Rysuje wszystkie meshe modelu jeden po drugim.
 */
void Model::draw() const
{
    for (const auto& mesh : meshes) mesh.draw();
}

/**
 * @brief Rysuje tylko meshe z listy nazw albo wszystkie poza nimi.
 *
 * Dzieki temu kolo mozna narysowac osobno z wlasnym przeksztalceniem, a ta sama lista pozwala pominac je przy
 * rysowaniu kadluba.
 *
 * @param names nazwy obiektow z Blendera
 * @param onList true rysuje meshe z listy, false wszystkie pozostale
 */
void Model::drawParts(const std::vector<std::string>& names, bool onList) const
{
    for (const auto& mesh : meshes)
    {
        if (const bool found = std::find(names.begin(), names.end(), mesh.name) != names.end(); found == onList)
            mesh.draw();
    }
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
        Mesh result = processMesh(mesh, scene);
        result.name = node->mName.C_Str();
        meshes.push_back(result);
        qDebug() << "MODEL::PROCESSNODE: LOADED " << result.name;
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
    std::string materialName;

    if (mesh->mMaterialIndex >= 0)
    {
        aiMaterial* mat = scene->mMaterials[mesh->mMaterialIndex];
        materialName = mat->GetName().C_Str();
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
                QString maskPath;
                aiString opacity; // map_d z pliku .mtl
                if (mat->GetTexture(aiTextureType_OPACITY, 0, &opacity) == AI_SUCCESS)
                    maskPath = currentModelDir + "/" + QFileInfo(QString::fromUtf8(opacity.C_Str())).fileName();
                texId = loadTextureFromFile(currentModelDir + "/" + fileName, maskPath);
            }
        }
    }

    Mesh result(vertices, indices, textures);
    result.diffuseColor = diffuseColor;
    result.textureID = texId;
    result.material = materialName;
    return result;
}