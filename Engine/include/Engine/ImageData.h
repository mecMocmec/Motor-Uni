#pragma once

#include <filesystem>
#include <iosfwd>
#include <vector>

namespace Engine
{
struct ImageData
{
    int width = 0;
    int height = 0;
    int channels = 4;
    std::vector<unsigned char> pixels;
};

std::ostream& operator<<(std::ostream& os, const ImageData& image);
std::istream& operator>>(std::istream& is, ImageData& image);

bool SaveImageFile(const std::filesystem::path& path, const ImageData& image);
bool LoadImageFile(const std::filesystem::path& path, ImageData& image);
void FlipImage(ImageData& image, bool flipX, bool flipY);
}
