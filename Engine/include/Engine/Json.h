#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace Engine
{
class Json
{
public:
    enum class Type
    {
        Null,
        Bool,
        Number,
        String,
        Array,
        Object
    };

    Json() = default;
    Json(bool value) : m_type(Type::Bool), m_bool(value) {}
    Json(int value) : m_type(Type::Number), m_number(value) {}
    Json(unsigned int value) : m_type(Type::Number), m_number(value) {}
    Json(float value) : m_type(Type::Number), m_number(value) {}
    Json(double value) : m_type(Type::Number), m_number(value) {}
    Json(const char* value) : m_type(Type::String), m_string(value) {}
    Json(std::string value) : m_type(Type::String), m_string(std::move(value)) {}

    static Json MakeArray();
    static Json MakeObject();

    Type GetType() const { return m_type; }
    bool IsNull() const { return m_type == Type::Null; }
    bool IsArray() const { return m_type == Type::Array; }
    bool IsObject() const { return m_type == Type::Object; }
    bool IsString() const { return m_type == Type::String; }
    bool IsNumber() const { return m_type == Type::Number; }

    bool AsBool(bool fallback = false) const { return m_type == Type::Bool ? m_bool : fallback; }
    double AsNumber(double fallback = 0.0) const { return m_type == Type::Number ? m_number : fallback; }
    float AsFloat(float fallback = 0.0f) const { return m_type == Type::Number ? static_cast<float>(m_number) : fallback; }
    int AsInt(int fallback = 0) const { return m_type == Type::Number ? static_cast<int>(m_number) : fallback; }
    std::uint32_t AsUint(std::uint32_t fallback = 0) const { return m_type == Type::Number ? static_cast<std::uint32_t>(m_number) : fallback; }
    const std::string& AsString() const;

    Json& Set(const std::string& key, Json value);
    bool Has(const std::string& key) const;
    const Json& At(const std::string& key) const;
    const std::vector<std::string>& Keys() const { return m_keys; }

    Json& Push(Json value);
    const Json& Item(std::size_t index) const;
    std::size_t Size() const;

    std::string Dump(int indent = 2) const;
    static bool Parse(const std::string& text, Json& out, std::string& error);

private:
    void DumpTo(std::string& out, int indent, int depth) const;

    Type m_type = Type::Null;
    bool m_bool = false;
    double m_number = 0.0;
    std::string m_string;
    std::vector<Json> m_values;
    std::vector<std::string> m_keys;
};
}
