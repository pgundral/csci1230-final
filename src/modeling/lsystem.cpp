#include "lsystem.h"
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <limits>
#include <numbers>
#include <random>
#include <stdexcept>
#include <vector>

namespace {

struct TreeMesh {
    std::vector<glm::vec3> positions;
    std::vector<glm::ivec3> faces;
};

struct Turtle {
    glm::vec3 pos{0.f};
    glm::mat4 frame{1.f};
    float length;
    float radius;
};

static std::string expand(int iterations) {
    std::string word = "X";
    for (int i = 0; i < iterations; ++i) {
        std::string next;
        for (char symbol : word) {
            if (symbol == 'X') next += "F/[+X]/[+X]/[~X]";
            else next += symbol;
        }
        word.swap(next);
    }
    return word;
}

static void addSegment(TreeMesh& mesh, const Turtle& t, float tipRadius, int sides) {
    glm::vec3 right = glm::vec3(t.frame[0]);
    glm::vec3 up    = glm::vec3(t.frame[1]);
    glm::vec3 front = glm::vec3(t.frame[2]);
    glm::vec3 end = t.pos + t.length * up;
    int base = static_cast<int>(mesh.positions.size());

    for (int i = 0; i < sides; ++i) {
        float a = 2.f * std::numbers::pi_v<float> * i / sides;
        glm::vec3 radial = std::cos(a) * right + std::sin(a) * front;
        mesh.positions.push_back(t.pos + t.radius * radial);
        mesh.positions.push_back(end + tipRadius * radial);
    }

    int bottom = static_cast<int>(mesh.positions.size());
    mesh.positions.push_back(t.pos);
    mesh.positions.push_back(end);
    for (int i = 0; i < sides; ++i) {
        int j = (i + 1) % sides;
        int b = base + 2 * i, c = base + 2 * j;
        // b and c are neighbors on the bottom ring. b+1 and c+1 are above them.
        mesh.faces.emplace_back(b, b + 1, c);
        mesh.faces.emplace_back(c, b + 1, c + 1);
        mesh.faces.emplace_back(bottom, b, c);
        mesh.faces.emplace_back(bottom + 1, c + 1, b + 1);
    }
}

static void addLeaves(TreeMesh& mesh, const Turtle& t) {
    glm::vec3 up = glm::vec3(t.frame[1]);
    for (int pair = 0; pair < 4; ++pair) {
        float a = glm::radians(55.f * pair);
        glm::vec3 side = std::cos(a) * glm::vec3(t.frame[0])
                       + std::sin(a) * glm::vec3(t.frame[2]);
        glm::vec3 across = glm::cross(up, side);
        glm::vec3 root = t.pos + (0.25f + 0.22f * pair) * t.length * up;
        for (int sign : {-1, 1}) {
            glm::vec3 axis = t.length * (0.58f * float(sign) * side + 0.20f * up);
            glm::vec3 mid = root + 0.45f * axis;
            glm::vec3 halfWidth = 0.15f * t.length * float(sign) * across;
            int i = static_cast<int>(mesh.positions.size());
            mesh.positions.push_back(root);
            mesh.positions.push_back(mid - halfWidth);
            mesh.positions.push_back(root + axis);
            mesh.positions.push_back(mid + halfWidth);
            mesh.faces.emplace_back(i, i + 1, i + 2);
            mesh.faces.emplace_back(i, i + 2, i + 3);
        }
    }
}

static void writeObj(const TreeMesh& mesh, const std::string& path) {
    std::ofstream out(path);
    out << std::setprecision(std::numeric_limits<float>::max_digits10);
    for (glm::vec3 p : mesh.positions)
        out << "v " << p.x << ' ' << p.y << ' ' << p.z << '\n';
    for (glm::ivec3 f : mesh.faces)
        out << "f " << f.x + 1 << ' ' << f.y + 1 << ' ' << f.z + 1 << '\n';
    out.close();
    if (!out) throw std::runtime_error("could not write " + path);
}

} // namespace

void LSystem::writeTree(const std::string& barkPath, const std::string& leafPath) const {
    const Config& c = m_config;
    TreeMesh bark, foliage;
    Turtle t{.length = c.trunkLength, .radius = c.trunkRadius};
    std::vector<Turtle> stack;
    std::mt19937 rng(c.seed);
    std::uniform_real_distribution<float> offset(-c.jitter, c.jitter);

    for (char symbol : expand(c.iterations)) {
        switch (symbol) {
        case 'F':
        case 'X': {
            float tipRadius = t.radius * c.radiusScale;
            addSegment(bark, t, tipRadius, c.sides);
            if (symbol == 'X' && c.leaves) addLeaves(foliage, t);
            t.pos += t.length * glm::vec3(t.frame[1]);
            t.length *= c.lengthScale;
            t.radius = tipRadius;
            break;
        }
        case '[': stack.push_back(t); break;
        case ']': t = stack.back(); stack.pop_back(); break;
        case '/':
            t.frame = glm::rotate(t.frame, glm::radians(c.divergence + offset(rng)),
                                  glm::vec3(0, 1, 0));
            break;
        case '+':
        case '~': {
            float angle = symbol == '+' ? c.branchAngle : c.branchAngle / 3.f;
            t.frame = glm::rotate(t.frame, glm::radians(angle + offset(rng)),
                                  glm::vec3(0, 0, 1));
            break;
        }
        }
    }
    writeObj(bark, barkPath);
    if (c.leaves) writeObj(foliage, leafPath);
}
