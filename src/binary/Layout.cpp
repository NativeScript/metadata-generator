#include "metagen/binary/Layout.h"

#include <algorithm>

namespace metagen::binary {

namespace {

uint64_t alignTo(uint64_t value, uint32_t alignment) {
  return (value + alignment - 1) / alignment * alignment;
}

}  // namespace

bool operator==(const RecordLayout& a, const RecordLayout& b) {
  return a.size == b.size && a.alignment == b.alignment &&
         std::equal(
             a.fields.begin(), a.fields.end(), b.fields.begin(), b.fields.end(),
             [](const RecordLayout::Field& a, const RecordLayout::Field& b) {
               return a.offsetInBits == b.offsetInBits &&
                      a.bitWidth == b.bitWidth;
             });
}

RecordLayout defaultLayout(bool isUnion,
                           const std::vector<TypeLayout>& fields) {
  RecordLayout result;
  for (const TypeLayout& field : fields) {
    uint64_t offset = isUnion ? 0 : alignTo(result.size, field.alignment);
    result.size = std::max(result.size, offset + field.size);
    result.alignment = std::max(result.alignment, field.alignment);
    result.fields.push_back({offset * 8});
  }
  result.size = alignTo(result.size, result.alignment);
  return result;
}

}  // namespace metagen::binary
