#include "environmentmap.h"
#include <QDir>
#include <OpenEXR/ImfChannelList.h>
#include <OpenEXR/ImfFrameBuffer.h>
#include <OpenEXR/ImfHeader.h>
#include <OpenEXR/ImfInputFile.h>
#include <glm/gtc/constants.hpp>
#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <stdexcept>

static QString findPanorama(const QString& directory) {
    QDir dir(directory);
    if (!dir.exists())
        throw std::runtime_error("no environment directory: " + directory.toStdString());
    QStringList files = dir.entryList({"*_HDR.exr"}, QDir::Files, QDir::Name);
    if (files.isEmpty()) files = dir.entryList({"*.exr"}, QDir::Files, QDir::Name);
    if (files.size() != 1)
        throw std::runtime_error("expected one panorama in " + directory.toStdString()
                                 + ", candidates: " + files.join(", ").toStdString());
    return dir.absoluteFilePath(files.front());
}

EnvironmentMap::EnvironmentMap(const std::string& directory) {
    std::string filename = findPanorama(QString::fromStdString(directory)).toStdString();
    try {
        Imf::InputFile file(filename.c_str());
        const auto& header = file.header();
        const auto& box = header.dataWindow();
        int64_t width = int64_t(box.max.x) - box.min.x + 1;
        int64_t height = int64_t(box.max.y) - box.min.y + 1;
        if (width <= 0 || height <= 0 || width > INT_MAX || height > INT_MAX)
            throw std::runtime_error("invalid panorama dimensions: " + filename);
        m_width = int(width);
        m_height = int(height);
        m_pixels.resize(size_t(m_width) * m_height);

        Imf::FrameBuffer frame;
        const char* names[] = {"R", "G", "B"};
        for (int c = 0; c < 3; ++c) {
            if (!header.channels().findChannel(names[c]))
                throw std::runtime_error("missing RGB channel in " + filename);
            frame.insert(names[c], Imf::Slice::Make(Imf::FLOAT, &m_pixels.front()[c], box,
                         sizeof(glm::vec3), size_t(width) * sizeof(glm::vec3)));
        }
        file.setFrameBuffer(frame);
        file.readPixels(box.min.y, box.max.y);
    } catch (const std::exception& error) {
        throw std::runtime_error("could not read " + filename + ": " + error.what());
    }
    std::cout << "Environment: " << filename << " (" << m_width << " x " << m_height << ")\n";
}

glm::vec3 EnvironmentMap::sample(glm::vec3 direction) const {
    glm::vec3 d = glm::normalize(direction);
    float u = 0.5f + std::atan2(d.z, d.x) / glm::two_pi<float>();
    float v = std::acos(glm::clamp(d.y, -1.f, 1.f)) / glm::pi<float>();
    float x = u * m_width - 0.5f;
    float y = v * m_height - 0.5f;
    int x0 = int(std::floor(x));
    int y0 = int(std::floor(y));
    auto texel = [&](int col, int row) {
        col = (col % m_width + m_width) % m_width;
        row = std::clamp(row, 0, m_height - 1);
        return m_pixels[size_t(row) * m_width + col];
    };
    glm::vec3 a = glm::mix(texel(x0, y0), texel(x0 + 1, y0), x - x0);
    glm::vec3 b = glm::mix(texel(x0, y0 + 1), texel(x0 + 1, y0 + 1), x - x0);
    return glm::mix(a, b, y - y0);
}
