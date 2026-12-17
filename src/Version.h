#pragma once

// Version de l'automate. Incrémenter à chaque livraison testable sur la VM.
#define AUTOMATEZORRO_NAME     L"AutomateZorro"
#define AUTOMATEZORRO_VERSION  L"2.0.0-alpha.14"

#include <string>

// Compilateur qui a produit l'exe (ex. « MSVC 19.44.35211 ») : l'exe de la CI (VS 2022, v143)
// et celui compilé sur la VM (VS 2026, v145) ne sortent pas des mêmes outils.
inline std::wstring AutomateZorroCompiler()
{
#if defined(_MSC_FULL_VER)
    const long long full = _MSC_FULL_VER;   // ex. 194435211 : 19, 44, 35211
    return L"MSVC " + std::to_wstring(full / 10000000) + L"." + std::to_wstring(full / 100000 % 100) +
           L"." + std::to_wstring(full % 100000);
#elif defined(__clang__)
    return L"clang " + std::to_wstring(__clang_major__) + L"." + std::to_wstring(__clang_minor__);
#elif defined(__GNUC__)
    return L"gcc " + std::to_wstring(__GNUC__) + L"." + std::to_wstring(__GNUC_MINOR__);
#else
    return L"compilateur inconnu";
#endif
}

// Ligne d'identification : nom, version et compilateur.
inline std::wstring AutomateZorroIdentity()
{
    return std::wstring(AUTOMATEZORRO_NAME) + L" " + AUTOMATEZORRO_VERSION + L" (" + AutomateZorroCompiler() + L")";
}
