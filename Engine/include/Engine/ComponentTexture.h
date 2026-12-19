#pragma once

#include "Engine/Component.h"
#include "Engine/Texture.h"
#include "Engine/Uid.h"

#include <memory>

namespace Engine
{
class ComponentTexture : public Component
{
public:
    static constexpr ComponentType kType = ComponentType::Texture;

    ComponentTexture(GameObject& owner, std::shared_ptr<Texture> texture, Uid textureUid = 0);
    ~ComponentTexture() override;

    const std::shared_ptr<Texture>& GetTexture() const { return m_texture; }
    Uid GetTextureUid() const { return m_textureUid; }
    void SetTexture(std::shared_ptr<Texture> texture, Uid textureUid);

    bool UseCheckers() const { return m_useCheckers; }
    void SetUseCheckers(bool useCheckers) { m_useCheckers = useCheckers; }

private:
    void ReleaseResource();

    std::shared_ptr<Texture> m_texture;
    Uid m_textureUid = 0;
    bool m_useCheckers = false;
};
}
