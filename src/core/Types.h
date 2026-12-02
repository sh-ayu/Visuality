#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>

namespace visuality {

struct Vec {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    constexpr Vec operator+(Vec const& o) const { return {x + o.x, y + o.y, z + o.z}; }
    constexpr Vec operator-(Vec const& o) const { return {x - o.x, y - o.y, z - o.z}; }
    constexpr Vec operator*(float s) const { return {x * s, y * s, z * s}; }
    constexpr Vec& operator+=(Vec const& o) {
        x += o.x;
        y += o.y;
        z += o.z;
        return *this;
    }
};

inline constexpr float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

inline constexpr Vec cross(Vec a, Vec b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

inline float length(Vec a) { return std::sqrt(dot(a, a)); }

inline Vec normalized(Vec a) {
    float const len = length(a);
    return len > 1e-5f ? a * (1.0f / len) : Vec{0.0f, 1.0f, 0.0f};
}

class Rng {
public:
    explicit constexpr Rng(std::uint64_t seed = 0x7150a117ULL) : state_(seed ? seed : 0x9e3779b97f4a7c15ULL) {}

    std::uint64_t nextU64() {
        std::uint64_t x = state_;
        x ^= x >> 12;
        x ^= x << 25;
        x ^= x >> 27;
        state_ = x;
        return x * 0x2545F4914F6CDD1DULL;
    }

    float nextFloat() { return static_cast<float>((nextU64() >> 40) & 0xFFFFFFu) / 16777216.0f; }

    float range(float lo, float hi) { return lo + (hi - lo) * nextFloat(); }

    int nextInt(int bound) {
        if (bound <= 1) return 0;
        return static_cast<int>(nextU64() % static_cast<std::uint64_t>(bound));
    }

    bool chance(float probability) {
        if (probability <= 0.0f) return false;
        if (probability >= 1.0f) return true;
        return nextFloat() < probability;
    }

private:
    std::uint64_t state_;
};

class Cooldowns {
public:
    bool ready(std::uint64_t key, std::int64_t now, std::int64_t interval) {
        auto it = last_.find(key);
        if (it != last_.end() && now - it->second < interval) return false;
        last_[key] = now;
        return true;
    }

    void prune(std::int64_t now, std::int64_t maxAge) {
        for (auto it = last_.begin(); it != last_.end();) {
            if (now - it->second > maxAge) it = last_.erase(it);
            else ++it;
        }
    }

    void clear() { last_.clear(); }

private:
    std::unordered_map<std::uint64_t, std::int64_t> last_;
};

inline constexpr std::uint64_t blockKey(int x, int y, int z) {
    auto const ux = static_cast<std::uint64_t>(x & 0x3FFFFFF);
    auto const uz = static_cast<std::uint64_t>(z & 0x3FFFFFF);
    auto const uy = static_cast<std::uint64_t>(y & 0xFFF);
    return (ux << 38) | (uz << 12) | uy;
}

inline std::string normalizeIdentifier(std::string_view raw) {
    while (!raw.empty() && (raw.front() == ' ' || raw.front() == '\t')) raw.remove_prefix(1);
    while (!raw.empty() && (raw.back() == ' ' || raw.back() == '\t')) raw.remove_suffix(1);
    if (raw.empty()) return {};

    bool const isTag = raw.front() == '#';
    if (isTag) raw.remove_prefix(1);

    std::string out;
    out.reserve(raw.size() + 11);
    if (isTag) out.push_back('#');
    if (raw.find(':') == std::string_view::npos) out.append("minecraft:");
    for (char ch : raw) {
        if (ch >= 'A' && ch <= 'Z') out.push_back(static_cast<char>(ch - 'A' + 'a'));
        else out.push_back(ch);
    }
    return out;
}

inline std::uint32_t parseHexColor(std::string_view text, std::uint32_t fallback) {
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t')) text.remove_prefix(1);
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t')) text.remove_suffix(1);
    if (!text.empty() && text.front() == '#') text.remove_prefix(1);
    if (text.size() != 6) return fallback;
    std::uint32_t val = 0;
    for (char ch : text) {
        val <<= 4;
        if (ch >= '0' && ch <= '9') val |= static_cast<std::uint32_t>(ch - '0');
        else if (ch >= 'a' && ch <= 'f') val |= static_cast<std::uint32_t>(10 + (ch - 'a'));
        else if (ch >= 'A' && ch <= 'F') val |= static_cast<std::uint32_t>(10 + (ch - 'A'));
        else return fallback;
    }
    return val;
}

} // namespace visuality
