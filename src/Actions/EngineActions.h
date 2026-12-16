#pragma once
// Commandes du moteur, indépendantes de Windows et de Zorro.

#include "../Engine/Registry.h"

namespace az {

void RegisterEngineActions(Registry& registry);

// Texte d'aide (général ou d'une commande).
std::wstring HelpText(const Registry& registry, const std::wstring& command = L"");

} // namespace az
