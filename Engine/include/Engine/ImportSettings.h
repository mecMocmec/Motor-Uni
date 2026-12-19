#pragma once

#include "Engine/Texture.h"

namespace Engine
{
struct ImportSettings
{
    TextureMinFilter minFilter = TextureMinFilter::LinearMipmapLinear;
    TextureMagFilter magFilter = TextureMagFilter::Linear;
    TextureWrap wrap = TextureWrap::Repeat;
    bool flipX = false;
    bool flipY = false;

    float globalScale = 1.0f;
    bool zUpToYUp = false;
    bool ignoreCamerasAndLights = true;
};
}
