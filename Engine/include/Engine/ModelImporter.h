#pragma once

#include "Engine/ImportSettings.h"
#include "Engine/ImportedModel.h"

#include <string>

namespace Engine::ModelImporter
{
void Init();
void Shutdown();
void SetResourcesRoot(const std::string& utf8Path);

bool Import(const std::string& utf8Path, const ImportSettings& settings, ImportedModel& out);
}
