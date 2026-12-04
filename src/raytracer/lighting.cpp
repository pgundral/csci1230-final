#include "lighting.h"
#include <algorithm>
#include <cmath>

// calculate f_att
float Lighting::attenuation(glm::vec3 coefficients, float distance) {
    float denominator = coefficients.x
                      + coefficients.y * distance
                      + coefficients.z * distance * distance;

    if (denominator <= 0.f) return 1.f;
    return std::min(1.f, 1.f / denominator);
}

// falloff for spot light prenumbra
float Lighting::spotFalloff(SceneLightData& light, glm::vec3 toLight) {
    glm::vec3 axis = glm::vec3(light.dir);
    if (glm::length(axis) == 0.f) return 0.f;
    axis = glm::normalize(axis);

    // The spot axis points outward; toLight points back toward the source.
    float cosine = glm::clamp(glm::dot(axis, -toLight), -1.f, 1.f);
    float theta = std::acos(cosine);
    float outer = light.angle;
    float inner = outer - light.penumbra;

    if (light.penumbra <= 0.f) {
        if (theta <= outer) return 1.f;
        return 0.f;
    }
    if (theta <= inner) return 1.f;
    if (theta >= outer) return 0.f;

    // cubic transition to darkness at prenumbra
    float x = (theta - inner) / (outer - inner);
    float falloff = -2.f * x * x * x + 3.f * x * x;
    return 1.f - falloff;
}

LightSample Lighting::sampleLight(SceneLightData& light, glm::vec3 position) {
    LightSample result;

    // for a directional light we:
    // don't define a distance
    // calculate a normalized direction and single color
    if (light.type == LightType::LIGHT_DIRECTIONAL) {
        glm::vec3 direction = glm::vec3(light.dir);
        if (glm::length(direction) == 0.f) return result;

        result.direction = -glm::normalize(direction);
        result.color = glm::vec3(light.color);
        result.contributes = true;

        return result;
    }

    // otherwise, we get the direction to light and distance
    glm::vec3 toLight = glm::vec3(light.pos) - position;
    result.distance = glm::length(toLight);
    if (result.distance == 0.f) return result;
    result.direction = toLight / result.distance;

    // f_att is assigned to weight
    float weight = attenuation(light.function, result.distance);
    // if a spotlight we also factor in the falloff
    if (light.type == LightType::LIGHT_SPOT) {
        weight *= spotFalloff(light, result.direction);
    }

    // the final color is based on the intensity (weight) and diffuse color
    result.color = weight * glm::vec3(light.color);
    // if the intensity is 0 or less (dark) then we skip the light
    result.contributes = weight > 0.f;
    return result;
}

// Used with -L for local highlights, and ray.direction for mirror rays.
glm::vec3 Lighting::reflectDirection(glm::vec3 direction, glm::vec3 normal) {
    return direction - 2.f * glm::dot(direction, normal) * normal;
}

glm::vec3 Lighting::phong(LightSample& light, glm::vec3 normal,
                          glm::vec3 toViewer, SceneMaterial& material,
                          SceneGlobalData& global, glm::vec3 diffuseColor) {
    // start with N dot L which we reuse
    float normalDotLight = glm::dot(normal, light.direction);
    // if the dot product is negative then skip
    if (normalDotLight <= 0.f) return glm::vec3(0.f);

    glm::vec3 diffuse = diffuseColor * normalDotLight;

    glm::vec3 reflectedLight = reflectDirection(-light.direction, normal);
    reflectedLight = glm::normalize(reflectedLight);
    float reflectDotViewer = std::max(0.f, glm::dot(reflectedLight, toViewer));

    float specularAmount = 1.f;
    if (material.shininess > 0.f) {
        specularAmount = std::pow(reflectDotViewer, material.shininess);
    }

    glm::vec3 specular = global.ks * glm::vec3(material.cSpecular)
                       * specularAmount;
    return light.color * (diffuse + specular);
}
