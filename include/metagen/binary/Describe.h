#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace metagen::binary {

// Prints everything a metadata file holds, sorted by name, and checks it: every
// offset is inside the file and every name is where a runtime looks for it.
// Returns false with the reason in `error` when the file is not valid.
bool describe(const uint8_t* bytes, size_t size, std::string& result,
              std::string& error);

}  // namespace metagen::binary
