#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "metagen/binary/Structures.h"

namespace metagen::binary {

using Bytes = std::vector<uint8_t>;

// Collects the strings of a heap and lays them out after its records.
//
// Strings are NUL-terminated, so one that ends another is stored inside it.
// That is only known once every string has been seen: until then, a string is
// represented by a negative placeholder.
class BinaryStringTable {
 public:
  static bool isPlaceholder(MetaFileOffset offset) { return offset < 0; }

  MetaFileOffset add(const std::string& string);

  // Records a heap position that holds a placeholder.
  void addReference(MetaFileOffset position);

  // Appends the strings to the heap and resolves its placeholders.
  void write(Bytes& heap);

  // The heap offset behind a placeholder. Valid after write().
  MetaFileOffset resolve(MetaFileOffset placeholder) const;

 private:
  std::map<std::string, MetaFileOffset> _placeholders;
  std::vector<const std::string*> _strings;
  std::vector<MetaFileOffset> _references;
  std::vector<MetaFileOffset> _offsets;
};

}  // namespace metagen::binary
