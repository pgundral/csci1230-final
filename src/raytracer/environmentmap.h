#pragma once

#include <glm/glm.hpp>
#include <string>
#include <vector>

class EnvironmentMap {
public:
    explicit EnvironmentMap(const std::string& directory);
    glm::vec3 sample(glm::vec3 direction, bool diffuse = false) const;

    // Importance-sample the energy in bright texels for diffuse illumination.
    bool hasBrightTexels() const { return !m_bright.empty(); }
    glm::vec3 sampleBright(float u, glm::vec3& direction) const;

private:
    struct BrightTexel {
        size_t index;
        double cumulativeWeight;
    };
    void prepareDiffuse();
    float diffuseFraction(glm::vec3 color) const;
    float m_cutoff = 0.f;
    std::vector<BrightTexel> m_bright;
    int m_width;
    int m_height;
    std::vector<glm::vec3> m_pixels;
};
