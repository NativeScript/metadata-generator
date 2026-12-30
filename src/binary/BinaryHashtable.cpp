#include "metagen/binary/BinaryHashtable.h"

namespace metagen::binary {

uint32_t hashName(std::string_view name) {
  auto at = [&](size_t index) {
    return static_cast<uint32_t>(
        static_cast<int32_t>(static_cast<signed char>(name[index])));
  };

  uint32_t hash = 0x9E3779B9;
  size_t index = 0;
  for (; index + 1 < name.size(); index += 2) {
    hash += at(index);
    hash = (hash << 16) ^ (at(index + 1) << 11) ^ hash;
    hash += hash >> 11;
  }
  if (index < name.size()) {
    hash += at(index);
    hash ^= hash << 11;
    hash += hash >> 17;
  }

  hash ^= hash << 3;
  hash += hash >> 5;
  hash ^= hash << 2;
  hash += hash >> 15;
  hash ^= hash << 10;

  hash &= 0xFFFFFF;
  return hash != 0 ? hash : 0x800000;
}

void BinaryHashtable::add(const std::string& name, MetaFileOffset offset) {
  _buckets[hashName(name) % _buckets.size()].push_back(offset);
}

std::vector<MetaFileOffset> BinaryHashtable::serialize(
    BinaryWriter& heapWriter) const {
  std::vector<MetaFileOffset> offsets;
  offsets.reserve(_buckets.size());
  for (const std::vector<MetaFileOffset>& bucket : _buckets) {
    offsets.push_back(bucket.empty() ? 0 : heapWriter.push_binaryArray(bucket));
  }
  return offsets;
}

}  // namespace metagen::binary
