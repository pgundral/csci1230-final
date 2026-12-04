#include "texturemapper.h"
#include "mesh.h"
#include "imagefilter.h"
#include "utils/mippalette.h"
#include <QString>
#include <QColor>
#include <cmath>
#include <iostream>
#include <algorithm>
#include <glm/gtc/constants.hpp>

static float effectiveRepeat(float repeat) {
    if (!std::isfinite(repeat) || repeat <= 0.f) return 1.f;
    return repeat;
}

int TextureMapper::findTexture(std::string filename) {
    for (int i = 0; i < (int)m_textures.size(); ++i) {
        if (m_textures[i].filename == filename) return i;
    }
    return -1;
}

// load in textures once
void TextureMapper::loadTextures(std::vector<PreparedShape>& shapes,
                                 TextureFilterType filterType, bool enableMipMapping,
                                 bool debugColors) {
    m_textures.clear();
    m_filterType = filterType;
    m_enableMipMapping = enableMipMapping;
    m_debugColors = debugColors;

    for (PreparedShape& shape : shapes) {
        SceneFileMap& map = shape.primitive.material.textureMap;
        if (!map.isUsed) continue;
        if (findTexture(map.filename) != -1) continue;

        Texture texture;
        texture.filename = map.filename;
        if (!texture.image.load(QString::fromStdString(map.filename))) {
            std::cerr << "Could not load texture: " << map.filename << std::endl;
        } else {
            generateMipmaps(texture);
        }
        m_textures.push_back(texture);
    }
}

void TextureMapper::generateMipmaps(Texture& texture) {
    texture.mipmaps.push_back(texture.image);
    if (!m_enableMipMapping) return;

    ImageFilter filter;
    int width = texture.image.width();
    int height = texture.image.height();
    while (width > 1 || height > 1) {
        width = std::max(1, width / 2);
        height = std::max(1, height / 2);
        texture.mipmaps.push_back(filter.resize(texture.image, width, height));
    }
}

float TextureMapper::longitudeU(glm::vec3 position) {
    // if we are at a pole, then the U longitude coord is just 0.5
    if (position.x * position.x + position.z * position.z < 1e-12f) {
        return 0.5f;
    }
    // otherwise calculate long
    float theta = std::atan2(position.z, position.x);
    float twoPi = glm::two_pi<float>();
    if (theta < 0.f) return -theta / twoPi;
    return 1.f - theta / twoPi;
}

glm::vec2 TextureMapper::getUV(Intersection& hit) {
    // for this given ray intersection ...
    glm::vec3 p = hit.pos;

    // use the closed form UV mapping for each primitive type
    switch (hit.object->primitive.type) {
    // for a cube this is 
    case PrimitiveType::PRIMITIVE_CUBE:
        if (hit.cubeFace.axis == 0) {
            if (hit.cubeFace.face > 0.f) return {0.5f - p.z, p.y + 0.5f};
            return {p.z + 0.5f, p.y + 0.5f};
        }
        if (hit.cubeFace.axis == 1) {
            if (hit.cubeFace.face > 0.f) return {p.x + 0.5f, 0.5f - p.z};
            return {p.x + 0.5f, p.z + 0.5f};
        }
        // axis 2 case
        if (hit.cubeFace.face > 0.f) return {p.x + 0.5f, p.y + 0.5f};
        return {0.5f - p.x, p.y + 0.5f};

    // for sphere this is immediately defined for the whole shape
    case PrimitiveType::PRIMITIVE_SPHERE: {
        float latitude = std::asin(glm::clamp(2.f * p.y, -1.f, 1.f));
        return {longitudeU(p), latitude / glm::pi<float>() + 0.5f};
    }

    // for a cylinder, handle the two cap cases
    case PrimitiveType::PRIMITIVE_CYLINDER:
        if (hit.capFace > 0.f) return {p.x + 0.5f, 0.5f - p.z};
        if (hit.capFace < 0.f) return {p.x + 0.5f, p.z + 0.5f};
        return {longitudeU(p), p.y + 0.5f};

    // for the cone handle the cap case
    case PrimitiveType::PRIMITIVE_CONE:
        if (hit.capFace < 0.f) return {p.x + 0.5f, p.z + 0.5f};
        return {longitudeU(p), p.y + 0.5f};

    case PrimitiveType::PRIMITIVE_MESH: {
        if (hit.triangle->hasUVs()) {
            glm::vec2 uv(0.f);
            for (int i = 0; i < 3; ++i) {
                uv += hit.barycentric[i] * hit.object->mesh->texcoords[hit.triangle->texcoords[i]];
            }
            return uv;
        }
        break;
    }
    }
    return glm::vec2(0.f);
}

// helper to get index for a repeated texture
int TextureMapper::repeatedIndex(float coordinate, float repeat, int size) {
    repeat = effectiveRepeat(repeat);

    double scaled = (double)coordinate * repeat * size;
    double index = std::floor(scaled);

    if (coordinate == 1.f && scaled == std::floor(scaled) && index > 0) {
        index -= 1;
    }
    return wrapIndex(static_cast<int>(std::fmod(index, size)), size);
}

int TextureMapper::wrapIndex(int index, int size) {
    return ((index % size) + size) % size;
}

glm::vec3 TextureMapper::texelColor(QImage& image, int column, int row) {
    QColor pixel = image.pixelColor(wrapIndex(column, image.width()),
                                    wrapIndex(row, image.height()));
    return glm::vec3(pixel.red(), pixel.green(), pixel.blue()) / 255.f;
}

glm::vec3 TextureMapper::sampleBilinear(QImage& image, glm::vec2 uv,
                                       float repeatU, float repeatV) {
    double u = (double)uv.x * effectiveRepeat(repeatU);
    double v = (1.0 - uv.y) * effectiveRepeat(repeatV);
    float x = (u - std::floor(u)) * image.width() - 0.5;
    float y = (v - std::floor(v)) * image.height() - 0.5;
    int x0 = (int)std::floor(x);
    int y0 = (int)std::floor(y);
    float tx = x - x0;
    float ty = y - y0;

    glm::vec3 top = (1.f - tx) * texelColor(image, x0, y0)
                  + tx * texelColor(image, x0 + 1, y0);
    glm::vec3 bottom = (1.f - tx) * texelColor(image, x0, y0 + 1)
                     + tx * texelColor(image, x0 + 1, y0 + 1);
    return (1.f - ty) * top + ty * bottom;
}

// sample the texture for our color...
glm::vec3 TextureMapper::sampleTexture(QImage& image, glm::vec2 uv,
                                      float repeatU, float repeatV) {
    int column = repeatedIndex(uv.x, repeatU, image.width());
    // flip since UV starts at bottom left
    int row = repeatedIndex(1.f - uv.y, repeatV, image.height());
    QColor pixel = image.pixelColor(column, row);
    return glm::vec3(pixel.red(), pixel.green(), pixel.blue()) / 255.f;
}

// all together, calculate the final diffuse color for a given intersection
glm::vec3 TextureMapper::diffuseColor(Intersection& hit, glm::vec2 uv,
                                     SceneGlobalData& global,
                                     bool textureEnabled, float level) {
    // get material to define constants
    SceneMaterial& material = hit.object->primitive.material;
    glm::vec3 base = global.kd * glm::vec3(material.cDiffuse);
    if (!textureEnabled || !material.textureMap.isUsed) return base;
    if (hit.triangle && !hit.triangle->hasUVs()) return base;

    // if we are using textures, get the texture from the filename
    SceneFileMap& map = material.textureMap;
    int index = findTexture(map.filename);
    if (index < 0 || m_textures[index].image.isNull()) return base;

    // then, sample the texture based on our UV, the image, and if we are tiling
    if (!hit.triangle && m_filterType == TextureFilterType::Nearest)
        uv = glm::clamp(uv, glm::vec2(0.f), glm::vec2(1.f));
    glm::vec3 texture = sampleMipmaps(m_textures[index], level, uv,
                                     map.repeatU, map.repeatV);
    float blend = glm::clamp(material.blend, 0.f, 1.f);
    // blend the base color and texture (right now blend is always 1 so we don't do this)
    return (1.f - blend) * base + blend * texture;
}

glm::vec3 TextureMapper::sampleLevel(Texture& texture, int level, glm::vec2 uv,
                                    float repeatU, float repeatV) {
    if (m_enableMipMapping && m_debugColors) {
        int index = std::min(level, (int)mipPalette.size() - 1);
        QColor color = mipPalette[index];
        return glm::vec3(color.red(), color.green(), color.blue()) / 255.f;
    }
    QImage& image = texture.mipmaps[level];
    if (m_filterType == TextureFilterType::Nearest) {
        return sampleTexture(image, uv, repeatU, repeatV);
    }
    return sampleBilinear(image, uv, repeatU, repeatV);
}

glm::vec3 TextureMapper::sampleMipmaps(Texture& texture, float level, glm::vec2 uv,
                                      float repeatU, float repeatV) {
    int last = (int)texture.mipmaps.size() - 1;
    if (!std::isfinite(level)) level = (float)last;
    if (!m_enableMipMapping) level = 0.f;
    level = glm::clamp(level, 0.f, (float)last);
    if (m_filterType != TextureFilterType::Trilinear) {
        return sampleLevel(texture, (int)std::ceil(level), uv, repeatU, repeatV);
    }

    int low = (int)std::floor(level);
    int high = std::min(low + 1, last);
    float weight = level - low;
    glm::vec3 first = sampleLevel(texture, low, uv, repeatU, repeatV);
    glm::vec3 second = sampleLevel(texture, high, uv, repeatU, repeatV);
    return (1.f - weight) * first + weight * second;
}

bool TextureMapper::uvDerivatives(Intersection& hit, glm::vec3& du, glm::vec3& dv) {
    du = glm::vec3(0.f);
    dv = glm::vec3(0.f);
    PrimitiveType type = hit.object->primitive.type;
    if (type == PrimitiveType::PRIMITIVE_MESH) {
        const MeshTriangle& triangle = *hit.triangle;
        if (!triangle.hasUVs()) return false;
        const Mesh& mesh = *hit.object->mesh;
        glm::dvec3 a = mesh.positions[triangle.positions.x];
        glm::dvec3 e1 = glm::dvec3(mesh.positions[triangle.positions.y]) - a;
        glm::dvec3 e2 = glm::dvec3(mesh.positions[triangle.positions.z]) - a;
        glm::dvec3 normal = glm::cross(e1, e2);
        // Gradients of the barycentric weights at the second and third corners.
        double areaSquared = glm::dot(normal, normal);
        glm::dvec3 gradB = glm::cross(e2, normal) / areaSquared;
        glm::dvec3 gradC = glm::cross(normal, e1) / areaSquared;
        glm::dvec2 uvA = mesh.texcoords[triangle.texcoords.x];
        glm::dvec2 uvAB = glm::dvec2(mesh.texcoords[triangle.texcoords.y]) - uvA;
        glm::dvec2 uvAC = glm::dvec2(mesh.texcoords[triangle.texcoords.z]) - uvA;
        du = uvAB.x * gradB + uvAC.x * gradC;
        dv = uvAB.y * gradB + uvAC.y * gradC;
        return true;
    }
    if (type == PrimitiveType::PRIMITIVE_CUBE) {
        float sign = hit.cubeFace.face > 0.f ? 1.f : -1.f;
        if (hit.cubeFace.axis == 0) {
            du.z = -sign;
            dv.y = 1.f;
        } else if (hit.cubeFace.axis == 1) {
            du.x = 1.f;
            dv.z = -sign;
        } else {
            du.x = sign;
            dv.y = 1.f;
        }
        return true;
    }

    if (type == PrimitiveType::PRIMITIVE_CYLINDER
        || type == PrimitiveType::PRIMITIVE_CONE) {
        if (hit.capFace != 0.f) {
            du.x = 1.f;
            dv.z = hit.capFace > 0.f ? -1.f : 1.f;
            return true;
        }
        dv.y = 1.f;
    } else if (type == PrimitiveType::PRIMITIVE_SPHERE) {
        float latitude = 0.25f - hit.pos.y * hit.pos.y;
        if (latitude <= 1e-12f) return false;
        dv.y = 1.f / (glm::pi<float>() * std::sqrt(latitude));
    } else {
        return false;
    }

    float radiusSquared = hit.pos.x * hit.pos.x + hit.pos.z * hit.pos.z;
    if (radiusSquared <= 1e-12f) return false;
    float denominator = glm::two_pi<float>() * radiusSquared;
    du = glm::vec3(hit.pos.z / denominator, 0.f, -hit.pos.x / denominator);
    return true;
}

float TextureMapper::mipLevel(Intersection& objectHit, PixelFootprint& footprint) {
    SceneFileMap& map = objectHit.object->primitive.material.textureMap;
    if (!m_enableMipMapping || !map.isUsed) return 0.f;
    int index = findTexture(map.filename);
    if (index < 0 || m_textures[index].image.isNull()) return 0.f;

    Texture& texture = m_textures[index];
    float last = (float)texture.mipmaps.size() - 1.f;
    glm::vec3 du, dv;
    if (!footprint.valid || !uvDerivatives(objectHit, du, dv)) return last;

    glm::mat4 inverse = objectHit.object->worldToObject;
    glm::vec3 objectDx = glm::vec3(inverse * glm::vec4(footprint.worldDx, 0.f));
    glm::vec3 objectDy = glm::vec3(inverse * glm::vec4(footprint.worldDy, 0.f));
    glm::vec2 uvDx(glm::dot(du, objectDx), glm::dot(dv, objectDx));
    glm::vec2 uvDy(glm::dot(du, objectDy), glm::dot(dv, objectDy));
    glm::vec2 scale(texture.image.width() * effectiveRepeat(map.repeatU),
                   -texture.image.height() * effectiveRepeat(map.repeatV));
    float width = glm::length(uvDx * scale);
    float height = glm::length(uvDy * scale);
    if (!std::isfinite(width) || !std::isfinite(height)) return last;
    float coverage = std::max(width, height);
    float level = std::log2(std::max(1.f, coverage));
    return glm::clamp(level, 0.f, last);
}
