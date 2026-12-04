#include <glm/glm.hpp>
#include "ray.h"
#include "mesh.h"
#include "tracestats.h"
#include <cmath>
#include <limits>

Ray::Ray(glm::vec3 P, glm::vec3 d, CoordinateSpace s){
    space = s;
    origin = glm::vec4(P, 1);
    direction = glm::vec4(d, 0);
}

Ray Ray::toObjSpace(PreparedShape& object){
    auto new_origin = object.worldToObject * origin;
    auto new_direction = object.worldToObject * direction;
    auto new_space = CoordinateSpace::OBJECT_SPACE;

    return Ray(glm::vec3(new_origin), glm::vec3(new_direction), new_space);
}

Intersection Ray::intersect(PreparedShape& object, HitQuery query, double limit){
    Intersection hit{CoordinateSpace::OBJECT_SPACE, std::numeric_limits<float>::infinity()};
    switch (object.primitive.type) {
        case PrimitiveType::PRIMITIVE_CUBE:     hit = intersectCube(object); break;
        case PrimitiveType::PRIMITIVE_CONE:     hit = intersectFiniteCone(object); break;
        case PrimitiveType::PRIMITIVE_CYLINDER: hit = intersectFiniteCylinder(object); break;
        case PrimitiveType::PRIMITIVE_SPHERE:   hit = intersectSphere(object); break;
        case PrimitiveType::PRIMITIVE_MESH:     return intersectMesh(object, query, limit);
    }
    countTrace(stats.analytics);
    if (hit.t <= limit && (query == HitQuery::Closest || hit.t < limit)) return hit;
    return {CoordinateSpace::OBJECT_SPACE, std::numeric_limits<float>::infinity()};
}

Intersection Ray::intersectMesh(PreparedShape& obj, HitQuery query, double limit) {
    Intersection best{};
    best.space = CoordinateSpace::OBJECT_SPACE;
    best.t = std::numeric_limits<float>::infinity();
    if (!obj.mesh) return best;

    const Mesh& mesh = *obj.mesh;
    glm::dvec3 start(origin);
    glm::dvec3 dir(direction);
    double closest = limit;
    auto visitTriangle = [&](size_t index) {
        countTrace(stats.triangles);
        const MeshTriangle& triangle = mesh.triangles[index];
        glm::dvec3 a = mesh.positions[triangle.positions.x];
        glm::dvec3 edge1 = glm::dvec3(mesh.positions[triangle.positions.y]) - a;
        glm::dvec3 edge2 = glm::dvec3(mesh.positions[triangle.positions.z]) - a;

        // Two-sided Möller-Trumbore. Scale the parallel test to the determinant terms.
        glm::dvec3 p = glm::cross(dir, edge2);
        double det = glm::dot(edge1, p);
        double scale = glm::dot(glm::abs(edge1), glm::abs(p));
        if (std::abs(det) <= 8 * std::numeric_limits<double>::epsilon() * scale) return false;

        glm::dvec3 fromA = start - a;
        double u = glm::dot(fromA, p) / det;
        if (u < 0.0 || u > 1.0) return false;
        glm::dvec3 q = glm::cross(fromA, edge1);
        double v = glm::dot(dir, q) / det;
        if (v < 0.0 || u + v > 1.0) return false;
        double t = glm::dot(edge2, q) / det;
        if (!(t >= 0.0 && t <= closest && t <= std::numeric_limits<float>::max())) return false;
        // On an exact tie keep the face that the OBJ-order linear scan would choose.
        if (t == closest && best.triangle && best.triangle < &triangle) return false;
        float hitT = static_cast<float>(t);
        if (query == HitQuery::Any && hitT >= limit) return false;
        closest = t;
        best.t = hitT;
        best.pos = at(hitT);
        best.object = &obj;
        best.triangle = &triangle;
        best.barycentric = glm::vec3(1.0 - u - v, u, v);
        return query == HitQuery::Any;
    };

    if (!mesh.triangleBVH.empty()) {
        mesh.triangleBVH.visit(*this, closest, visitTriangle);
    } else {
        for (size_t i = 0; i < mesh.triangles.size(); ++i)
            if (visitTriangle(i)) break;
    }
    return best;
}

std::vector<double> Ray::solveQuadratic(double a, double b, double c){
        // simplify if any coefficients are zero
        if (a == 0.0) {
            if (b == 0.0) {
                return std::vector<double>{};
            }
            return std::vector<double>{-c / b};
        }

        double discriminant = b * b - 4.0 * a * c;

        // filter using discriminant:
        // no intersections
        if (discriminant < 0.0) {
            return std::vector<double>{};
        }

        // one intersection (tangent)
        if (discriminant == 0.0) {
            return std::vector<double>{-b / (2.0 * a)};
        }

        // else: two intersections
        double root = std::sqrt(discriminant);
        return {
            (-b - root) / (2.0 * a),
            (-b + root) / (2.0 * a)
        };
        // later we can take only the smaller t
}

Intersection Ray::intersectCube(PreparedShape& obj){
    // initialize an Intersection
    Intersection best{};
    best.space = CoordinateSpace::OBJECT_SPACE;
    best.t = std::numeric_limits<float>::infinity();
    // cast vectors
    auto p = glm::dvec4(origin);
    auto d = glm::dvec4(direction);

    // loop over each axis (x,y,z) and check both faces (0.5, -0.5)
    for (int axis = 0; axis < 3; ++axis) {
        /* If the direction component for this axis is exactly 0
         * then the line is parallel, so we will never intersect either face
         * and we can skip :)
         */
        if (d[axis] == 0.0) {
            continue;
        }

        // check if we intersect the PLANE at either face
        for (double face : {-0.5, 0.5}) {
            double t = (face - p[axis]) / d[axis];
            glm::dvec3 Q = glm::dvec3(p + t * d);

            // use the other two axes to bound the intersection onto the cube
            // (between 0.5 and -0.5 in both directions)
            int otherAxis1 = (axis + 1) % 3;
            int otherAxis2 = (axis + 2) % 3;

            if(Q[otherAxis1] <= 0.5 && Q[otherAxis1] >= -0.5){
                if(Q[otherAxis2] <= 0.5 && Q[otherAxis2] >= -0.5){
                    // check if this is the best t so far
                    if (t >= 0.0 && t < best.t) {
                        best.t = (float)t;
                        best.pos = at(best.t);
                        best.object = &obj;
                        // STORE THE FACE INFORMATION
                        best.cubeFace = CubeFace{axis, (float)face};
                    }
                }
            }
        }
    }

    return best;

}

Intersection Ray::intersectSphere(PreparedShape& obj){
    // initialize an Intersection
    Intersection best{};
    best.space = CoordinateSpace::OBJECT_SPACE;
    best.t = std::numeric_limits<float>::infinity();

    // cast float vectors to doubles
    auto p = glm::dvec3(origin);
    auto d = glm::dvec3(direction);
    // get three coefficients
    double a = glm::dot(d, d); // sum of squared components (a^2)
    double b = 2.0 * glm::dot(p, d); // 2ab
    double c = glm::dot(p, p) - 0.25; // (b^2) - r/2
    // solve
    auto solutions = solveQuadratic(a, b, c);
    // check all the solutions
    for (double t : solutions){
        if (t >= 0.0 && t < best.t) {
            best.t = (float)t;
            best.pos = at(best.t);
            best.object = &obj; // ptr to object
        }
    }

    return best;
}

std::vector<double> Ray::intersectInfiniteCylinder(){
    auto p = glm::dvec4(origin);
    auto d = glm::dvec4(direction);

    double a = d.x * d.x + d.z * d.z;
    double b = 2.0 * (p.x * d.x + p.z * d.z);
    double c = p.x * p.x + p.z * p.z - 0.25;

    return solveQuadratic(a, b, c);

}

std::vector<double> Ray::intersectCap(double capHeight){
    auto p = glm::dvec4(origin);
    auto d = glm::dvec4(direction);

    if (d.y == 0.0) {
        return {}; // Parallel to the cap plane.
    }

    double t = (capHeight - p.y) / d.y;
    glm::dvec3 q = p + t * d;

    if (q.x * q.x + q.z * q.z <= 0.25) {
        return {t};
    }

    return {};

}

Intersection Ray::intersectFiniteCylinder(PreparedShape& obj){
    // initialize an Intersection
    Intersection best{};
    best.space = CoordinateSpace::OBJECT_SPACE;
    best.t = std::numeric_limits<float>::infinity();

    // check infinite cylinder
    // loop over solutions
    for (double t : intersectInfiniteCylinder()) {
        // get y value from P + d*t using at().
        double y = double(origin.y) + t * double(direction.y);

        // if the y is within the finite cylinder, push to best
        if (y >= -0.5 && y <= 0.5) {
            // check if t is positive (in front of ray), AND smallest t so far
            if (t >= 0.0 && t < best.t) {
                best.t = (float)t;
                best.pos = at(best.t);
                best.object = &obj; // ptr to object
            }
        }
    }

    // check caps
    for (double t : intersectCap(-0.5)) {
        if (t >= 0.0 && t < best.t) {
            best.t = (float)t;
            best.pos = at(best.t);
            best.object = &obj;
            best.capFace = -0.5;
        }
    }

    for (double t : intersectCap(0.5)) {
        if (t >= 0.0 && t < best.t) {
            best.t = (float)t;
            best.pos = at(best.t);
            best.object = &obj;
            best.capFace = 0.5;
        }
    }

    return best;

}

std::vector<double> Ray::intersectInfiniteCone(){
    auto p = glm::dvec4(origin);
    auto d = glm::dvec4(direction);

    double h = p.y - 0.5;
    double a = d.x * d.x + d.z * d.z - 0.25 * d.y * d.y;
    double b = 2.0 * (p.x * d.x + p.z * d.z) - 0.5 * h * d.y;
    double c = p.x * p.x + p.z * p.z - 0.25 * h * h;

    return solveQuadratic(a, b, c);

}

Intersection Ray::intersectFiniteCone(PreparedShape& obj){
    // initialize an Intersection
    Intersection best{};
    best.space = CoordinateSpace::OBJECT_SPACE;
    best.t = std::numeric_limits<float>::infinity();

    // consider the infinite cone
    for (double t : intersectInfiniteCone()) {
        float y = at((float)t).y;
        // if the y is within the finite cone, push to best
        if (y >= -0.5 && y <= 0.5) {
            // get best
            if (t >= 0.0 && t < best.t) {
                best.t = (float)t;
                best.pos = at(best.t);
                best.object = &obj;
            }
        }
    }

    // consider the bottom cap only
    for (double t : intersectCap(-0.5)) {
        if (t >= 0.0 && t < best.t) {
            best.t = (float)t;
            best.pos = at(best.t);
            best.object = &obj;
            best.capFace = -0.5;
        }
    }

    return best;

}
