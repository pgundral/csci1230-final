#pragma once
#include <string>

class LSystem {
public:
    struct Config {
        int iterations = 4;
        int sides = 8;
        int seed = 17;
        float trunkLength = 1.4f;
        float trunkRadius = 0.18f;
        float lengthScale = 0.76f;
        float radiusScale = 0.60f;
        float branchAngle = 52.f;   // degrees
        float divergence = 132.f;   // degrees
        float jitter = 9.f;         // maximum angle offset, degrees
        bool leaves = true;
    };

    explicit LSystem(const Config& config) : m_config(config) {}
    void writeTree(const std::string& barkPath, const std::string& leafPath) const;

private:
    Config m_config;
};
