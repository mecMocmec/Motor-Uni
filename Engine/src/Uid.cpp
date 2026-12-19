#include "Engine/Uid.h"

#include <random>

namespace Engine
{
Uid GenerateUid()
{
    static std::mt19937 generator{std::random_device{}()};
    std::uniform_int_distribution<Uid> distribution(1u, 0xFFFFFFFFu);
    return distribution(generator);
}
}
