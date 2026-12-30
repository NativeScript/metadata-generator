#pragma once

#include <string>
#include <vector>

#include "metagen/Exports.h"
#include "metagen/binary/BinaryStringTable.h"

namespace metagen {

struct ModuleOptions {
  // What follows "ns:native/" in an import, such as "android/sqlite3"
  std::string name;
  // What a runtime loads to find the module's symbols, such as "libsqlite3.so"
  std::vector<std::string> libraries;
  // The headers and libraries belong to the platform.
  bool isSystem = false;
};

// The module in the binary format. Throws std::runtime_error when it does not
// fit in it.
binary::Bytes toBinary(const Exports& exports, const ModuleOptions& module);

// A constant as JavaScript source
std::string toJavaScript(const Constant& constant);

}  // namespace metagen
