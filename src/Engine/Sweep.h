#pragma once
// Balayage de réglages (-sweep ... -end-sweep), développé avant la validation. Sans Windows.
//
//   -sweep slider1, 10..50/10 -test 120 -end-sweep
// devient : -slider 1, 10 -test 120 -slider 1, 20 -test 120 ... -slider 1, 50 -test 120
//
// Réglages : period, slider1, slider2, slider3, asset. Valeurs : liste séparée par des virgules ;
// pour period et les sliders, une valeur peut être une plage « a..b » ou « a..b/pas » (entiers).

#include "Registry.h"

#include <optional>
#include <string>
#include <vector>

namespace az {

inline constexpr const wchar_t* kSweepCommand = L"sweep";
inline constexpr const wchar_t* kEndSweepCommand = L"end-sweep";
inline constexpr size_t kMaxSweepValues = 100;      // valeurs d'un balayage
inline constexpr size_t kMaxSweepDepth = 3;         // balayages imbriqués
inline constexpr size_t kMaxExpandedCommands = 2000; // commandes après développement

struct SweepPlan {
    std::wstring setting;            // period, slider1... (minuscules)
    std::wstring command;            // commande générée : period, slider, asset
    std::vector<std::wstring> values;
    std::vector<Args> argsPerValue;  // paramètres de la commande générée, un jeu par valeur
};

// Analyse les paramètres de -sweep : réglage, puis au moins une valeur.
std::optional<SweepPlan> ParseSweep(const Args& args, std::wstring& error);

} // namespace az
