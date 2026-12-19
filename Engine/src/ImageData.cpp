#include "Engine/ImageData.h"

#include <algorithm>
#include <cstdint>
#include <fstream>

namespace Engine
{
namespace
{
constexpr std::uint32_t kMagic = 0x31584554;
constexpr std::uint32_t kMaxSide = 16384;

void WriteU32(std::ostream& os, std::uint32_t value)
{
    os.write(reinterpret_cast<const char*>(&value), sizeof(value));
}

std::uint32_t ReadU32(std::istream& is)
{
    std::uint32_t value = 0;
    is.read(reinterpret_cast<char*>(&value), sizeof(value));
    return value;
}
}

std::ostream& operator<<(std::ostream& os, const ImageData& image)
{
    WriteU32(os, kMagic);
    WriteU32(os, static_cast<std::uint32_t>(image.width));
    WriteU32(os, static_cast<std::uint32_t>(image.height));
    WriteU32(os, static_cast<std::uint32_t>(image.channels));
    os.write(reinterpret_cast<const char*>(image.pixels.data()), static_cast<std::streamsize>(image.pixels.size()));
    return os;
}

std::istream& operator>>(std::istream& is, ImageData& image)
{
    if (ReadU32(is) != kMagic)
    {
        is.setstate(std::ios::failbit);
        return is;
    }
    const std::uint32_t width = ReadU32(is);
    const std::uint32_t height = ReadU32(is);
    const std::uint32_t channels = ReadU32(is);
    if (!is || width == 0 || height == 0 || width > kMaxSide || height > kMaxSide || channels != 4)
    {
        is.setstate(std::ios::failbit);
        return is;
    }
    image.width = static_cast<int>(width);
    image.height = static_cast<int>(height);
    image.channels = static_cast<int>(channels);
    image.pixels.resize(static_cast<std::size_t>(width) * height * channels);
    is.read(reinterpret_cast<char*>(image.pixels.data()), static_cast<std::streamsize>(image.pixels.size()));
    return is;
}

bool SaveImageFile(const std::filesystem::path& path, const ImageData& image)
{
    std::ofstream file(path, std::ios::binary);
    if (!file)
    {
        return false;
    }
    file << image;
    return static_cast<bool>(file);
}

bool LoadImageFile(const std::filesystem::path& path, ImageData& image)
{
    std::ifstream file(path, std::ios::binary);
    if (!file)
    {
        return false;
    }
    file >> image;
    return static_cast<bool>(file);
}

void FlipImage(ImageData& image, bool flipX, bool flipY)
{
    const std::size_t channels = static_cast<std::size_t>(image.channels);
    const std::size_t width = static_cast<std::size_t>(image.width);
    const std::size_t height = static_cast<std::size_t>(image.height);
    if (flipX)
    {
        for (std::size_t y = 0; y < height; ++y)
        {
            for (std::size_t x = 0; x < width / 2; ++x)
            {
                unsigned char* left = &image.pixels[(y * width + x) * channels];
                unsigned char* right = &image.pixels[(y * width + (width - 1 - x)) * channels];
                std::swap_ranges(left, left + channels, right);
            }
        }
    }
    if (flipY)
    {
        for (std::size_t y = 0; y < height / 2; ++y)
        {
            unsigned char* top = &image.pixels[y * width * channels];
            unsigned char* bottom = &image.pixels[(height - 1 - y) * width * channels];
            std::swap_ranges(top, top + width * channels, bottom);
        }
    }
}
}
