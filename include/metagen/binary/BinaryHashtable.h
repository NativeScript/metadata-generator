#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "metagen/binary/BinaryWriter.h"
#include "metagen/binary/Structures.h"

namespace metagen::binary {

// Paul Hsieh's SuperFastHash with WebKit's constants, over the bytes of the
// UTF-8 name extended to 32 bits as signed numbers. Runtimes compute the same,
// so neither the sign of `char` nor the size of `wchar_t` may change it.
uint32_t hashName(std::string_view name);

// Maps names to offsets. The number of buckets is fixed: runtimes divide by
// the length of the table.
class BinaryHashtable {
 public:
  explicit BinaryHashtable(size_t bucketCount) : _buckets(bucketCount) {}

  void add(const std::string& name, MetaFileOffset offset);

  // Writes the buckets and returns their offsets, 0 for an empty one.
  std::vector<MetaFileOffset> serialize(BinaryWriter& heapWriter) const;

 private:
  std::vector<std::vector<MetaFileOffset>> _buckets;
};

}  // namespace metagen::binary
