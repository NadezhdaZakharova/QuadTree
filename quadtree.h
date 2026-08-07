#pragma once

#include <vector>
#include <queue>
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <limits>

struct Rect {
    int16_t x = 0;
    int16_t y = 0;
    int16_t w = 0;
    int16_t h = 0;
};

struct LeafData {
    Rect rect;
    float mainMean = 0.f;
    float dMean = 0.f;
    float aMean = 0.f;
    float iMean = 0.f;
};

// Integral (summed-area) tables that ignore non-finite values.
// mean = sum / count; if count == 0 → NaN.
struct IntegralTables {
    std::vector<double> sum;
    std::vector<double> sumSq;
    std::vector<double> count;
    int width = 0;
    int height = 0;

    explicit IntegralTables(const std::vector<float>& data, int w, int h)
        : width(w), height(h)
    {
        const size_t n = static_cast<size_t>(w) * h;
        sum.assign(n, 0.0);
        sumSq.assign(n, 0.0);
        count.assign(n, 0.0);

        for (int y = 0; y < h; ++y) {
            double rowSum = 0.0;
            double rowSumSq = 0.0;
            double rowCount = 0.0;
            for (int x = 0; x < w; ++x) {
                const size_t idx = static_cast<size_t>(y) * w + x;
                const float fv = data[idx];
                if (std::isfinite(fv)) {
                    const double v = fv;
                    rowSum += v;
                    rowSumSq += v * v;
                    rowCount += 1.0;
                }
                if (y == 0) {
                    sum[idx] = rowSum;
                    sumSq[idx] = rowSumSq;
                    count[idx] = rowCount;
                } else {
                    const size_t above = static_cast<size_t>(y - 1) * w + x;
                    sum[idx] = sum[above] + rowSum;
                    sumSq[idx] = sumSq[above] + rowSumSq;
                    count[idx] = count[above] + rowCount;
                }
            }
        }
    }

    double rectSum(const std::vector<double>& table, int x, int y, int w, int h) const {
        const int x1 = x + w - 1;
        const int y1 = y + h - 1;
        auto at = [&](int cx, int cy) -> double {
            if (cx < 0 || cy < 0) return 0.0;
            return table[static_cast<size_t>(cy) * width + cx];
        };
        return at(x1, y1) - at(x - 1, y1) - at(x1, y - 1) + at(x - 1, y - 1);
    }

    double mean(int x, int y, int w, int h) const {
        const double c = rectSum(count, x, y, w, h);
        if (c <= 0.0) {
            return std::numeric_limits<double>::quiet_NaN();
        }
        return rectSum(sum, x, y, w, h) / c;
    }

    double variance(int x, int y, int w, int h) const {
        const double c = rectSum(count, x, y, w, h);
        if (c <= 1.0) return 0.0;
        const double s = rectSum(sum, x, y, w, h);
        const double ss = rectSum(sumSq, x, y, w, h);
        const double m = s / c;
        const double var = ss / c - m * m;
        if (!std::isfinite(var) || var <= 0.0) return 0.0;
        return var;
    }
};

struct Node {
    int x, y, w, h;
    double variance;

    bool operator<(const Node& other) const {
        return variance < other.variance;
    }
};

inline bool canSplit(const Node& n) {
    return n.w > 1 || n.h > 1;
}

inline void splitNode(const Node& n, std::vector<Node>& children) {
    children.clear();
    // Avoid zero-sized children when width or height is 1.
    if (n.w > 1 && n.h > 1) {
        const int w1 = n.w / 2;
        const int w2 = n.w - w1;
        const int h1 = n.h / 2;
        const int h2 = n.h - h1;
        children.push_back({n.x, n.y, w1, h1, 0.0});
        children.push_back({n.x + w1, n.y, w2, h1, 0.0});
        children.push_back({n.x, n.y + h1, w1, h2, 0.0});
        children.push_back({n.x + w1, n.y + h1, w2, h2, 0.0});
    } else if (n.w > 1) {
        const int w1 = n.w / 2;
        const int w2 = n.w - w1;
        children.push_back({n.x, n.y, w1, n.h, 0.0});
        children.push_back({n.x + w1, n.y, w2, n.h, 0.0});
    } else if (n.h > 1) {
        const int h1 = n.h / 2;
        const int h2 = n.h - h1;
        children.push_back({n.x, n.y, n.w, h1, 0.0});
        children.push_back({n.x, n.y + h1, n.w, h2, 0.0});
    }
}

inline std::vector<Node> buildQuadtreeLeaves(
    const std::vector<float>& mainData,
    int width,
    int height,
    int targetLeaves,
    int minLeaves,
    int maxLeaves)
{
    if (targetLeaves < minLeaves) targetLeaves = minLeaves;
    if (targetLeaves > maxLeaves) targetLeaves = maxLeaves;

    IntegralTables tables(mainData, width, height);

    auto isSame = [](const Node& a, const Node& b) {
        return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h;
    };

    std::vector<Node> leaves;
    std::priority_queue<Node> pq;

    Node root{0, 0, width, height, tables.variance(0, 0, width, height)};
    leaves.push_back(root);
    if (canSplit(root)) {
        pq.push(root);
    }

    auto trySplitOne = [&](int limit) -> bool {
        while (static_cast<int>(leaves.size()) < limit && !pq.empty()) {
            Node best = pq.top();
            pq.pop();

            bool isLeaf = false;
            for (const auto& leaf : leaves) {
                if (isSame(leaf, best)) {
                    isLeaf = true;
                    break;
                }
            }
            if (!isLeaf || !canSplit(best)) {
                continue;
            }
            if (best.w > 1 && best.h > 1) {
                // 4 children: +3 leaves
                if (static_cast<int>(leaves.size()) + 3 > maxLeaves) {
                    return false;
                }
            } else {
                // 2 children: +1 leaf
                if (static_cast<int>(leaves.size()) + 1 > maxLeaves) {
                    return false;
                }
            }

            leaves.erase(
                std::remove_if(leaves.begin(), leaves.end(),
                               [&](const Node& n) { return isSame(n, best); }),
                leaves.end());

            std::vector<Node> children;
            splitNode(best, children);
            if (children.empty()) {
                continue;
            }
            for (auto& child : children) {
                child.variance = tables.variance(child.x, child.y, child.w, child.h);
                leaves.push_back(child);
                if (canSplit(child)) {
                    pq.push(child);
                }
            }
        }
        return static_cast<int>(leaves.size()) >= limit;
    };

    trySplitOne(targetLeaves);

    if (static_cast<int>(leaves.size()) < minLeaves) {
        trySplitOne(minLeaves);
    }

    return leaves;
}

inline std::vector<LeafData> computeLeafMeans(
    const std::vector<Node>& leaves,
    const std::vector<float>& mainData,
    const std::vector<float>& dData,
    const std::vector<float>& aData,
    const std::vector<float>& iData,
    int width)
{
    const int height = static_cast<int>(mainData.size() / width);
    IntegralTables mainTables(mainData, width, height);
    IntegralTables dTables(dData, width, height);
    IntegralTables aTables(aData, width, height);
    IntegralTables iTables(iData, width, height);

    std::vector<LeafData> result;
    result.reserve(leaves.size());
    for (const auto& leaf : leaves) {
        LeafData ld;
        ld.rect = {
            static_cast<int16_t>(leaf.x),
            static_cast<int16_t>(leaf.y),
            static_cast<int16_t>(leaf.w),
            static_cast<int16_t>(leaf.h)
        };
        // NaNs inside a rectangle are excluded from the average;
        // if a rectangle has no finite samples → NaN is written.
        ld.mainMean = static_cast<float>(mainTables.mean(leaf.x, leaf.y, leaf.w, leaf.h));
        ld.dMean = static_cast<float>(dTables.mean(leaf.x, leaf.y, leaf.w, leaf.h));
        ld.aMean = static_cast<float>(aTables.mean(leaf.x, leaf.y, leaf.w, leaf.h));
        ld.iMean = static_cast<float>(iTables.mean(leaf.x, leaf.y, leaf.w, leaf.h));
        result.push_back(ld);
    }
    return result;
}

inline std::vector<float> reconstructImage(
    const std::vector<LeafData>& leaves,
    int width,
    int height)
{
    std::vector<float> image(static_cast<size_t>(width) * height, 0.f);
    for (const auto& leaf : leaves) {
        for (int y = leaf.rect.y; y < leaf.rect.y + leaf.rect.h; ++y) {
            for (int x = leaf.rect.x; x < leaf.rect.x + leaf.rect.w; ++x) {
                image[static_cast<size_t>(y) * width + x] = leaf.mainMean;
            }
        }
    }
    return image;
}
