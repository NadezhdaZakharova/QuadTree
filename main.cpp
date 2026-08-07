#include "envi_hdr.h"
#include "image_io.h"
#include "bad_pixels.h"
#include "quadtree.h"

#include <iostream>
#include <fstream>
#include <string>
#include <stdexcept>
#include <cmath>
#ifdef _WIN32
#include <cstdlib>
#endif

static void printUsage(const char* prog) {
    std::cerr
        << "Usage:\n  " << prog
        << " <hdr> <displacement> <file_D> <file_A> <file_I> <quality_mask>"
        << " <output_quadtree.bin> <output_recon.bin> [threshold] [target_N]\n\n"
        << "  hdr              - ENVI .hdr with samples/lines (Sentinel-style)\n"
        << "  displacement     - main float array (offsets)\n"
        << "  file_D, file_A, file_I - auxiliary float arrays\n"
        << "  quality_mask     - float array; values < threshold or NaN mark bad pixels\n"
        << "  output_quadtree.bin - binary: N (int16) + N leaf records\n"
        << "  output_recon.bin - float image reconstructed from quadtree leaves\n"
        << "  threshold        - quality mask threshold (default 0.25)\n"
        << "  target_N         - desired leaf count, 1000..4000 (default 2000)\n";
}

static void writeQuadtreeBinary(const std::string& path, const std::vector<LeafData>& leaves) {
    if (leaves.size() > 32767) {
        throw std::runtime_error("Leaf count exceeds int16 range");
    }

    std::ofstream out(path, std::ios::binary);
    if (!out) {
        throw std::runtime_error("Cannot open output: " + path);
    }

    const int16_t n = static_cast<int16_t>(leaves.size());
    out.write(reinterpret_cast<const char*>(&n), sizeof(n));

    for (const auto& leaf : leaves) {
        const int16_t x = leaf.rect.x;
        const int16_t y = leaf.rect.y;
        const int16_t w = leaf.rect.w;
        const int16_t h = leaf.rect.h;
        out.write(reinterpret_cast<const char*>(&x), sizeof(x));
        out.write(reinterpret_cast<const char*>(&y), sizeof(y));
        out.write(reinterpret_cast<const char*>(&w), sizeof(w));
        out.write(reinterpret_cast<const char*>(&h), sizeof(h));
        out.write(reinterpret_cast<const char*>(&leaf.mainMean), sizeof(float));
        out.write(reinterpret_cast<const char*>(&leaf.dMean), sizeof(float));
        out.write(reinterpret_cast<const char*>(&leaf.aMean), sizeof(float));
        out.write(reinterpret_cast<const char*>(&leaf.iMean), sizeof(float));
    }

    if (!out) {
        throw std::runtime_error("Failed to write quadtree output: " + path);
    }
}

static void waitBeforeExit() {
#ifdef _WIN32
    std::cerr << "\nНажмите Enter для выхода...";
    std::cin.clear();
    std::cin.get();
#endif
}

int main(int argc, char* argv[]) {
    if (argc < 9 || argc > 11) {
        printUsage(argv[0]);
        waitBeforeExit();
        return 1;
    }

    const std::string hdrPath = argv[1];
    const std::string dispPath = argv[2];
    const std::string dPath = argv[3];
    const std::string aPath = argv[4];
    const std::string iPath = argv[5];
    const std::string maskPath = argv[6];
    const std::string outQuadPath = argv[7];
    const std::string outReconPath = argv[8];

    float threshold = kDefaultBadThreshold;
    int targetN = 2000;
    if (argc >= 10) {
        threshold = std::stof(argv[9]);
    }
    if (argc >= 11) {
        targetN = std::stoi(argv[10]);
    }
    constexpr int kMinLeaves = 1000;
    constexpr int kMaxLeaves = 4000;

    if (!(threshold > 0.f) || threshold > 1.f || !std::isfinite(threshold)) {
        std::cerr << "threshold must be in (0, 1]\n";
        waitBeforeExit();
        return 1;
    }

    try {
        const EnviHeader hdr = parseEnviHdr(hdrPath);
        const int width = hdr.samples;
        const int height = hdr.lines;
        const size_t expected = static_cast<size_t>(width) * height;

        std::cout << "Image size: " << width << " x " << height << "\n";
        std::cout << "Quality threshold: " << threshold << "\n";

        auto displacement = readFloatImage(dispPath, hdr);
        auto dData = readFloatImage(dPath, hdr);
        auto aData = readFloatImage(aPath, hdr);
        auto iData = readFloatImage(iPath, hdr);

        if (displacement.size() != expected || dData.size() != expected ||
            aData.size() != expected || iData.size() != expected) {
            throw std::runtime_error("Input float files size mismatch with HDR dimensions");
        }

        auto maskData = readFloatImage(maskPath, hdr);
        if (maskData.size() != expected) {
            throw std::runtime_error("Quality mask file size mismatch");
        }

        auto bad = markBadPixels(maskData, displacement, threshold);
        size_t badCount = 0;
        for (uint8_t b : bad) badCount += b;
        std::cout << "Bad pixels (quality < " << threshold
                  << " / NaN, or displacement NaN): " << badCount
                  << " (" << (100.0 * badCount / bad.size()) << "%)\n";

        replaceBadPixelsAll(displacement, dData, aData, iData, bad, width, height);

        auto leaves = buildQuadtreeLeaves(displacement, width, height, targetN, kMinLeaves, kMaxLeaves);
        std::cout << "Quadtree leaves: " << leaves.size() << "\n";

        auto leafData = computeLeafMeans(leaves, displacement, dData, aData, iData, width);
        writeQuadtreeBinary(outQuadPath, leafData);

        auto recon = reconstructImage(leafData, width, height);
        writeFloatImage(outReconPath, recon);

        std::cout << "Written: " << outQuadPath << "\n";
        std::cout << "Written: " << outReconPath << "\n";
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        waitBeforeExit();
        return 1;
    }
}
