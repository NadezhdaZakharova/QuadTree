#pragma once

#include <cstdint>
#include <fstream>
#include <sstream>
#include <string>
#include <algorithm>
#include <cctype>
#include <stdexcept>

struct EnviHeader {
    int samples = 0;       // width (columns)
    int lines = 0;         // height (rows)
    int bands = 1;
    int data_type = 4;     // 4=float, 6=complex float
    int header_offset = 0;
    int byte_order = 0;    // 0=little endian, 1=big endian
    std::string interleave = "bsq";
};

inline std::string trim(const std::string& s) {
    auto start = s.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) return "";
    auto end = s.find_last_not_of(" \t\r\n");
    return s.substr(start, end - start + 1);
}

inline std::string toLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

inline EnviHeader parseEnviHdr(const std::string& path) {
    std::ifstream in(path);
    if (!in) {
        throw std::runtime_error("Cannot open HDR file: " + path);
    }

    EnviHeader hdr;
    std::string line;
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty() || line[0] == ';') continue;

        auto eq = line.find('=');
        if (eq == std::string::npos) continue;

        std::string key = toLower(trim(line.substr(0, eq)));
        std::string value = trim(line.substr(eq + 1));

        if (key == "samples") hdr.samples = std::stoi(value);
        else if (key == "lines") hdr.lines = std::stoi(value);
        else if (key == "bands") hdr.bands = std::stoi(value);
        else if (key == "data type") hdr.data_type = std::stoi(value);
        else if (key == "header offset") hdr.header_offset = std::stoi(value);
        else if (key == "byte order") hdr.byte_order = std::stoi(value);
        else if (key == "interleave") hdr.interleave = toLower(value);
    }

    if (hdr.samples <= 0 || hdr.lines <= 0) {
        throw std::runtime_error("HDR must contain valid 'samples' and 'lines'");
    }
    return hdr;
}
