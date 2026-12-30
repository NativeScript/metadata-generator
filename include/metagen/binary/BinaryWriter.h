#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "metagen/binary/BinaryStringTable.h"
#include "metagen/binary/Layout.h"
#include "metagen/binary/Structures.h"

namespace metagen::binary {

// Appends values to a buffer, little-endian and unaligned. Each push returns
// the position it wrote to.
class BinaryWriter {
 public:
  // The table receives the strings and their references. Without one, only
  // placeholders of another writer's strings can be written, and they are left
  // unresolved.
  explicit BinaryWriter(std::shared_ptr<Bytes> bytes,
                        std::shared_ptr<BinaryStringTable> strings = nullptr)
      : _bytes(std::move(bytes)), _strings(std::move(strings)) {}

  MetaFileOffset currentPosition() const {
    return static_cast<MetaFileOffset>(_bytes->size());
  }

  // Adds a string to the string table. Returns a placeholder, for
  // push_pointer() to write.
  MetaFileOffset push_string(const std::string& string);

  MetaFileOffset push_pointer(MetaFileOffset offset);

  MetaFileOffset push_arrayCount(MetaArrayCount count);

  // Writes a count and as many offsets. The array may reuse an identical one
  // written before, which is only safe where it is reached by offset: pass
  // false when writing a table that is located positionally.
  MetaFileOffset push_binaryArray(const std::vector<MetaFileOffset>& array,
                                  bool shouldIntern = true);

  // Writes the names of a declaration, without a count: its flags tell how
  // many there are. Identical lists are written once.
  MetaFileOffset push_nameList(const std::vector<MetaFileOffset>& names);

  MetaFileOffset push_int(int32_t value);

  // LEB128: seven bits per byte, lowest first, all but the last with the top
  // bit set.
  MetaFileOffset push_varint(uint64_t value);

  // The same, zigzag-encoded so that small negative numbers stay short.
  MetaFileOffset push_signedVarint(int64_t value);

  // Its size and alignment, then for each field twice its offset in bits, plus
  // one and followed by its width if it is a bitfield. All are varints; the
  // reader knows the number of fields.
  MetaFileOffset push_layout(const RecordLayout& layout);

  MetaFileOffset push_short(uint16_t value);

  MetaFileOffset push_byte(uint8_t value);

 private:
  MetaFileOffset push_number(uint32_t value, int bytesCount);

  std::shared_ptr<Bytes> _bytes;
  std::shared_ptr<BinaryStringTable> _strings;
  std::map<std::vector<MetaFileOffset>, MetaFileOffset> _uniqueArrays;
  std::map<std::vector<MetaFileOffset>, MetaFileOffset> _uniqueNameLists;
};

}  // namespace metagen::binary
