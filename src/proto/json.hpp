#pragma once
// 极简 JSON 解析器：只覆盖 Botzone 协议用到的子集。
//
// 为什么自己写：
//   Botzone 上不保证有 nlohmann/json 之类的第三方库；
//   而协议用到的 JSON 结构非常固定（对象、数组、字符串、数字），
//   手写一个递归下降解析器约 200 行，编译零依赖，出错也好排查。
//
// 支持的语法：
//   对象 { "key": value, ... }
//   数组 [ value, ... ]
//   字符串 "..."（含 \" \\ \/ \b \f \n \r \t \uXXXX 转义）
//   数字（整数/小数/科学计数）
//   true / false / null
//
// 不支持（协议里用不到）：
//   注释、尾随逗号、单引号字符串

#include <string>
#include <vector>
#include <utility>

namespace proto {

enum class JType { Null, Bool, Num, Str, Arr, Obj };

struct JValue {
    JType type = JType::Null;

    bool        b = false;                  // Bool
    double      num = 0.0;                  // Num
    std::string str;                        // Str

    std::vector<JValue> arr;                              // Arr
    std::vector<std::pair<std::string, JValue>> obj;      // Obj

    // 便捷访问
    int  asInt(int def = 0) const;
    bool isNull() const { return type == JType::Null; }
};

// 解析一段文本。失败返回 false，err 写原因。
bool parseJson(const std::string& text, JValue& out, std::string& err);

// 取对象成员。不存在返回 nullptr。
const JValue* getMember(const JValue& v, const char* key);

// 取数组第 i 个元素。越界返回 nullptr。
const JValue* getIndex(const JValue& v, int i);

// 取数组长度（非数组返回 0）
int arraySize(const JValue& v);

// 便捷读取
int         getInt(const JValue& obj, const char* key, int def = 0);
std::string getStr(const JValue& obj, const char* key, const char* def = "");

}
