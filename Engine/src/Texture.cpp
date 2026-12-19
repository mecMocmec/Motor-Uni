#include "Engine/Texture.h"

#include "Engine/Log.h"
#include "Engine/ResourceStats.h"
#include "GLInclude.h"
#include "PathUtil.h"

#include <IL/il.h>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iterator>
#include <vector>

#ifndef GL_TEXTURE_MAX_ANISOTROPY
    #define GL_TEXTURE_MAX_ANISOTROPY 0x84FE
#endif
#ifndef GL_MAX_TEXTURE_MAX_ANISOTROPY
    #define GL_MAX_TEXTURE_MAX_ANISOTROPY 0x84FF
#endif

namespace Engine
{
namespace
{
std::vector<Texture*>& Registry()
{
    static std::vector<Texture*> textures;
    return textures;
}

std::string LowerExtension(const std::string& path)
{
    const std::size_t dot = path.find_last_of('.');
    if (dot == std::string::npos)
    {
        return {};
    }
    std::string extension = path.substr(dot);
    std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return extension;
}

ILenum DevilTypeFromExtension(const std::string& extension)
{
    if (extension == ".png")
    {
        return IL_PNG;
    }
    if (extension == ".dds")
    {
        return IL_DDS;
    }
    if (extension == ".jpg" || extension == ".jpeg")
    {
        return IL_JPG;
    }
    if (extension == ".tga")
    {
        return IL_TGA;
    }
    if (extension == ".bmp")
    {
        return IL_BMP;
    }
    return IL_TYPE_UNKNOWN;
}

GLint ToGl(TextureWrap wrap)
{
    switch (wrap)
    {
    case TextureWrap::MirroredRepeat:
        return GL_MIRRORED_REPEAT;
    case TextureWrap::ClampToEdge:
        return GL_CLAMP_TO_EDGE;
    case TextureWrap::ClampToBorder:
        return GL_CLAMP_TO_BORDER;
    case TextureWrap::Repeat:
    default:
        return GL_REPEAT;
    }
}

GLint ToGl(TextureMinFilter filter)
{
    switch (filter)
    {
    case TextureMinFilter::Nearest:
        return GL_NEAREST;
    case TextureMinFilter::Linear:
        return GL_LINEAR;
    case TextureMinFilter::NearestMipmapNearest:
        return GL_NEAREST_MIPMAP_NEAREST;
    case TextureMinFilter::LinearMipmapNearest:
        return GL_LINEAR_MIPMAP_NEAREST;
    case TextureMinFilter::NearestMipmapLinear:
        return GL_NEAREST_MIPMAP_LINEAR;
    case TextureMinFilter::LinearMipmapLinear:
    default:
        return GL_LINEAR_MIPMAP_LINEAR;
    }
}

GLint ToGl(TextureMagFilter filter)
{
    return filter == TextureMagFilter::Nearest ? GL_NEAREST : GL_LINEAR;
}

std::uint32_t UploadRgba(const unsigned char* pixels, int width, int height, bool pixelated)
{
    GLuint id = 0;
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, pixelated ? GL_NEAREST : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, pixelated ? GL_NEAREST : GL_LINEAR_MIPMAP_LINEAR);

    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    if (!pixelated)
    {
        glGenerateMipmap(GL_TEXTURE_2D);
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    return id;
}

std::uint64_t MipmappedBytes(int width, int height)
{
    return static_cast<std::uint64_t>(width) * static_cast<std::uint64_t>(height) * 4ull * 4ull / 3ull;
}
}

void Texture::InitLoader()
{
    ilInit();
    ilEnable(IL_ORIGIN_SET);
    ilOriginFunc(IL_ORIGIN_LOWER_LEFT);
    ENGINE_LOGF("DevIL initialised (version {})", ilGetInteger(IL_VERSION_NUM));
}

void Texture::ShutdownLoader()
{
    ilShutDown();
}

bool Texture::Decode(const std::string& utf8Path, ImageData& out)
{
    std::ifstream file(FromUtf8(utf8Path), std::ios::binary);
    if (!file)
    {
        ENGINE_LOGF("Could not open texture '{}'", utf8Path);
        return false;
    }
    const std::vector<char> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    if (bytes.empty())
    {
        ENGINE_LOGF("Texture '{}' is empty", utf8Path);
        return false;
    }

    ILuint image = 0;
    ilGenImages(1, &image);
    ilBindImage(image);

    const bool loaded = ilLoadL(DevilTypeFromExtension(LowerExtension(utf8Path)), bytes.data(), static_cast<ILuint>(bytes.size())) == IL_TRUE &&
                        ilConvertImage(IL_RGBA, IL_UNSIGNED_BYTE) == IL_TRUE;
    if (!loaded)
    {
        ENGINE_LOGF("DevIL could not load '{}' (error 0x{:X})", utf8Path, static_cast<unsigned int>(ilGetError()));
        ilDeleteImages(1, &image);
        return false;
    }

    out.width = ilGetInteger(IL_IMAGE_WIDTH);
    out.height = ilGetInteger(IL_IMAGE_HEIGHT);
    out.channels = 4;
    const unsigned char* data = ilGetData();
    out.pixels.assign(data, data + static_cast<std::size_t>(out.width) * static_cast<std::size_t>(out.height) * 4u);
    ilDeleteImages(1, &image);
    return true;
}

TextureSettings& Texture::GetSettings()
{
    static TextureSettings settings;
    return settings;
}

void Texture::ApplySettings()
{
    for (Texture* texture : Registry())
    {
        if (!texture->m_pixelated)
        {
            texture->m_settings = GetSettings();
            texture->ApplyParameters();
        }
    }
}

float Texture::MaxAnisotropy()
{
    static const float value = []
    {
        while (glGetError() != GL_NO_ERROR)
        {
        }
        GLfloat maxValue = 1.0f;
        glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY, &maxValue);
        return (glGetError() == GL_NO_ERROR && maxValue >= 1.0f) ? maxValue : 1.0f;
    }();
    return value;
}

const std::vector<Texture*>& Texture::GetAll()
{
    return Registry();
}

void Texture::Register()
{
    Registry().push_back(this);
    ResourceStats::OnTextureCreated(m_gpuBytes);
}

void Texture::ApplyParameters() const
{
    if (m_pixelated)
    {
        return;
    }

    glBindTexture(GL_TEXTURE_2D, m_id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, ToGl(m_settings.wrap));
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, ToGl(m_settings.wrap));
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, ToGl(m_settings.minFilter));
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, ToGl(m_settings.magFilter));

    if (MaxAnisotropy() > 1.0f)
    {
        glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY, std::clamp(m_settings.anisotropy, 1.0f, MaxAnisotropy()));
    }
    glBindTexture(GL_TEXTURE_2D, 0);
}

std::shared_ptr<Texture> Texture::CreateFromImage(const std::string& name, const ImageData& image, const TextureSettings& settings)
{
    if (image.width <= 0 || image.height <= 0 || image.pixels.size() < static_cast<std::size_t>(image.width) * static_cast<std::size_t>(image.height) * 4u)
    {
        return nullptr;
    }

    std::shared_ptr<Texture> texture(new Texture());
    texture->m_width = image.width;
    texture->m_height = image.height;
    texture->m_path = name;
    texture->m_settings = settings;
    texture->m_gpuBytes = MipmappedBytes(image.width, image.height);
    texture->m_id = UploadRgba(image.pixels.data(), image.width, image.height, false);
    texture->Register();
    texture->ApplyParameters();
    return texture;
}

void Texture::Update(const ImageData& image, const TextureSettings& settings)
{
    if (image.width <= 0 || image.height <= 0 || m_pixelated)
    {
        return;
    }
    ResourceStats::OnTextureDestroyed(m_gpuBytes);
    m_width = image.width;
    m_height = image.height;
    m_settings = settings;
    m_gpuBytes = MipmappedBytes(image.width, image.height);
    ResourceStats::OnTextureCreated(m_gpuBytes);

    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glBindTexture(GL_TEXTURE_2D, m_id);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, image.width, image.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, image.pixels.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);
    ApplyParameters();
}

std::shared_ptr<Texture> Texture::CreateCheckers()
{
    constexpr int kSize = 64;
    std::vector<unsigned char> pixels(static_cast<std::size_t>(kSize) * kSize * 4);
    for (int i = 0; i < kSize; ++i)
    {
        for (int j = 0; j < kSize; ++j)
        {
            const unsigned char c = static_cast<unsigned char>((((i & 0x8) == 0) ^ ((j & 0x8) == 0)) * 255);
            unsigned char* pixel = &pixels[(static_cast<std::size_t>(i) * kSize + j) * 4];
            pixel[0] = c;
            pixel[1] = c;
            pixel[2] = c;
            pixel[3] = 255;
        }
    }

    std::shared_ptr<Texture> texture(new Texture());
    texture->m_width = kSize;
    texture->m_height = kSize;
    texture->m_path = "(procedural checkers)";
    texture->m_pixelated = true;
    texture->m_gpuBytes = static_cast<std::uint64_t>(kSize) * kSize * 4ull;
    texture->m_id = UploadRgba(pixels.data(), kSize, kSize, true);
    texture->Register();
    return texture;
}

Texture::~Texture()
{
    std::erase(Registry(), this);
    ResourceStats::OnTextureDestroyed(m_gpuBytes);
    glDeleteTextures(1, &m_id);
}
}
