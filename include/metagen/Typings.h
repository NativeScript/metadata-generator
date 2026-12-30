#pragma once

#include <string>

#include "metagen/Exports.h"

namespace metagen {

// The TypeScript declaration of the module `name`, which is what follows
// "ns:native/" in an import.
std::string toTypings(const Exports& exports, const std::string& name);

}  // namespace metagen
