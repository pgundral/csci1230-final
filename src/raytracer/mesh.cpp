#include "mesh.h"

#include <charconv>
#include <cctype>
#include <climits>
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string_view>

static int objIndex(std::string_view field, size_t count) {
    // from_chars accepts a minus sign but leaves a leading plus sign unread.
    if (field.size() > 1 && field.front() == '+' && field[1] >= '0' && field[1] <= '9')
        field.remove_prefix(1);
    int index = 0;
    auto end = field.data() + field.size();
    auto result = std::from_chars(field.data(), end, index);
    if (result.ec != std::errc{} || result.ptr != end || index == 0)
        throw std::runtime_error("invalid face index '" + std::string(field) + "'");

    // Negative indices count backwards from the records defined at this face.
    long long resolved = index > 0 ? index - 1 : static_cast<long long>(count) + index;
    if (resolved < 0 || static_cast<size_t>(resolved) >= count || resolved > INT_MAX)
        throw std::runtime_error("face index out of range: " + std::string(field));
    return static_cast<int>(resolved);
}

static void readCorner(const Mesh& mesh, MeshTriangle& triangle, int corner,
                       std::string_view token) {
    auto slash = token.find('/');
    triangle.positions[corner] = objIndex(token.substr(0, slash), mesh.positions.size());
    if (slash == token.npos) return;

    token.remove_prefix(slash + 1);
    slash = token.find('/');
    auto texcoord = token.substr(0, slash);
    if (texcoord.empty() && slash == token.npos)
        throw std::runtime_error("expected a texture index after '/'");
    if (!texcoord.empty())
        triangle.texcoords[corner] = objIndex(texcoord, mesh.texcoords.size());
    if (slash != token.npos)
        triangle.normals[corner] = objIndex(token.substr(slash + 1), mesh.normals.size());
}

static float readCoordinate(std::istringstream& line) {
    float value;
    if (!(line >> value) || !std::isfinite(value))
        throw std::runtime_error("expected a finite coordinate");
    if (!line.eof() && !std::isspace(line.peek()))
        throw std::runtime_error("invalid coordinate");
    return value;
}

Mesh::Mesh(const std::string& filename) {
    std::ifstream input(filename);
    if (!input) throw std::runtime_error("could not open " + filename);

    std::string text;
    int lineNumber = 0;
    int skipped = 0;
    try {
        while (std::getline(input, text)) {
            ++lineNumber;
            std::istringstream line(text.substr(0, text.find('#')));
            std::string tag;
            line >> tag;
            if (tag == "v" || tag == "vn") {
                glm::vec3 value;
                for (int axis = 0; axis < 3; ++axis) value[axis] = readCoordinate(line);
                if (tag == "v") {
                    positions.push_back(value);
                } else {
                    if (value != glm::vec3(0.f)) value = glm::normalize(glm::dvec3(value));
                    normals.push_back(value);
                }
            } else if (tag == "vt") {
                glm::vec2 uv(0.f);
                uv.x = readCoordinate(line);
                if (!(line >> std::ws).eof()) uv.y = readCoordinate(line);
                texcoords.push_back(uv);
            } else if (tag == "f") {
                MeshTriangle triangle{};
                std::string corner;
                for (int i = 0; i < 3; ++i) {
                    if (!(line >> corner)) throw std::runtime_error("face needs three vertices");
                    readCorner(*this, triangle, i, corner);
                }
                if (line >> corner) throw std::runtime_error("export polygon faces as triangles");

                glm::dvec3 a = positions[triangle.positions.x];
                glm::dvec3 b = positions[triangle.positions.y];
                glm::dvec3 c = positions[triangle.positions.z];
                glm::dvec3 normal = glm::cross(b - a, c - a);
                if (normal == glm::dvec3(0.0)) {
                    ++skipped;
                    continue;
                }
                triangle.faceNormal = glm::normalize(normal);
                triangles.push_back(triangle);
            }
        }
    } catch (const std::runtime_error& error) {
        throw std::runtime_error(filename + ":" + std::to_string(lineNumber) + ": " + error.what());
    }
    if (input.bad()) throw std::runtime_error("error reading " + filename);
    if (skipped) std::cerr << filename << ": skipped " << skipped << " zero-area triangles\n";
    if (triangles.empty()) throw std::runtime_error(filename + ": no usable triangle faces");
}

void Mesh::buildBVH() {
    std::vector<Bounds> bounds(triangles.size());
    for (size_t i = 0; i < triangles.size(); ++i) {
        for (int corner = 0; corner < 3; ++corner)
            bounds[i].include(positions[triangles[i].positions[corner]]);
        // Widen planar boxes slightly to retain hits at shared edges after slab rounding.
        glm::dvec3 magnitude = glm::max(glm::abs(bounds[i].low), glm::abs(bounds[i].high));
        glm::dvec3 padding = 8.0 * std::numeric_limits<double>::epsilon() * glm::max(magnitude, glm::dvec3(1));
        bounds[i].low -= padding;
        bounds[i].high += padding;
    }
    triangleBVH.build(bounds);
}
