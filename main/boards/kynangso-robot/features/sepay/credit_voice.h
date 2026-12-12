#pragma once

#include <string>

namespace kynangso {
class SdStorage;
// Empty digits mean the owner has hidden the amount.
bool SpeakCredit(SdStorage& storage, const std::string& digits, bool demo);
}  // namespace kynangso
