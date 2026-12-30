#include "metagen/binary/BinaryWriter.h"

namespace metagen::binary {

MetaFileOffset BinaryWriter::push_number(uint32_t value, int bytesCount) {
  MetaFileOffset offset = currentPosition();
  for (int i = 0; i < bytesCount; i++) {
    _bytes->push_back(static_cast<uint8_t>(value >> (8 * i)));
  }
  return offset;
}

MetaFileOffset BinaryWriter::push_string(const std::string& string) {
  return _strings->add(string);
}

MetaFileOffset BinaryWriter::push_pointer(MetaFileOffset offset) {
  if (_strings && BinaryStringTable::isPlaceholder(offset)) {
    _strings->addReference(currentPosition());
  }
  return push_number(static_cast<uint32_t>(offset), sizeof(MetaFileOffset));
}

MetaFileOffset BinaryWriter::push_arrayCount(MetaArrayCount count) {
  return push_number(static_cast<uint32_t>(count), sizeof(MetaArrayCount));
}

MetaFileOffset BinaryWriter::push_binaryArray(
    const std::vector<MetaFileOffset>& array, bool shouldIntern) {
  if (shouldIntern) {
    auto it = _uniqueArrays.find(array);
    if (it != _uniqueArrays.end()) {
      return it->second;
    }
  }

  MetaFileOffset offset =
      push_arrayCount(static_cast<MetaArrayCount>(array.size()));
  for (MetaFileOffset element : array) {
    push_pointer(element);
  }

  if (shouldIntern) {
    _uniqueArrays.emplace(array, offset);
  }
  return offset;
}

MetaFileOffset BinaryWriter::push_nameList(
    const std::vector<MetaFileOffset>& names) {
  auto [it, inserted] = _uniqueNameLists.try_emplace(names, currentPosition());
  if (inserted) {
    for (MetaFileOffset name : names) {
      push_pointer(name);
    }
  }
  return it->second;
}

MetaFileOffset BinaryWriter::push_int(int32_t value) {
  return push_number(static_cast<uint32_t>(value), 4);
}

MetaFileOffset BinaryWriter::push_varint(uint64_t value) {
  MetaFileOffset offset = currentPosition();
  while (value > 0x7f) {
    push_byte(static_cast<uint8_t>(value & 0x7f) | 0x80);
    value >>= 7;
  }
  push_byte(static_cast<uint8_t>(value));
  return offset;
}

MetaFileOffset BinaryWriter::push_signedVarint(int64_t value) {
  return push_varint((static_cast<uint64_t>(value) << 1) ^
                     (value < 0 ? ~uint64_t{0} : 0));
}

MetaFileOffset BinaryWriter::push_layout(const RecordLayout& layout) {
  MetaFileOffset offset = push_varint(layout.size);
  push_varint(layout.alignment);
  for (const RecordLayout::Field& field : layout.fields) {
    bool isBitfield = field.bitWidth >= 0;
    push_varint(field.offsetInBits << 1 | (isBitfield ? 1 : 0));
    if (isBitfield) {
      push_varint(static_cast<uint64_t>(field.bitWidth));
    }
  }
  return offset;
}

MetaFileOffset BinaryWriter::push_short(uint16_t value) {
  return push_number(value, 2);
}

MetaFileOffset BinaryWriter::push_byte(uint8_t value) {
  return push_number(value, 1);
}

}  // namespace metagen::binary
