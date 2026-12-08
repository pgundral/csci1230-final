#pragma once

#include <glm/glm.hpp>
#include <optional>
#include <random>
#include "environmentmap.h"
#include "ray.h"
#include "bvh.h"
#include "lighting.h"
#include "texturemapper.h"
#include "utils/ini_utils.h"
#include "utils/rgba.h"
#include "utils/scenedata.h"

#define RAY_TRACE_MAX_DEPTH 4
#define RAY_TRACE_DEFAULT_SPP 64

// A forward declaration for the RaytraceScene class

class RayTraceScene;

// A class representing a ray-tracer

class RayTracer
{
public:
    struct Config {
        bool enableShadow        = false;
        bool enableReflection    = false;
        bool enableRefraction    = false;
        bool enableTextureMap    = false;
        TextureFilterType textureFilterType = TextureFilterType::Nearest;
        bool enableParallelism   = false;
        bool enableSuperSample   = false;
        bool enableAcceleration  = false;
        bool enableDepthOfField  = false;
        int maxRecursiveDepth    = RAY_TRACE_MAX_DEPTH;
        int samplesPerPixel      = RAY_TRACE_DEFAULT_SPP;
        SuperSamplerPattern superSamplerPattern = SuperSamplerPattern::Grid;
        bool onlyRenderNormals   = false;
        bool enableMipMapping    = false;
        bool mipDebugColors      = false;
        std::string environmentDirectory;
        int environmentSamples = 16;
        float exposure = 0.f;
    };

public:
    RayTracer(Config config);
    void prepareScene(const RayTraceScene &scene);

    // Renders the scene synchronously.
    // The ray-tracer will render the scene and fill imageData in-place.
    // @param imageData The pointer to the imageData to be filled.
    // @param scene The scene to be rendered.
    void render(RGBA *imageData, const RayTraceScene &scene);

private:
    const Config m_config;
    std::vector<PreparedShape> m_shapes;
    BVH m_shapeBVH;

    // ADDED: member variables for lighting 
    SceneGlobalData m_globalData;
    std::vector<SceneLightData> m_lights;
    Lighting m_lighting;
    TextureMapper m_textures;
    std::optional<EnvironmentMap> m_environment;
    float m_rayOffset = 0.0001f;
    glm::vec3 m_cameraRight;
    glm::vec3 m_cameraUp;
    float m_sampleWidth;
    float m_sampleHeight;

    // helpers to check if an intersection is in shadow for a light so we can ignore it
    bool isInShadow(Intersection& hit, LightSample& light);

    // checks if we need to shade the intersection
    glm::vec3 shadeHit(Intersection& hit, Ray& ray, glm::vec2 uv, float level,
                       std::mt19937& lightRng);
    // helpers that pull out the intersection logic so the final render fx is cleaner
    Intersection findHit(Ray& ray, HitQuery query, float maxT);
    glm::vec3 traceRay(Ray ray, int depth, PixelFootprint footprint, std::mt19937& lightRng);
    PixelFootprint eyeFootprint(Intersection& hit, Ray& ray);
};

