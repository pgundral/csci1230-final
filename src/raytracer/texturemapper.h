// texturemapper.h
#pragma once
#include <QImage>
#include <string>
#include <vector>
#include "raytracer/intersection.h"
#include "utils/ini_utils.h"

struct Texture {
    std::string filename;
    QImage image;
    std::vector<QImage> mipmaps;
};

// new struct for antialiasing support
struct PixelFootprint {
    glm::vec3 worldDx = glm::vec3(0.f);
    glm::vec3 worldDy = glm::vec3(0.f);
    bool valid = false;
};

// texture class!
class TextureMapper {
public:
    // helpers to load textures and get UV coords
    void loadTextures(std::vector<PreparedShape>& shapes,
                      TextureFilterType filterType, bool enableMipMapping,
                      bool debugColors);
    glm::vec2 getUV(Intersection& hit);
    float mipLevel(Intersection& objectHit, PixelFootprint& footprint);
    // gets base diffuse color at those coords to send to lighting
    glm::vec3 diffuseColor(Intersection& hit, glm::vec2 uv,
                           SceneGlobalData& global, bool textureEnabled,
                           float level);

private:
    std::vector<Texture> m_textures;
    TextureFilterType m_filterType = TextureFilterType::Nearest;
    bool m_enableMipMapping = false;
    bool m_debugColors = false;
    void generateMipmaps(Texture& texture);
    bool uvDerivatives(Intersection& hit, glm::vec3& du, glm::vec3& dv);
    int findTexture(std::string filename);
    float longitudeU(glm::vec3 position);
    int repeatedIndex(float coordinate, float repeat, int size);
    glm::vec3 sampleTexture(QImage& image, glm::vec2 uv,
                            float repeatU, float repeatV);
    // added fxs for antialias sampling
    int wrapIndex(int index, int size);
    glm::vec3 texelColor(QImage& image, int column, int row);
    glm::vec3 sampleBilinear(QImage& image, glm::vec2 uv,
                            float repeatU, float repeatV);
    glm::vec3 sampleLevel(Texture& texture, int level, glm::vec2 uv,
                         float repeatU, float repeatV);
    glm::vec3 sampleMipmaps(Texture& texture, float level, glm::vec2 uv,
                           float repeatU, float repeatV);
};
