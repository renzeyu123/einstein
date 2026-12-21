#include "proto/json.hpp"

#include <cstdlib>
#include <cmath>

namespace proto {

namespace {

// 递归下降解析器的游标
struct Parser {
    const char* s = nullptr;
    int pos = 0;
    int len = 0;
    std::string err;

    bool eof() const { return pos >= len; }
    char cur() const { return eof() ? '\0' : s[pos]; }

    void skipWs() {
        while (!eof()) {
            char c = s[pos];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') ++pos;
            else break;
        }
    }

    bool fail(const std::string& msg) {
        if (err.empty()) {
            err = msg + " (位置 " + std::to_string(pos) + ")";
        }
        return false;
    }
};

bool parseValue(Parser& p, JValue& out);

// ---------------- 字符串 ----------------
// 处理 \" \\ \/ \b \f \n \r \t \uXXXX
bool parseString(Parser& p, std::string& out) {
    if (p.cur() != '"') return p.fail("期望字符串起始的引号");
    ++p.pos;

    out.clear();
    while (!p.eof()) {
        char c = p.s[p.pos];
        if (c == '"') { ++p.pos; return true; }

        if (c != '\\') {
            // 普通字符：直接拷贝。
            // 注意 UTF-8 多字节字符也是逐字节拷贝，无需解码。
            out.push_back(c);
            ++p.pos;
            continue;
        }

        // 转义
        ++p.pos;
        if (p.eof()) return p.fail("字符串转义在结尾处截断");
        char e = p.s[p.pos];
        switch (e) {
            case '"':  out.push_back('"');  ++p.pos; break;
            case '\\': out.push_back('\\'); ++p.pos; break;
            case '/':  out.push_back('/');  ++p.pos; break;
            case 'b':  out.push_back('\b'); ++p.pos; break;
            case 'f':  out.push_back('\f'); ++p.pos; break;
            case 'n':  out.push_back('\n'); ++p.pos; break;
            case 'r':  out.push_back('\r'); ++p.pos; break;
            case 't':  out.push_back('\t'); ++p.pos; break;
            case 'u': {
                // \uXXXX：转成 UTF-8。协议里实际用不到，但实现完整更安全。
                if (p.pos + 4 >= p.len) return p.fail("\\u 转义长度不足");
                unsigned int cp = 0;
                for (int i = 1; i <= 4; ++i) {
                    char h = p.s[p.pos + i];
                    unsigned int d;
                    if (h >= '0' && h <= '9')      d = (unsigned int)(h - '0');
                    else if (h >= 'a' && h <= 'f') d = (unsigned int)(h - 'a' + 10);
                    else if (h >= 'A' && h <= 'F') d = (unsigned int)(h - 'A' + 10);
                    else return p.fail("\\u 转义含非法十六进制字符");
                    cp = cp * 16 + d;
                }
                p.pos += 5;

                // UTF-8 编码
                if (cp < 0x80) {
                    out.push_back((char)cp);
                } else if (cp < 0x800) {
                    out.push_back((char)(0xC0 | (cp >> 6)));
                    out.push_back((char)(0x80 | (cp & 0x3F)));
                } else {
                    out.push_back((char)(0xE0 | (cp >> 12)));
                    out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
                    out.push_back((char)(0x80 | (cp & 0x3F)));
                }
                break;
            }
            default:
                return p.fail(std::string("未知转义 \\") + e);
        }
    }
    return p.fail("字符串未闭合");
}

// ---------------- 数字 ----------------
bool parseNumber(Parser& p, double& out) {
    int start = p.pos;
    if (p.cur() == '-') ++p.pos;

    bool anyDigit = false;
    while (!p.eof() && p.s[p.pos] >= '0' && p.s[p.pos] <= '9') { ++p.pos; anyDigit = true; }

    if (!p.eof() && p.s[p.pos] == '.') {
        ++p.pos;
        while (!p.eof() && p.s[p.pos] >= '0' && p.s[p.pos] <= '9') { ++p.pos; anyDigit = true; }
    }

    if (!anyDigit) return p.fail("期望数字");

    if (!p.eof() && (p.s[p.pos] == 'e' || p.s[p.pos] == 'E')) {
        ++p.pos;
        if (!p.eof() && (p.s[p.pos] == '+' || p.s[p.pos] == '-')) ++p.pos;
        bool expDigit = false;
        while (!p.eof() && p.s[p.pos] >= '0' && p.s[p.pos] <= '9') { ++p.pos; expDigit = true; }
        if (!expDigit) return p.fail("科学计数部分缺少数字");
    }

    std::string tmp(p.s + start, p.pos - start);
    out = std::strtod(tmp.c_str(), nullptr);
    return true;
}

// ---------------- 对象 / 数组 ----------------
bool parseArray(Parser& p, JValue& out) {
    out.type = JType::Arr;
    ++p.pos;                    // 吃掉 '['
    p.skipWs();

    if (p.cur() == ']') { ++p.pos; return true; }

    while (true) {
        JValue item;
        if (!parseValue(p, item)) return false;
        out.arr.push_back(std::move(item));

        p.skipWs();
        if (p.cur() == ',') { ++p.pos; p.skipWs(); continue; }
        if (p.cur() == ']') { ++p.pos; return true; }
        return p.fail("数组中期望 ',' 或 ']'");
    }
}

bool parseObject(Parser& p, JValue& out) {
    out.type = JType::Obj;
    ++p.pos;                    // 吃掉 '{'
    p.skipWs();

    if (p.cur() == '}') { ++p.pos; return true; }

    while (true) {
        std::string key;
        if (!parseString(p, key)) return false;

        p.skipWs();
        if (p.cur() != ':') return p.fail("对象中期望 ':'");
        ++p.pos;
        p.skipWs();

        JValue val;
        if (!parseValue(p, val)) return false;
        out.obj.emplace_back(std::move(key), std::move(val));

        p.skipWs();
        if (p.cur() == ',') { ++p.pos; p.skipWs(); continue; }
        if (p.cur() == '}') { ++p.pos; return true; }
        return p.fail("对象中期望 ',' 或 '}'");
    }
}

// ---------------- 值分发 ----------------
bool parseValue(Parser& p, JValue& out) {
    p.skipWs();
    if (p.eof()) return p.fail("意外的输入结尾");

    char c = p.cur();
    switch (c) {
        case '{': return parseObject(p, out);
        case '[': return parseArray(p, out);
        case '"': {
            out.type = JType::Str;
            return parseString(p, out.str);
        }
        case 't':
            if (p.len - p.pos >= 4 && std::string(p.s + p.pos, 4) == "true") {
                p.pos += 4;
                out.type = JType::Bool;
                out.b = true;
                return true;
            }
            return p.fail("非法字面量（期望 true）");
        case 'f':
            if (p.len - p.pos >= 5 && std::string(p.s + p.pos, 5) == "false") {
                p.pos += 5;
                out.type = JType::Bool;
                out.b = false;
                return true;
            }
            return p.fail("非法字面量（期望 false）");
        case 'n':
            if (p.len - p.pos >= 4 && std::string(p.s + p.pos, 4) == "null") {
                p.pos += 4;
                out.type = JType::Null;
                return true;
            }
            return p.fail("非法字面量（期望 null）");
        default:
            out.type = JType::Num;
            return parseNumber(p, out.num);
    }
}

}  // namespace

// ---------------- 对外接口 ----------------

int JValue::asInt(int def) const {
    if (type != JType::Num) return def;
    return (int)(num < 0 ? num - 0.5 : num + 0.5);   // 四舍五入
}

bool parseJson(const std::string& text, JValue& out, std::string& err) {
    Parser p;
    p.s = text.c_str();
    p.len = (int)text.size();
    p.pos = 0;

    out = JValue();
    if (!parseValue(p, out)) {
        err = p.err;
        return false;
    }

    p.skipWs();
    if (!p.eof()) {
        err = "JSON 之后有多余内容 (位置 " + std::to_string(p.pos) + ")";
        return false;
    }
    return true;
}

const JValue* getMember(const JValue& v, const char* key) {
    if (v.type != JType::Obj) return nullptr;
    for (const auto& kv : v.obj) {
        if (kv.first == key) return &kv.second;
    }
    return nullptr;
}

const JValue* getIndex(const JValue& v, int i) {
    if (v.type != JType::Arr) return nullptr;
    if (i < 0 || i >= (int)v.arr.size()) return nullptr;
    return &v.arr[(size_t)i];
}

int arraySize(const JValue& v) {
    return (v.type == JType::Arr) ? (int)v.arr.size() : 0;
}

int getInt(const JValue& obj, const char* key, int def) {
    const JValue* v = getMember(obj, key);
    if (!v) return def;
    return v->asInt(def);
}

std::string getStr(const JValue& obj, const char* key, const char* def) {
    const JValue* v = getMember(obj, key);
    if (!v || v->type != JType::Str) return std::string(def);
    return v->str;
}

}
