#include "Engine/ComponentTexture.h"

#include "Engine/ResourceManager.h"

#include <utility>

namespace Engine
{
ComponentTexture::ComponentTexture(GameObject& owner, std::shared_ptr<Texture> texture, Uid textureUid)
    : Component(kType, owner), m_texture(std::move(texture)), m_textureUid(textureUid)
{
}

ComponentTexture::~ComponentTexture()
{
    ReleaseResource();
}

void ComponentTexture::ReleaseResource()
{
    if (m_textureUid != 0)
    {
        if (ResourceManager* manager = ResourceManager::Instance())
        {
            manager->Release(m_textureUid);
        }
        m_textureUid = 0;
    }
}

void ComponentTexture::SetTexture(std::shared_ptr<Texture> texture, Uid textureUid)
{
    ReleaseResource();
    m_texture = std::move(texture);
    m_textureUid = textureUid;
}
}
