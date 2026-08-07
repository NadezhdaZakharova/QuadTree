#pragma once

#include "envi_hdr.h"

#include <fstream>
#include <vector>
#include <stdexcept>

inline std::vector<float> readFloatImage(const std::string& path, const EnviHeader& hdr) {
    const size_t count = static_cast<size_t>(hdr.samples) * hdr.lines * hdr.bands;
    std::vector<float> data(count);

    std::ifstream in(path, std::ios::binary);
    if (!in) {
        throw std::runtime_error("Cannot open data file: " + path);
    }
    in.seekg(hdr.header_offset, std::ios::beg);
    in.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(count * sizeof(float)));
    if (!in) {
        throw std::runtime_error("Failed to read float data: " + path);
    }
    return data;
}

inline void writeFloatImage(const std::string& path, const std::vector<float>& data) {
    std::ofstream out(path, std::ios::binary);
    if (!out) {
        throw std::runtime_error("Cannot open output file: " + path);
    }
    out.write(reinterpret_cast<const char*>(data.data()),
              static_cast<std::streamsize>(data.size() * sizeof(float)));
    if (!out) {
        throw std::runtime_error("Failed to write float image: " + path);
    }
}
