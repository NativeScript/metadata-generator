#include "metagen/binary/BinaryStringTable.h"

#include <algorithm>
#include <cassert>

namespace metagen::binary {

MetaFileOffset BinaryStringTable::add(const std::string& string) {
  auto [it, inserted] = _placeholders.try_emplace(
      string, -static_cast<MetaFileOffset>(_strings.size()) - 1);
  if (inserted) {
    _strings.push_back(&it->first);
  }
  return it->second;
}

void BinaryStringTable::addReference(MetaFileOffset position) {
  _references.push_back(position);
}

void BinaryStringTable::write(Bytes& heap) {
  size_t count = _strings.size();

  // Sorted by their reversed text, the strings ending in s directly follow s.
  std::vector<size_t> order(count);
  for (size_t i = 0; i < count; i++) {
    order[i] = i;
  }
  std::sort(order.begin(), order.end(), [&](size_t left, size_t right) {
    const std::string& a = *_strings[left];
    const std::string& b = *_strings[right];
    return std::lexicographical_compare(a.rbegin(), a.rend(), b.rbegin(),
                                        b.rend());
  });

  auto endsWith = [&](size_t index, const std::string& suffix) {
    const std::string& string = *_strings[index];
    return string.size() >= suffix.size() &&
           string.compare(string.size() - suffix.size(), suffix.size(),
                          suffix) == 0;
  };

  // The string each one is stored in: itself, or one that ends in it.
  std::vector<size_t> containers(count);
  for (size_t i = count; i-- > 0;) {
    size_t index = order[i];
    const std::string& string = *_strings[index];
    containers[index] = index;
    size_t bestDistance = SIZE_MAX;
    for (size_t j = i + 1; j < count && endsWith(order[j], string); j++) {
      size_t candidate = order[j];
      if (containers[candidate] != candidate) {
        continue;
      }
      // Strings are numbered in order of use, so the closest number is the one
      // most likely to share a page with this string's other neighbours.
      size_t distance =
          candidate > index ? candidate - index : index - candidate;
      if (distance < bestDistance) {
        bestDistance = distance;
        containers[index] = candidate;
      }
    }
  }

  _offsets.assign(count, 0);
  for (size_t i = 0; i < count; i++) {
    if (containers[i] != i) {
      continue;
    }
    _offsets[i] = static_cast<MetaFileOffset>(heap.size());
    heap.insert(heap.end(), _strings[i]->begin(), _strings[i]->end());
    heap.push_back('\0');
  }
  for (size_t i = 0; i < count; i++) {
    size_t container = containers[i];
    _offsets[i] = _offsets[container] +
                  static_cast<MetaFileOffset>(_strings[container]->size() -
                                              _strings[i]->size());
  }

  for (MetaFileOffset position : _references) {
    uint8_t* bytes = heap.data() + position;
    uint32_t value = 0;
    for (size_t i = 0; i < sizeof(MetaFileOffset); i++) {
      value |= static_cast<uint32_t>(bytes[i]) << (8 * i);
    }
    value = static_cast<uint32_t>(resolve(static_cast<MetaFileOffset>(value)));
    for (size_t i = 0; i < sizeof(MetaFileOffset); i++) {
      bytes[i] = static_cast<uint8_t>(value >> (8 * i));
    }
  }
}

MetaFileOffset BinaryStringTable::resolve(MetaFileOffset placeholder) const {
  assert(isPlaceholder(placeholder));
  return _offsets[-(placeholder + 1)];
}

}  // namespace metagen::binary
