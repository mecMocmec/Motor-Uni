#include "Engine/Json.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace Engine
{
namespace
{
const Json kNullJson;
const std::string kEmptyString;

void AppendEscaped(std::string& out, const std::string& text)
{
    out += '"';
    for (const char c : text)
    {
        switch (c)
        {
        case '"':
            out += "\\\"";
            break;
        case '\\':
            out += "\\\\";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\r':
            out += "\\r";
            break;
        case '\t':
            out += "\\t";
            break;
        default:
            if (static_cast<unsigned char>(c) < 0x20)
            {
                char buffer[8];
                std::snprintf(buffer, sizeof(buffer), "\\u%04x", static_cast<unsigned int>(static_cast<unsigned char>(c)));
                out += buffer;
            }
            else
            {
                out += c;
            }
        }
    }
    out += '"';
}

void AppendNumber(std::string& out, double value)
{
    char buffer[48];
    if (std::floor(value) == value && std::fabs(value) < 1.0e15)
    {
        std::snprintf(buffer, sizeof(buffer), "%lld", static_cast<long long>(value));
    }
    else
    {
        std::snprintf(buffer, sizeof(buffer), "%.9g", value);
    }
    out += buffer;
}

class Parser
{
public:
    explicit Parser(const std::string& text) : m_text(text) {}

    bool ParseDocument(Json& out, std::string& error)
    {
        SkipWhitespace();
        if (!ParseValue(out))
        {
            error = m_error;
            return false;
        }
        SkipWhitespace();
        if (m_position != m_text.size())
        {
            error = "unexpected trailing characters";
            return false;
        }
        return true;
    }

private:
    bool Fail(const char* message)
    {
        m_error = std::string(message) + " at offset " + std::to_string(m_position);
        return false;
    }

    void SkipWhitespace()
    {
        while (m_position < m_text.size() && (m_text[m_position] == ' ' || m_text[m_position] == '\n' || m_text[m_position] == '\r' || m_text[m_position] == '\t'))
        {
            ++m_position;
        }
    }

    bool Match(const char* word)
    {
        const std::string text(word);
        if (m_text.compare(m_position, text.size(), text) == 0)
        {
            m_position += text.size();
            return true;
        }
        return false;
    }

    bool ParseValue(Json& out)
    {
        if (m_position >= m_text.size())
        {
            return Fail("unexpected end of input");
        }
        const char c = m_text[m_position];
        if (c == '{')
        {
            return ParseObject(out);
        }
        if (c == '[')
        {
            return ParseArray(out);
        }
        if (c == '"')
        {
            std::string text;
            if (!ParseString(text))
            {
                return false;
            }
            out = Json(std::move(text));
            return true;
        }
        if (c == 't' && Match("true"))
        {
            out = Json(true);
            return true;
        }
        if (c == 'f' && Match("false"))
        {
            out = Json(false);
            return true;
        }
        if (c == 'n' && Match("null"))
        {
            out = Json();
            return true;
        }
        return ParseNumber(out);
    }

    bool ParseNumber(Json& out)
    {
        const char* start = m_text.c_str() + m_position;
        char* end = nullptr;
        const double value = std::strtod(start, &end);
        if (end == start)
        {
            return Fail("invalid value");
        }
        m_position += static_cast<std::size_t>(end - start);
        out = Json(value);
        return true;
    }

    static void AppendUtf8(std::string& out, unsigned int codePoint)
    {
        if (codePoint < 0x80)
        {
            out += static_cast<char>(codePoint);
        }
        else if (codePoint < 0x800)
        {
            out += static_cast<char>(0xC0 | (codePoint >> 6));
            out += static_cast<char>(0x80 | (codePoint & 0x3F));
        }
        else
        {
            out += static_cast<char>(0xE0 | (codePoint >> 12));
            out += static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (codePoint & 0x3F));
        }
    }

    bool ParseString(std::string& out)
    {
        ++m_position;
        while (m_position < m_text.size())
        {
            const char c = m_text[m_position++];
            if (c == '"')
            {
                return true;
            }
            if (c != '\\')
            {
                out += c;
                continue;
            }
            if (m_position >= m_text.size())
            {
                break;
            }
            const char escape = m_text[m_position++];
            switch (escape)
            {
            case '"':
                out += '"';
                break;
            case '\\':
                out += '\\';
                break;
            case '/':
                out += '/';
                break;
            case 'n':
                out += '\n';
                break;
            case 'r':
                out += '\r';
                break;
            case 't':
                out += '\t';
                break;
            case 'b':
                out += '\b';
                break;
            case 'f':
                out += '\f';
                break;
            case 'u':
            {
                if (m_position + 4 > m_text.size())
                {
                    return Fail("invalid unicode escape");
                }
                const unsigned int codePoint = static_cast<unsigned int>(std::strtoul(m_text.substr(m_position, 4).c_str(), nullptr, 16));
                m_position += 4;
                AppendUtf8(out, codePoint);
                break;
            }
            default:
                return Fail("invalid escape");
            }
        }
        return Fail("unterminated string");
    }

    bool ParseArray(Json& out)
    {
        out = Json::MakeArray();
        ++m_position;
        SkipWhitespace();
        if (m_position < m_text.size() && m_text[m_position] == ']')
        {
            ++m_position;
            return true;
        }
        while (true)
        {
            SkipWhitespace();
            Json value;
            if (!ParseValue(value))
            {
                return false;
            }
            out.Push(std::move(value));
            SkipWhitespace();
            if (m_position < m_text.size() && m_text[m_position] == ',')
            {
                ++m_position;
                continue;
            }
            if (m_position < m_text.size() && m_text[m_position] == ']')
            {
                ++m_position;
                return true;
            }
            return Fail("expected ',' or ']'");
        }
    }

    bool ParseObject(Json& out)
    {
        out = Json::MakeObject();
        ++m_position;
        SkipWhitespace();
        if (m_position < m_text.size() && m_text[m_position] == '}')
        {
            ++m_position;
            return true;
        }
        while (true)
        {
            SkipWhitespace();
            if (m_position >= m_text.size() || m_text[m_position] != '"')
            {
                return Fail("expected a string key");
            }
            std::string key;
            if (!ParseString(key))
            {
                return false;
            }
            SkipWhitespace();
            if (m_position >= m_text.size() || m_text[m_position] != ':')
            {
                return Fail("expected ':'");
            }
            ++m_position;
            SkipWhitespace();
            Json value;
            if (!ParseValue(value))
            {
                return false;
            }
            out.Set(key, std::move(value));
            SkipWhitespace();
            if (m_position < m_text.size() && m_text[m_position] == ',')
            {
                ++m_position;
                continue;
            }
            if (m_position < m_text.size() && m_text[m_position] == '}')
            {
                ++m_position;
                return true;
            }
            return Fail("expected ',' or '}'");
        }
    }

    const std::string& m_text;
    std::size_t m_position = 0;
    std::string m_error;
};
}

Json Json::MakeArray()
{
    Json json;
    json.m_type = Type::Array;
    return json;
}

Json Json::MakeObject()
{
    Json json;
    json.m_type = Type::Object;
    return json;
}

const std::string& Json::AsString() const
{
    return m_type == Type::String ? m_string : kEmptyString;
}

Json& Json::Set(const std::string& key, Json value)
{
    if (m_type != Type::Object)
    {
        *this = MakeObject();
    }
    for (std::size_t i = 0; i < m_keys.size(); ++i)
    {
        if (m_keys[i] == key)
        {
            m_values[i] = std::move(value);
            return m_values[i];
        }
    }
    m_keys.push_back(key);
    m_values.push_back(std::move(value));
    return m_values.back();
}

bool Json::Has(const std::string& key) const
{
    for (const std::string& existing : m_keys)
    {
        if (existing == key)
        {
            return true;
        }
    }
    return false;
}

const Json& Json::At(const std::string& key) const
{
    for (std::size_t i = 0; i < m_keys.size(); ++i)
    {
        if (m_keys[i] == key)
        {
            return m_values[i];
        }
    }
    return kNullJson;
}

Json& Json::Push(Json value)
{
    if (m_type != Type::Array)
    {
        *this = MakeArray();
    }
    m_values.push_back(std::move(value));
    return m_values.back();
}

const Json& Json::Item(std::size_t index) const
{
    return index < m_values.size() ? m_values[index] : kNullJson;
}

std::size_t Json::Size() const
{
    return m_values.size();
}

void Json::DumpTo(std::string& out, int indent, int depth) const
{
    const std::string padding(static_cast<std::size_t>((depth + 1) * indent), ' ');
    const std::string closing(static_cast<std::size_t>(depth * indent), ' ');

    switch (m_type)
    {
    case Type::Null:
        out += "null";
        break;
    case Type::Bool:
        out += m_bool ? "true" : "false";
        break;
    case Type::Number:
        AppendNumber(out, m_number);
        break;
    case Type::String:
        AppendEscaped(out, m_string);
        break;
    case Type::Array:
    {
        if (m_values.empty())
        {
            out += "[]";
            break;
        }
        bool scalars = true;
        for (const Json& value : m_values)
        {
            scalars = scalars && value.m_type != Type::Array && value.m_type != Type::Object;
        }
        if (scalars)
        {
            out += '[';
            for (std::size_t i = 0; i < m_values.size(); ++i)
            {
                out += i > 0 ? ", " : "";
                m_values[i].DumpTo(out, indent, depth + 1);
            }
            out += ']';
            break;
        }
        out += "[\n";
        for (std::size_t i = 0; i < m_values.size(); ++i)
        {
            out += padding;
            m_values[i].DumpTo(out, indent, depth + 1);
            out += i + 1 < m_values.size() ? ",\n" : "\n";
        }
        out += closing + "]";
        break;
    }
    case Type::Object:
    {
        if (m_keys.empty())
        {
            out += "{}";
            break;
        }
        out += "{\n";
        for (std::size_t i = 0; i < m_keys.size(); ++i)
        {
            out += padding;
            AppendEscaped(out, m_keys[i]);
            out += ": ";
            m_values[i].DumpTo(out, indent, depth + 1);
            out += i + 1 < m_keys.size() ? ",\n" : "\n";
        }
        out += closing + "}";
        break;
    }
    }
}

std::string Json::Dump(int indent) const
{
    std::string out;
    DumpTo(out, indent, 0);
    return out;
}

bool Json::Parse(const std::string& text, Json& out, std::string& error)
{
    Parser parser(text);
    return parser.ParseDocument(out, error);
}
}
