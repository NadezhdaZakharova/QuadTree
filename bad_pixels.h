#pragma once

#include <vector>
#include <cmath>
#include <cstddef>
#include <limits>
#include <algorithm>

inline constexpr float kDefaultBadThreshold = 0.25f;
inline constexpr int kNeighborhoodSize = 20;
inline constexpr int kNeighborhoodHalf = kNeighborhoodSize / 2;

inline bool isBadQuality(float q, float threshold) {
    return !std::isfinite(q) || q < threshold;
}

// Bad if quality < threshold, quality is NaN/Inf, or displacement is NaN/Inf.
inline std::vector<uint8_t> markBadPixels(
    const std::vector<float>& quality,
    const std::vector<float>& displacement,
    float threshold = kDefaultBadThreshold)
{
    std::vector<uint8_t> bad(quality.size());
    for (size_t i = 0; i < quality.size(); ++i) {
        bad[i] = (isBadQuality(quality[i], threshold) || !std::isfinite(displacement[i])) ? 1 : 0;
    }
    return bad;
}

inline float globalMeanGood(const std::vector<float>& data, const std::vector<uint8_t>& bad) {
    double sum = 0.0;
    size_t count = 0;
    for (size_t i = 0; i < data.size(); ++i) {
        if (!bad[i] && std::isfinite(data[i])) {
            sum += data[i];
            ++count;
        }
    }
    return count > 0
        ? static_cast<float>(sum / count)
        : std::numeric_limits<float>::quiet_NaN();
}

inline std::vector<float> replaceBadPixels(
    const std::vector<float>& data,
    const std::vector<uint8_t>& bad,
    int width,
    int height,
    float fallback)
{
    std::vector<float> corrected = data;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const size_t idx = static_cast<size_t>(y) * width + x;
            if (!bad[idx]) continue;

            double sum = 0.0;
            size_t count = 0;
            const int y0 = std::max(0, y - kNeighborhoodHalf);
            const int y1 = std::min(height - 1, y + kNeighborhoodHalf - 1);
            const int x0 = std::max(0, x - kNeighborhoodHalf);
            const int x1 = std::min(width - 1, x + kNeighborhoodHalf - 1);

            for (int ny = y0; ny <= y1; ++ny) {
                for (int nx = x0; nx <= x1; ++nx) {
                    const size_t nidx = static_cast<size_t>(ny) * width + nx;
                    if (!bad[nidx] && std::isfinite(data[nidx])) {
                        sum += data[nidx];
                        ++count;
                    }
                }
            }
            corrected[idx] = count > 0 ? static_cast<float>(sum / count) : fallback;
        }
    }
    return corrected;
}

// Replace quality/displacement-bad pixels in all channels.
// Finite values elsewhere (including NaNs in D at other locations) are left as-is.
inline void replaceBadPixelsAll(
    std::vector<float>& mainData,
    std::vector<float>& dData,
    std::vector<float>& aData,
    std::vector<float>& iData,
    const std::vector<uint8_t>& bad,
    int width,
    int height)
{
    mainData = replaceBadPixels(mainData, bad, width, height, globalMeanGood(mainData, bad));
    dData = replaceBadPixels(dData, bad, width, height, globalMeanGood(dData, bad));
    aData = replaceBadPixels(aData, bad, width, height, globalMeanGood(aData, bad));
    iData = replaceBadPixels(iData, bad, width, height, globalMeanGood(iData, bad));
}
