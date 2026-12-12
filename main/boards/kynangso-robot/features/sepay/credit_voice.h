#pragma once

#include <string>

namespace kynangso {
// Empty digits mean the owner has hidden the amount.
bool SpeakCredit(const std::string& digits, bool demo);
}  // namespace kynangso
