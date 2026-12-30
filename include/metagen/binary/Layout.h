#pragma once

#include <cstdint>
#include <optional>
#include <vector>

namespace metagen::binary {

// What the layout of a record depends on besides its fields. Written in the
// header of a file, so that a runtime can tell that the file is for another
// ABI.
struct DataModel {
  uint8_t pointerSize = 8;
  uint8_t longSize = 8;
  // As a field: 32-bit x86 aligns a 64-bit field to 4 bytes, except on Windows.
  uint8_t longLongAlignment = 8;
  uint8_t doubleAlignment = 8;
};

// In bytes
struct TypeLayout {
  uint64_t size = 0;
  uint32_t alignment = 1;
};

struct RecordLayout {
  struct Field {
    uint64_t offsetInBits = 0;
    // -1 when it is not a bitfield
    int bitWidth = -1;
  };

  // In bytes
  uint64_t size = 0;
  uint32_t alignment = 1;
  std::vector<Field> fields;
};

bool operator==(const RecordLayout& a, const RecordLayout& b);
inline bool operator!=(const RecordLayout& a, const RecordLayout& b) {
  return !(a == b);
}

// The layout a record has when nothing says otherwise: each field at the next
// multiple of its alignment, or at 0 in a union; the alignment is the largest
// of the fields'; the size is rounded up to it. Files leave this layout out, so
// runtimes compute the same.
RecordLayout defaultLayout(bool isUnion, const std::vector<TypeLayout>& fields);

}  // namespace metagen::binary
