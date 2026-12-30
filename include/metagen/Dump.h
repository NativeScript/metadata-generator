#pragma once

#include <string>

#include "metagen/Declarations.h"

namespace metagen {

std::string dump(const Type& type);

// The declarations as text, for tests and for comparing hosts and versions of
// clang. Not an input format: it can change at any time.
std::string dump(const Declarations& declarations);

}  // namespace metagen
