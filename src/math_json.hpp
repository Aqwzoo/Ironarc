#pragma once

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <string>
#include <variant>
#include <vector>

namespace ia {

constexpr float PI_F = 3.14159265358979323846f;
constexpr float TAU_F = 6.28318530717958647692f;
constexpr float EPS = 1e-6f;

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;
};

inline Vec2 v2add(Vec2 a, Vec2 b) { return {a.x + b.x, a.y + b.y}; }
inline Vec2 v2sub(Vec2 a, Vec2 b) { return {a.x - b.x, a.y - b.y}; }
inline Vec2 v2mul(Vec2 a, float s) { return {a.x * s, a.y * s}; }
inline Vec2 v2neg(Vec2 a) { return {-a.x, -a.y}; }
inline float v2dot(Vec2 a, Vec2 b) { return a.x * b.x + a.y * b.y; }
inline float v2cross(Vec2 a, Vec2 b) { return a.x * b.y - a.y * b.x; }
inline float v2lenSq(Vec2 a) { return a.x * a.x + a.y * a.y; }
inline float v2len(Vec2 a) { return std::sqrt(v2lenSq(a)); }
inline float v2dist(Vec2 a, Vec2 b) { return v2len(v2sub(a, b)); }
inline Vec2 v2perp(Vec2 a) { return {-a.y, a.x}; }

inline Vec2 v2norm(Vec2 a, Vec2 fallback = {1.0f, 0.0f}) {
    float l = v2len(a);
    return (l > EPS) ? Vec2{a.x / l, a.y / l} : fallback;
}

inline Vec2 v2lerp(Vec2 a, Vec2 b, float t) {
    return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t};
}

inline Vec2 v2fromAngle(float rad) { return {std::cos(rad), std::sin(rad)}; }
inline float v2angle(Vec2 v) { return std::atan2(v.y, v.x); }

inline float clampf(float v, float lo, float hi) {
    return std::max(lo, std::min(hi, v));
}

inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }

inline float wrapAngle(float a) {
    while (a > PI_F) a -= TAU_F;
    while (a < -PI_F) a += TAU_F;
    return a;
}

inline float angleDiff(float from, float to) { return wrapAngle(to - from); }

inline Vec2 v2clampLen(Vec2 v, float maxLen) {
    float lsq = v2lenSq(v);
    if (lsq <= maxLen * maxLen || lsq <= EPS) return v;
    float s = maxLen / std::sqrt(lsq);
    return {v.x * s, v.y * s};
}

inline float smoothstepf(float edge0, float edge1, float x) {
    float t = clampf((x - edge0) / std::max(EPS, edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

// Fast deterministic PRNG (xorshift32) for consistent visual sparks & AI variance
struct Rng {
    uint32_t state = 0x9E3779B9u;
    explicit Rng(uint32_t seed = 0xC0FFEE42u) : state(seed ? seed : 1u) {}

    uint32_t nextU32() {
        uint32_t x = state;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        state = x;
        return x;
    }

    float unit() { return static_cast<float>(nextU32() & 0x00FFFFFFu) / static_cast<float>(0x01000000u); }
    float range(float lo, float hi) { return lo + (hi - lo) * unit(); }
};

// Exact segment-vs-segment closest point solver (Ericson, Real-Time Collision Detection 5.1.9)
struct SegHit {
    float s = 0.0f;       // [0..1] param along segment 1
    float t = 0.0f;       // [0..1] param along segment 2
    Vec2 c1{};            // closest point on segment 1
    Vec2 c2{};            // closest point on segment 2
    Vec2 normal{1, 0};    // unit vector pointing from seg1 -> seg2
    float dist = 0.0f;
};

inline SegHit closestPointsSegments(Vec2 p1, Vec2 q1, Vec2 p2, Vec2 q2) {
    SegHit out{};
    Vec2 d1 = v2sub(q1, p1);
    Vec2 d2 = v2sub(q2, p2);
    Vec2 r = v2sub(p1, p2);
    float a = v2dot(d1, d1);
    float e = v2dot(d2, d2);
    float f = v2dot(d2, r);
    float s = 0.0f;
    float t = 0.0f;

    if (a <= 1e-8f && e <= 1e-8f) {
        s = t = 0.0f;
    } else if (a <= 1e-8f) {
        s = 0.0f;
        t = clampf(f / e, 0.0f, 1.0f);
    } else {
        float c = v2dot(d1, r);
        if (e <= 1e-8f) {
            t = 0.0f;
            s = clampf(-c / a, 0.0f, 1.0f);
        } else {
            float b = v2dot(d1, d2);
            float denom = a * e - b * b;
            if (denom > 1e-8f) {
                s = clampf((b * f - c * e) / denom, 0.0f, 1.0f);
            } else {
                s = 0.0f;
            }
            t = (b * s + f) / e;
            if (t < 0.0f) {
                t = 0.0f;
                s = clampf(-c / a, 0.0f, 1.0f);
            } else if (t > 1.0f) {
                t = 1.0f;
                s = clampf((b - c) / a, 0.0f, 1.0f);
            }
        }
    }

    out.s = s;
    out.t = t;
    out.c1 = v2add(p1, v2mul(d1, s));
    out.c2 = v2add(p2, v2mul(d2, t));
    Vec2 diff = v2sub(out.c2, out.c1);
    out.dist = v2len(diff);
    out.normal = (out.dist > EPS) ? v2mul(diff, 1.0f / out.dist) : v2perp(v2norm(d1));
    return out;
}

// Minimal self-contained RFC-8259-subset JSON parser (no external headers required)
struct JsonValue {
    using Array = std::vector<JsonValue>;
    using Object = std::map<std::string, JsonValue>;
    std::variant<std::nullptr_t, bool, double, std::string, Array, Object> data = nullptr;

    bool isNull() const { return std::holds_alternative<std::nullptr_t>(data); }
    bool isBool() const { return std::holds_alternative<bool>(data); }
    bool isNum() const { return std::holds_alternative<double>(data); }
    bool isStr() const { return std::holds_alternative<std::string>(data); }
    bool isArr() const { return std::holds_alternative<Array>(data); }
    bool isObj() const { return std::holds_alternative<Object>(data); }

    bool asBool(bool def = false) const { return isBool() ? std::get<bool>(data) : def; }
    float asFloat(float def = 0.0f) const { return isNum() ? static_cast<float>(std::get<double>(data)) : def; }
    int asInt(int def = 0) const { return isNum() ? static_cast<int>(std::lround(std::get<double>(data))) : def; }
    std::string asStr(const std::string& def = "") const { return isStr() ? std::get<std::string>(data) : def; }

    const JsonValue& at(const std::string& key) const {
        static const JsonValue kNull{};
        if (!isObj()) return kNull;
        const auto& obj = std::get<Object>(data);
        auto it = obj.find(key);
        return (it != obj.end()) ? it->second : kNull;
    }

    const Array& arr() const {
        static const Array kEmpty{};
        return isArr() ? std::get<Array>(data) : kEmpty;
    }
};

class JsonParser {
public:
    explicit JsonParser(const std::string& src) : src_(src) {}

    bool parse(JsonValue& out, std::string& err) {
        pos_ = 0;
        skipWs();
        if (!parseValue(out, err)) return false;
        skipWs();
        if (pos_ != src_.size()) {
            err = "Unexpected trailing content at byte " + std::to_string(pos_);
            return false;
        }
        return true;
    }

private:
    const std::string& src_;
    size_t pos_ = 0;

    void skipWs() {
        while (pos_ < src_.size() && std::isspace(static_cast<unsigned char>(src_[pos_]))) {
            ++pos_;
        }
    }

    bool match(const char* lit) {
        size_t len = std::char_traits<char>::length(lit);
        if (src_.compare(pos_, len, lit) == 0) {
            pos_ += len;
            return true;
        }
        return false;
    }

    bool parseValue(JsonValue& out, std::string& err) {
        skipWs();
        if (pos_ >= src_.size()) {
            err = "Unexpected end of JSON input";
            return false;
        }
        char c = src_[pos_];
        if (c == '{') return parseObject(out, err);
        if (c == '[') return parseArray(out, err);
        if (c == '"') {
            std::string s;
            if (!parseString(s, err)) return false;
            out.data = std::move(s);
            return true;
        }
        if (c == 't' && match("true")) { out.data = true; return true; }
        if (c == 'f' && match("false")) { out.data = false; return true; }
        if (c == 'n' && match("null")) { out.data = nullptr; return true; }
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) return parseNumber(out, err);
        err = std::string("Unexpected token '") + c + "' at byte " + std::to_string(pos_);
        return false;
    }

    bool parseString(std::string& out, std::string& err) {
        if (pos_ >= src_.size() || src_[pos_] != '"') {
            err = "Expected '\"' at byte " + std::to_string(pos_);
            return false;
        }
        ++pos_;
        out.clear();
        while (pos_ < src_.size()) {
            char c = src_[pos_++];
            if (c == '"') return true;
            if (c == '\\') {
                if (pos_ >= src_.size()) {
                    err = "Unterminated escape sequence";
                    return false;
                }
                char e = src_[pos_++];
                switch (e) {
                    case '"': out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/': out.push_back('/'); break;
                    case 'b': out.push_back('\b'); break;
                    case 'f': out.push_back('\f'); break;
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    default: out.push_back(e); break;
                }
            } else {
                out.push_back(c);
            }
        }
        err = "Unterminated string literal";
        return false;
    }

    bool parseNumber(JsonValue& out, std::string& err) {
        const char* start = src_.c_str() + pos_;
        char* endPtr = nullptr;
        double val = std::strtod(start, &endPtr);
        if (endPtr == start) {
            err = "Invalid number at byte " + std::to_string(pos_);
            return false;
        }
        pos_ = static_cast<size_t>(endPtr - src_.c_str());
        out.data = val;
        return true;
    }

    bool parseArray(JsonValue& out, std::string& err) {
        ++pos_; // skip '['
        JsonValue::Array arr;
        skipWs();
        if (pos_ < src_.size() && src_[pos_] == ']') {
            ++pos_;
            out.data = std::move(arr);
            return true;
        }
        while (pos_ < src_.size()) {
            JsonValue elem;
            if (!parseValue(elem, err)) return false;
            arr.push_back(std::move(elem));
            skipWs();
            if (pos_ < src_.size() && src_[pos_] == ',') {
                ++pos_;
                continue;
            }
            if (pos_ < src_.size() && src_[pos_] == ']') {
                ++pos_;
                out.data = std::move(arr);
                return true;
            }
            err = "Expected ',' or ']' in array at byte " + std::to_string(pos_);
            return false;
        }
        err = "Unterminated array";
        return false;
    }

    bool parseObject(JsonValue& out, std::string& err) {
        ++pos_; // skip '{'
        JsonValue::Object obj;
        skipWs();
        if (pos_ < src_.size() && src_[pos_] == '}') {
            ++pos_;
            out.data = std::move(obj);
            return true;
        }
        while (pos_ < src_.size()) {
            skipWs();
            std::string key;
            if (!parseString(key, err)) return false;
            skipWs();
            if (pos_ >= src_.size() || src_[pos_] != ':') {
                err = "Expected ':' after object key at byte " + std::to_string(pos_);
                return false;
            }
            ++pos_;
            JsonValue val;
            if (!parseValue(val, err)) return false;
            obj.insert_or_assign(std::move(key), std::move(val));
            skipWs();
            if (pos_ < src_.size() && src_[pos_] == ',') {
                ++pos_;
                continue;
            }
            if (pos_ < src_.size() && src_[pos_] == '}') {
                ++pos_;
                out.data = std::move(obj);
                return true;
            }
            err = "Expected ',' or '}' in object at byte " + std::to_string(pos_);
            return false;
        }
        err = "Unterminated object";
        return false;
    }
};

} // namespace ia
