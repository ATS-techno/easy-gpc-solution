// gpcpp_json.h — minimal JSON reader/writer for the gpcpp JSON API (header-only).
// Supports: null, true/false, numbers, strings (with \u escapes), arrays, objects.
#ifndef GPCPP_JSON_H
#define GPCPP_JSON_H

#include <cmath>
#include <cstdio>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace gpcjson {

struct Value;
using ValuePtr = std::shared_ptr<Value>;

struct Value {
    enum Type { Null, Bool, Num, Str, Arr, Obj };
    Type type = Null;
    bool b = false;
    double num = 0.0;
    std::string str;
    std::vector<ValuePtr> arr;
    std::map<std::string, ValuePtr> obj;

    bool isNull() const { return type == Null; }
    bool has(const std::string& k) const { return type == Obj && obj.count(k) > 0; }
    const ValuePtr& at(const std::string& k) const {
        static ValuePtr nullV = std::make_shared<Value>();
        auto it = obj.find(k);
        return it == obj.end() ? nullV : it->second;
    }
    double asNum(double def = 0.0) const { return type == Num ? num : (type == Bool ? (b ? 1 : 0) : def); }
    std::string asStr(const std::string& def = "") const { return type == Str ? str : def; }
    const std::vector<ValuePtr>& asArr() const { return arr; }
};

inline void writeEscaped(std::string& out, const std::string& s) {
    out.push_back('"');
    for (char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default: out.push_back(c);
        }
    }
    out.push_back('"');
}

// ---------- writer ----------
inline std::string numToStr(double v) {
    if (!std::isfinite(v)) return "null";
    char buf[40];
    std::snprintf(buf, sizeof(buf), "%.17g", v);
    return buf;
}
inline void writeVal(std::string& out, const ValuePtr& v, int indent, int level) {
    auto pad = [&](int l) { if (indent > 0) { out.push_back('\n'); out.append(indent * l, ' '); } };
    if (!v || v->isNull()) { out += "null"; return; }
    switch (v->type) {
        case Value::Bool: out += v->b ? "true" : "false"; break;
        case Value::Num: out += numToStr(v->num); break;
        case Value::Str: writeEscaped(out, v->str); break;
        case Value::Arr: {
            out.push_back('[');
            for (size_t i = 0; i < v->arr.size(); ++i) {
                if (i) out.push_back(',');
                pad(level + 1);
                writeVal(out, v->arr[i], indent, level + 1);
            }
            if (!v->arr.empty()) pad(level);
            out.push_back(']');
            break;
        }
        case Value::Obj: {
            out.push_back('{');
            bool first = true;
            for (const auto& kv : v->obj) {
                if (!first) out.push_back(',');
                first = false;
                pad(level + 1);
                writeEscaped(out, kv.first);
                out += indent > 0 ? ": " : ":";
                writeVal(out, kv.second, indent, level + 1);
            }
            if (!v->obj.empty()) pad(level);
            out.push_back('}');
            break;
        }
        default: out += "null";
    }
}
inline std::string dump(const ValuePtr& v, int indent = 0) {
    std::string out;
    writeVal(out, v, indent, 0);
    return out;
}

// ---------- parser ----------
struct Parser {
    const char* p;
    const char* end;
    bool ok = true;

    void skipWs() { while (p < end && (unsigned char)*p <= ' ') ++p; }
    ValuePtr parse() {
        skipWs();
        if (p >= end) { ok = false; return std::make_shared<Value>(); }
        char c = *p;
        if (c == '{') return parseObj();
        if (c == '[') return parseArr();
        if (c == '"') return parseStr();
        if (c == 't' || c == 'f') return parseBool();
        if (c == 'n') { p += 4; return std::make_shared<Value>(); }
        return parseNum();
    }
    ValuePtr parseObj() {
        auto v = std::make_shared<Value>(); v->type = Value::Obj; ++p; skipWs();
        if (p < end && *p == '}') { ++p; return v; }
        while (p < end) {
            skipWs();
            if (p >= end || *p != '"') { ok = false; return v; }
            auto k = parseStr();
            skipWs();
            if (p < end && *p == ':') ++p;
            v->obj[k->str] = parse();
            skipWs();
            if (p < end && *p == ',') { ++p; continue; }
            if (p < end && *p == '}') { ++p; break; }
            ok = false; break;
        }
        return v;
    }
    ValuePtr parseArr() {
        auto v = std::make_shared<Value>(); v->type = Value::Arr; ++p; skipWs();
        if (p < end && *p == ']') { ++p; return v; }
        while (p < end) {
            v->arr.push_back(parse());
            skipWs();
            if (p < end && *p == ',') { ++p; continue; }
            if (p < end && *p == ']') { ++p; break; }
            ok = false; break;
        }
        return v;
    }
    static void utf8(std::string& s, unsigned cp) {
        if (cp < 0x80) s.push_back((char)cp);
        else if (cp < 0x800) { s.push_back((char)(0xC0 | (cp >> 6))); s.push_back((char)(0x80 | (cp & 0x3F))); }
        else if (cp < 0x10000) { s.push_back((char)(0xE0 | (cp >> 12))); s.push_back((char)(0x80 | ((cp >> 6) & 0x3F))); s.push_back((char)(0x80 | (cp & 0x3F))); }
        else { s.push_back((char)(0xF0 | (cp >> 18))); s.push_back((char)(0x80 | ((cp >> 12) & 0x3F))); s.push_back((char)(0x80 | ((cp >> 6) & 0x3F))); s.push_back((char)(0x80 | (cp & 0x3F))); }
    }
    unsigned hex4() {
        unsigned v = 0;
        for (int i = 0; i < 4 && p < end; ++i) {
            char c = *p++;
            if (c >= '0' && c <= '9') v = v * 16 + (c - '0');
            else if (c >= 'a' && c <= 'f') v = v * 16 + (c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') v = v * 16 + (c - 'A' + 10);
        }
        return v;
    }
    ValuePtr parseStr() {
        auto v = std::make_shared<Value>(); v->type = Value::Str; ++p;
        while (p < end && *p != '"') {
            if (*p == '\\') {
                ++p;
                if (p >= end) break;
                switch (*p) {
                    case 'n': v->str.push_back('\n'); break;
                    case 'r': v->str.push_back('\r'); break;
                    case 't': v->str.push_back('\t'); break;
                    case 'b': v->str.push_back('\b'); break;
                    case 'f': v->str.push_back('\f'); break;
                    case '/': v->str.push_back('/'); break;
                    case 'u': {
                        ++p;
                        unsigned cp = hex4();
                        if (cp >= 0xD800 && cp < 0xDC00 && p + 1 < end && p[0] == '\\' && p[1] == 'u') {
                            p += 2;
                            unsigned lo = hex4();
                            cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                        }
                        utf8(v->str, cp);
                        continue; // hex4 already advanced past the escape
                    }
                    default: v->str.push_back(*p);
                }
                ++p;
            } else v->str.push_back(*p++);
        }
        if (p < end) ++p; // closing quote
        return v;
    }
    ValuePtr parseBool() {
        auto v = std::make_shared<Value>(); v->type = Value::Bool;
        v->b = (*p == 't');
        p += v->b ? 4 : 5;
        return v;
    }
    ValuePtr parseNum() {
        const char* s = p;
        while (p < end && (*p == '-' || *p == '+' || *p == 'e' || *p == 'E' || *p == '.' ||
                           (*p >= '0' && *p <= '9'))) ++p;
        auto v = std::make_shared<Value>(); v->type = Value::Num;
        v->num = std::strtod(std::string(s, p).c_str(), nullptr);
        return v;
    }
};

inline ValuePtr parse(const std::string& text) {
    Parser ps{text.data(), text.data() + text.size()};
    return ps.parse();
}

// ---------- convenience builders ----------
inline ValuePtr num(double v) { auto p = std::make_shared<Value>(); p->type = Value::Num; p->num = v; return p; }
inline ValuePtr str(const std::string& s) { auto p = std::make_shared<Value>(); p->type = Value::Str; p->str = s; return p; }
inline ValuePtr boolean(bool b) { auto p = std::make_shared<Value>(); p->type = Value::Bool; p->b = b; return p; }
inline ValuePtr arr(std::vector<ValuePtr> items = {}) { auto p = std::make_shared<Value>(); p->type = Value::Arr; p->arr = std::move(items); return p; }
inline ValuePtr obj(std::vector<std::pair<std::string, ValuePtr>> kvs = {}) {
    auto p = std::make_shared<Value>(); p->type = Value::Obj;
    for (auto& kv : kvs) p->obj[kv.first] = kv.second;
    return p;
}
inline ValuePtr pairArr(double a, double b) { return arr({num(a), num(b)}); }

} // namespace gpcjson

#endif // GPCPP_JSON_H
