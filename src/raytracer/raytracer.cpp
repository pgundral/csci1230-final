#include "raytracer.h"
#include "mesh.h"
#include "tracestats.h"
#include "raytracescene.h"
#include "utils/scenedata.h"

#include <glm/gtc/constants.hpp>
#include <cmath>
#include <limits>
#include <algorithm>
#include <random>
#include <chrono>
#include <iostream>
#include <filesystem>
#include <unordered_map>
// quick helper for RGBA conversion
static RGBA toRGBA(glm::vec3 color){
    // clamp to [0,1]
    color = glm::clamp(color, glm::vec3(0.0f), glm::vec3(1.0f));

    return RGBA{
        (std::uint8_t)(std::round(color.r * 255.0f)),
        (std::uint8_t)(std::round(color.g * 255.0f)),
        (std::uint8_t)(std::round(color.b * 255.0f)),
        255
    };
}

// Apply exposure and Reinhard tone mapping before encoding linear RGB as sRGB.
static glm::vec3 toDisplayColor(glm::vec3 color, double exposureScale) {
    for (int c = 0; c < 3; ++c) {
        double linear = std::max(0.f, color[c]) * exposureScale;
        float mapped = float(linear / (1.0 + linear));
        color[c] = mapped <= 0.0031308f ? 12.92f * mapped
                 : 1.055f * std::pow(mapped, 1.f / 2.4f) - 0.055f;
    }
    return color;
}

RayTracer::RayTracer(Config config) :
    m_config(config)
{}

Intersection RayTracer::findHit(Ray& ray, HitQuery query, float maxT) {
    Intersection best{CoordinateSpace::OBJECT_SPACE, std::numeric_limits<float>::infinity()};
    size_t bestIndex = m_shapes.size();
    double limit = maxT;
    auto visitShape = [&](size_t index) {
        PreparedShape& shape = m_shapes[index];
        Ray objRay = ray.toObjSpace(shape);
        Intersection hit = objRay.intersect(shape, query, limit);
        if (!hit.object) return false;
        if (query == HitQuery::Any) {
            best = hit;
            return true;
        }
        if (hit.t < best.t || (hit.t == best.t && index < bestIndex)) {
            best = hit;
            bestIndex = index;
            // Shape hits store floats. Keep candidates whose exact t rounds to the same float.
            limit = std::nextafter(hit.t, std::numeric_limits<float>::infinity());
        }
        return false;
    };

    if (m_config.enableAcceleration) {
        m_shapeBVH.visit(ray, limit, visitShape);
    } else {
        for (size_t i = 0; i < m_shapes.size(); ++i)
            if (visitShape(i)) break;
    }
    return best;
}

static glm::vec3 sampleHemisphere(glm::vec3 n, float u, float v) {
    glm::vec3 axis(0.f, 1.f, 0.f);
    if (std::abs(n.y) > 0.9f) axis = glm::vec3(1.f, 0.f, 0.f);
    glm::vec3 tangent = glm::normalize(glm::cross(axis, n));
    glm::vec3 bitangent = glm::cross(n, tangent);
    float r = std::sqrt(u);
    float phi = glm::two_pi<float>() * v;
    return tangent * (r * std::cos(phi)) + bitangent * (r * std::sin(phi))
         + n * std::sqrt(1.f - u);
}

glm::vec3 RayTracer::shadeHit(Intersection& hit, Ray& ray, glm::vec2 uv, float level,
                              std::mt19937& lightRng) {
    SceneMaterial& material = hit.object->primitive.material;
    glm::vec3 toViewer = -glm::normalize(glm::vec3(ray.direction));
    glm::vec3 diffuse = m_textures.diffuseColor(
        hit, uv, m_globalData, m_config.enableTextureMap, level);

    if (m_environment && hit.object->primitive.useEnvironmentTexture
                      && hit.cubeFace.axis == 1 && hit.cubeFace.face > 0.f) {
        const glm::vec3 capturePoint(0.f, 1.6f, 0.f);
        glm::vec3 ground = glm::max(m_environment->sample(hit.pos - capturePoint),
                                    glm::vec3(0.f));
        glm::vec3 albedo = ground / (glm::vec3(1.f) + ground);
        diffuse = m_globalData.kd * albedo;
    }

    glm::vec3 color = m_globalData.ka * glm::vec3(material.cAmbient);
    if (m_environment) {
        std::uniform_real_distribution<float> unit(0.f, 1.f);
        glm::vec3 sum(0.f);
        for (int i = 0; i < m_config.environmentSamples; ++i) {
            float u = unit(lightRng);
            float v = unit(lightRng);
            LightSample sky;
            sky.direction = sampleHemisphere(hit.normal.coords, u, v);
            // Occluded directions contribute zero to the hemisphere average.
            if (m_config.enableShadow && isInShadow(hit, sky)) continue;
            sum += m_environment->sample(sky.direction, true);
        }
        glm::vec3 illumination = sum / float(m_config.environmentSamples);
        if (m_environment->hasBrightTexels()) {
            // Stratify the bright part separately so small suns contribute consistently.
            int count = std::min(4, m_config.environmentSamples);
            for (int i = 0; i < count; ++i) {
                LightSample sky;
                glm::vec3 radiance = m_environment->sampleBright((i + unit(lightRng)) / count,
                                                                 sky.direction);
                float cosine = glm::dot(hit.normal.coords, sky.direction);
                if (cosine <= 0.f || (m_config.enableShadow && isInShadow(hit, sky))) continue;
                illumination += radiance * (cosine / count);
            }
        }
        color = diffuse * illumination;
    }

    for (SceneLightData& source : m_lights) {
        LightSample light = m_lighting.sampleLight(source, hit.pos);
        if (!light.contributes) continue;
        if (glm::dot(hit.normal.coords, light.direction) <= 0.f) continue;
        if (m_config.enableShadow && isInShadow(hit, light)) continue;

        color += m_lighting.phong(light, hit.normal.coords, toViewer,
                                   material, m_globalData, diffuse);
    }
    return color;
}

bool RayTracer::isInShadow(Intersection& hit, LightSample& light) {
    
    // if the light is really close to the intersection, we can skip it
    float remainingDistance = light.distance - m_rayOffset;
    if (remainingDistance <= 0.f) return false;

    // otherwise...
    glm::vec3 start = hit.pos + m_rayOffset * light.direction;
    // create a ray to check for shadow
    Ray shadowRay(start, light.direction, CoordinateSpace::WORLD_SPACE);
    countTrace(stats.shadow);
    return findHit(shadowRay, HitQuery::Any, remainingDistance).object != nullptr;
}

// moved all of the ray tracing to here and added depth support
glm::vec3 RayTracer::traceRay(Ray ray, int depth, PixelFootprint footprint, std::mt19937& lightRng) {
    // for our ray, find best Intersection
    countTrace(depth == 0 ? stats.primary : stats.reflected);
    Intersection best = findHit(ray, HitQuery::Closest, std::numeric_limits<float>::infinity());
    if (!best.object) {
        if (m_environment && !m_config.onlyRenderNormals)
            return m_environment->sample(glm::vec3(ray.direction));
        return glm::vec3(0.f);
    }
    Intersection objectHit = best;

    // the POS is still in object space. 
    // get the UV coordinates if we are texturing
    glm::vec2 uv(0.f);
    if (m_config.enableTextureMap && !m_config.onlyRenderNormals
        && best.object->primitive.material.textureMap.isUsed) {
        uv = m_textures.getUV(best);
    }

    // NOW we transform everything into world space
    best.generateNormal();
    best.normalToWorld();
    best.normal.coords = glm::normalize(best.normal.coords);
    best.positionToWorld(ray);

    // (from proj 1, if we are not using lighting, default to the normal color)
    if (m_config.onlyRenderNormals) {
        return (best.normal.coords + glm::vec3(1.f)) / 2.f;
    }

    // make sure the normal is facing camera
    glm::vec3 toViewer = -glm::normalize(glm::vec3(ray.direction));
    if (glm::dot(best.normal.coords, toViewer) < 0.f) {
        best.normal.coords = -best.normal.coords;
    }

    float level = 0.f;
    if (m_config.enableTextureMap && m_config.enableMipMapping) {
        if (depth == 0) footprint = eyeFootprint(best, ray);
        level = m_textures.mipLevel(objectHit, footprint);
    }

    // now implement lighting
    glm::vec3 color = shadeHit(best, ray, uv, level, lightRng);
    SceneMaterial& material = best.object->primitive.material;
    glm::vec3 reflectionWeight = m_globalData.ks * glm::vec3(material.cReflective);
    bool reflective = reflectionWeight.r > 0.f
                   || reflectionWeight.g > 0.f
                   || reflectionWeight.b > 0.f;

    if (m_config.enableReflection && reflective
        && depth < m_config.maxRecursiveDepth) {
        glm::vec3 direction = glm::normalize(glm::vec3(ray.direction));
        glm::vec3 reflected = m_lighting.reflectDirection(direction,
                                                         best.normal.coords);
        reflected = glm::normalize(reflected);

        glm::vec3 start = best.pos + m_rayOffset * reflected;
        Ray reflectedRay(start, reflected, CoordinateSpace::WORLD_SPACE);
        color += reflectionWeight * traceRay(reflectedRay, depth + 1, footprint, lightRng);
    }
    return color;
}

PixelFootprint RayTracer::eyeFootprint(Intersection& hit, Ray& ray) {
    PixelFootprint footprint;
    glm::vec3 direction = glm::vec3(ray.direction);
    glm::vec3 normal = hit.normal.coords;
    if (hit.triangle) {
        // The pixel footprint lies in the actual triangle plane, even with smooth shading.
        normal = glm::normalize(hit.object->normalToWorld * hit.triangle->faceNormal);
    }
    float denominator = glm::dot(normal, direction);
    if (std::abs(denominator) <= 1e-6f * glm::length(direction)) return footprint;

    glm::vec3 dpdx = hit.t * (m_cameraRight
        - direction * glm::dot(normal, m_cameraRight) / denominator);
    glm::vec3 dpdy = hit.t * (m_cameraUp
        - direction * glm::dot(normal, m_cameraUp) / denominator);
    footprint.worldDx = dpdx * m_sampleWidth;
    footprint.worldDy = dpdy * m_sampleHeight;
    for (int axis = 0; axis < 3; ++axis) {
        if (!std::isfinite(footprint.worldDx[axis])
            || !std::isfinite(footprint.worldDy[axis])) return footprint;
    }
    footprint.valid = true;
    return footprint;
}

void RayTracer::prepareScene(const RayTraceScene &scene) {
    m_environment.reset();
    if (!m_config.environmentDirectory.empty())
        m_environment.emplace(m_config.environmentDirectory);

    using Clock = std::chrono::steady_clock;
    std::chrono::duration<double, std::milli> loadTime{}, buildTime{};
    auto shapes = scene.getShapes();
    std::unordered_map<std::string, std::shared_ptr<const Mesh>> meshes;
    for (PreparedShape& shape : shapes) {
        if (shape.primitive.type != PrimitiveType::PRIMITIVE_MESH) continue;
        auto path = std::filesystem::path(shape.primitive.meshfile).lexically_normal();
        auto& mesh = meshes[path.string()];
        if (!mesh) {
            auto start = Clock::now();
            auto loaded = std::make_shared<Mesh>(path.string());
            auto loadEnd = Clock::now();
            loadTime += loadEnd - start;
            if (m_config.enableAcceleration) {
                loaded->buildBVH();
                buildTime += Clock::now() - loadEnd;
            }
            mesh = std::move(loaded);
        }
        shape.mesh = mesh;
    }
    BVH shapeBVH;
    if (m_config.enableAcceleration) {
        auto start = Clock::now();
        const Bounds unitBox{glm::dvec3(-0.5), glm::dvec3(0.5)};
        std::vector<Bounds> bounds;
        bounds.reserve(shapes.size());
        for (const PreparedShape& shape : shapes) {
            const Bounds& local = shape.mesh ? shape.mesh->triangleBVH.bounds() : unitBox;
            bounds.push_back(local.toWorld(shape.objectToWorld));
        }
        shapeBVH.build(bounds);
        buildTime += Clock::now() - start;
    }
    std::cout << "Shapes: " << shapes.size() << ", unique meshes: " << meshes.size()
              << ", OBJ load: " << loadTime.count() << " ms, BVH build: " << buildTime.count() << " ms\n";
    m_shapeBVH = std::move(shapeBVH);
    m_shapes = std::move(shapes);
    m_globalData = scene.getGlobalData();
    m_lights = scene.getLights();

    if (m_config.enableTextureMap && !m_config.onlyRenderNormals) {
        m_textures.loadTextures(m_shapes, m_config.textureFilterType,
                                m_config.enableMipMapping, m_config.mipDebugColors);
    }
}

// original ray tracing loop
void RayTracer::render(RGBA *imageData, const RayTraceScene &scene) {
    auto renderStart = std::chrono::steady_clock::now();
    stats = {};
    Camera camera = scene.getCamera();
    auto U = camera.viewWidth;
    auto V = camera.viewHeight;
    auto eye = glm::vec3(0);

    int sampleCount = 1;
    int side = 1;
    if (m_config.enableSuperSample) {
        sampleCount = std::max(1, m_config.samplesPerPixel);
        if (m_config.superSamplerPattern != SuperSamplerPattern::Random) {
            side = (int)std::ceil(std::sqrt((double)sampleCount));
            sampleCount = side * side;
        }
    }

    std::mt19937 generator(1234);
    std::mt19937 lightRng(5678);
    std::uniform_real_distribution<float> random01(0.f, 1.f);
    glm::mat4 cameraToWorld = camera.getCameraToWorld();
    m_cameraRight = glm::vec3(cameraToWorld * glm::vec4(1.f, 0.f, 0.f, 0.f));
    m_cameraUp = glm::vec3(cameraToWorld * glm::vec4(0.f, 1.f, 0.f, 0.f));
    float samplesAlongAxis = std::sqrt((float)sampleCount);
    m_sampleWidth = U / (scene.width() * samplesAlongAxis);
    m_sampleHeight = V / (scene.height() * samplesAlongAxis);

    bool hdrOutput = m_environment && !m_config.onlyRenderNormals && !m_config.mipDebugColors;
    // Beyond this range all positive float radiances round to white or black in the PNG.
    double exposureScale = std::exp2(double(std::clamp(m_config.exposure, -256.f, 256.f)));

    for (int j = 0; j < scene.height(); ++j) {
        for (int i = 0; i < scene.width(); ++i) {
            glm::vec3 color(0.f);
            for (int sample = 0; sample < sampleCount; ++sample) {
                glm::vec2 offset(0.5f);
                if (m_config.enableSuperSample) {
                    int column = sample % side;
                    int row = sample / side;
                    switch (m_config.superSamplerPattern) {
                    case SuperSamplerPattern::Grid:
                        offset = glm::vec2(column + 0.5f, row + 0.5f) / (float)side;
                        break;
                    case SuperSamplerPattern::Random:
                        offset.x = random01(generator);
                        offset.y = random01(generator);
                        break;
                    case SuperSamplerPattern::Stratified:
                        offset.x = (column + random01(generator)) / side;
                        offset.y = (row + random01(generator)) / side;
                        break;
                    }
                }

                double viewX = (i + (double)offset.x) / scene.width() - 0.5;
                // QImage starts at top left, so we invert Y coord
                double viewY = -((j + (double)offset.y) / scene.height() - 0.5);
                auto uvk = glm::vec3(U * viewX, V * viewY, -1);
                Ray camRay = Ray(eye, uvk, CoordinateSpace::CAMERA_SPACE);
                camera.toWorldSpace(camRay);
                color += traceRay(camRay, 0, PixelFootprint{}, lightRng);
            }

            int pixelIndex = j * scene.width() + i;
            color /= float(sampleCount);
            if (hdrOutput) color = toDisplayColor(color, exposureScale);
            imageData[pixelIndex] = toRGBA(color);
        }
    }
    std::chrono::duration<double, std::milli> elapsed = std::chrono::steady_clock::now() - renderStart;
    std::cout << "Render: " << elapsed.count() << " ms\n";
#ifdef RAYTRACE_STATS
    std::cout << "Primary: " << stats.primary << ", shadow: " << stats.shadow
              << ", reflected: " << stats.reflected << ", boxes: " << stats.boxes
              << ", triangles: " << stats.triangles << ", analytics: " << stats.analytics << '\n';
#endif
}
