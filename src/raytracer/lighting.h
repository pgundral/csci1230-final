#pragma once
#include "utils/scenedata.h"
#include <limits>

// struct for lighting calculations
struct LightSample {
    // defines if we count this lighting, and other values we need like dir/dis/col
    bool contributes = false;
    glm::vec3 direction = glm::vec3(0.f); // point toward light
    glm::vec3 color = glm::vec3(0.f);     // includes attenuation/falloff
    float distance = std::numeric_limits<float>::infinity();
};

// lighting class!
class Lighting {
public:
    // generates a light sample object from a given light
    LightSample sampleLight(SceneLightData& light, glm::vec3 position);
    // applies phong lighting model
    glm::vec3 phong(LightSample& light, glm::vec3 normal,
                    glm::vec3 toViewer, SceneMaterial& material,
                    SceneGlobalData& global, glm::vec3 diffuseColor);
    // helper to calculate reflected vector
    glm::vec3 reflectDirection(glm::vec3 direction, glm::vec3 normal);

private:
    // helpers for attenuation and falloff
    float attenuation(glm::vec3 coefficients, float distance);
    float spotFalloff(SceneLightData& light, glm::vec3 toLight);
};
