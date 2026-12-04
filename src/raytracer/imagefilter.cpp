#include "imagefilter.h"
#include <QColor>
#include <glm/glm.hpp>
#include <algorithm>
#include <cmath>
#include <vector>

float ImageFilter::triangleWeight(float distance, float radius) {
    return std::max(0.f, 1.f - std::abs(distance) / radius);
}

QImage ImageFilter::downsample(QImage& source, float scaleX, float scaleY) {
    if (source.isNull() || !std::isfinite(scaleX) || !std::isfinite(scaleY)
        || scaleX <= 0.f || scaleY <= 0.f || scaleX > 1.f || scaleY > 1.f) {
        return QImage();
    }
    int width = std::max(1, (int)std::floor(source.width() * (double)scaleX));
    int height = std::max(1, (int)std::floor(source.height() * (double)scaleY));
    return resize(source, width, height);
}

QImage ImageFilter::resize(QImage& source, int width, int height) {
    if (source.isNull() || width < 1 || height < 1
        || width > source.width() || height > source.height()) {
        return QImage();
    }
    if (width == source.width() && height == source.height()) return source;

    float scaleX = (float)width / source.width();
    float scaleY = (float)height / source.height();
    float radiusX = 1.f / scaleX;
    float radiusY = 1.f / scaleY;
    std::vector<glm::vec3> horizontal(width * source.height());

    for (int x = 0; x < width; ++x) {
        float center = (x + 0.5f) / scaleX - 0.5f;
        int first = std::max(0, (int)std::ceil(center - radiusX));
        int last = std::min(source.width() - 1, (int)std::floor(center + radiusX));
        for (int y = 0; y < source.height(); ++y) {
            glm::vec3 sum(0.f);
            float weights = 0.f;
            for (int i = first; i <= last; ++i) {
                float weight = triangleWeight(i - center, radiusX);
                QColor pixel = source.pixelColor(i, y);
                sum += weight * glm::vec3(pixel.red(), pixel.green(), pixel.blue());
                weights += weight;
            }
            horizontal[y * width + x] = weights > 0.f ? sum / weights : glm::vec3(0.f);
        }
    }

    QImage result(width, height, QImage::Format_RGBX8888);
    for (int y = 0; y < height; ++y) {
        float center = (y + 0.5f) / scaleY - 0.5f;
        int first = std::max(0, (int)std::ceil(center - radiusY));
        int last = std::min(source.height() - 1, (int)std::floor(center + radiusY));
        for (int x = 0; x < width; ++x) {
            glm::vec3 sum(0.f);
            float weights = 0.f;
            for (int i = first; i <= last; ++i) {
                float weight = triangleWeight(i - center, radiusY);
                sum += weight * horizontal[i * width + x];
                weights += weight;
            }
            glm::vec3 color = weights > 0.f ? sum / weights : glm::vec3(0.f);
            color = glm::clamp(color, glm::vec3(0.f), glm::vec3(255.f));
            result.setPixelColor(x, y, QColor((int)std::round(color.r),
                                            (int)std::round(color.g),
                                            (int)std::round(color.b)));
        }
    }
    return result;
}
