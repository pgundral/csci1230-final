#pragma once

#include <glm/glm.hpp>
#include <string>
#include <vector>

class EnvironmentMap {
public:
    explicit EnvironmentMap(const std::string& directory);
    glm::vec3 sample(glm::vec3 direction) const;

private:
    int m_width;
    int m_height;
    std::vector<glm::vec3> m_pixels;
};
