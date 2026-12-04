#include "camera.h"
#include <cmath>

// constructor for camera
Camera::Camera(const SceneCameraData& data, int width, int height){
    // set width and height
    m_height = height;
    m_width = width;
    m_aspectRatio = (float)width/(float)height;
    // copy over camera data
    m_cameraData = data;
    m_heightAngle = data.heightAngle;
    m_focalLength = data.focalLength;
    m_aperture = data.aperture;
    m_position = data.pos;
    // calculate the view matrix
    glm::vec3 w = -glm::normalize(data.look);
    glm::vec3 up = glm::vec3(data.up);
    glm::vec3 v = glm::normalize(up - (glm::dot(up, w)*w));
    glm::vec3 u = glm::cross(v, w);

    glm::mat4 rotate;
    rotate[0] = glm::vec4(u, 0.f);
    rotate[1] = glm::vec4(v, 0.f);
    rotate[2] = glm::vec4(w, 0.f);
    rotate[3] = glm::vec4(0, 0, 0, 1);
    rotate = glm::transpose(rotate);

    glm::mat4 translate = glm::mat4(1.f);
    translate[3] = glm::vec4(-glm::vec3(data.pos), 1);

    m_viewMatrix = rotate * translate;
    m_cameraToWorld = glm::inverse(m_viewMatrix);

    // calculate U and V (dimensions of view plane)
    // NOTE: we are using k=1 as a default distance from camera
    viewHeight = 2*tan(data.heightAngle/2.0); // V
    viewWidth = viewHeight * m_aspectRatio; // U

}

void Camera::toWorldSpace(Ray& ray){
    ray.origin = getCameraToWorld() * ray.origin;
    ray.direction = getCameraToWorld() * ray.direction;
    ray.space = CoordinateSpace::WORLD_SPACE;
}

glm::mat4 Camera::getViewMatrix() const {
    // Optional TODO: implement the getter or make your own design
    return m_viewMatrix;
}

glm::mat4 Camera::getCameraToWorld() const{
    return m_cameraToWorld;
}

float Camera::getAspectRatio() const {
    // Optional TODO: implement the getter or make your own design
    return m_aspectRatio;
}

float Camera::getHeightAngle() const {
    // Optional TODO: implement the getter or make your own design
    return m_heightAngle;
}

float Camera::getFocalLength() const {
    // Optional TODO: implement the getter or make your own design
    return m_focalLength;
}

float Camera::getAperture() const {
    // Optional TODO: implement the getter or make your own design
    return m_aperture;
}
