#include <cstdint>
#include <string>
#include <vector>

#include "check.h"
#include "metagen/binary/BinaryHashtable.h"
#include "metagen/binary/Describe.h"
#include "metagen/binary/Layout.h"
#include "metagen/binary/MetaFile.h"
#include "metagen/binary/Structures.h"

using namespace metagen::binary;

namespace {

// Runtimes have to get the same numbers from their own functions.
void testHashName() {
  CHECK(hashName("") == 0xEC889E);
  CHECK(hashName("a") == 0x95343B);
  CHECK(hashName("ab") == 0x7603E0);
  CHECK(hashName("sqlite3_open") == 0x639F2F);
  CHECK(hashName("NSString") == 0xDC02DF);
  CHECK(hashName("na\xc3\xafve") == 0x084861);
  CHECK(hashName("\xc3\xa9") == 0x6CE27C);
  CHECK(hashName("\xf0\x9f\x98\x80x") == 0x79F255);
}

bool hasLayout(bool isUnion, const std::vector<TypeLayout>& fields,
               uint64_t size, uint32_t alignment,
               const std::vector<uint64_t>& offsets) {
  RecordLayout expected;
  expected.size = size;
  expected.alignment = alignment;
  for (uint64_t offset : offsets) expected.fields.push_back({offset * 8});
  return defaultLayout(isUnion, fields) == expected;
}

void testDefaultLayout() {
  CHECK(hasLayout(false, {}, 0, 1, {}));
  CHECK(hasLayout(false, {{1, 1}, {8, 8}, {2, 2}}, 24, 8, {0, 8, 16}));
  // The same fields where 64-bit ones are aligned to 4 bytes
  CHECK(hasLayout(false, {{1, 1}, {8, 4}, {2, 2}}, 16, 4, {0, 4, 12}));
  CHECK(hasLayout(true, {{1, 1}, {8, 8}, {12, 4}}, 16, 8, {0, 0, 0}));
  // A flexible array
  CHECK(hasLayout(false, {{4, 4}, {0, 8}}, 8, 8, {0, 8}));
}

Bytes file(const RecordLayout& layout) {
  MetaFile file(1, DataModel());
  BinaryWriter writer = file.heap_writer();
  ModuleMeta module;
  module._name = writer.push_string("m");
  module._libraries = writer.push_binaryArray({});
  file.registerInTopLevelModulesTable("m", module.save(writer));

  StructMeta record;
  record._names = writer.push_string("s");
  record._fieldNames = writer.push_binaryArray({writer.push_string("a")});
  std::vector<std::unique_ptr<TypeEncoding>> fields;
  fields.push_back(std::make_unique<TypeEncoding>(BinaryTypeEncodingType::Int));
  record._fieldsEncodings = writer.currentPosition();
  writer.push_arrayCount(1);
  fields[0]->save(writer);
  record.setLayout(layoutToStore(layout, false, fields, file.dataModel()));
  file.registerInGlobalTables(BinaryMetaType::Struct, {"s", "s", ""},
                              record.save(writer));
  return file.finish();
}

std::string textOf(const Bytes& bytes, size_t size) {
  std::string result;
  std::string error;
  return describe(bytes.data(), size, result, error) ? result
                                                     : "error: " + error;
}

bool isRejected(const Bytes& bytes, size_t size) {
  return textOf(bytes, size).rfind("error: ", 0) == 0;
}

void testFile() {
  const Bytes plain = file({4, 4, {{0}}});
  CHECK(std::string(plain.begin(), plain.begin() + 4) == "NSMD");
  CHECK((Bytes(plain.begin() + 4, plain.begin() + 12) ==
         Bytes{1, 0, 8, 8, 8, 8, 0, 0}));
  CHECK(textOf(plain, plain.size()).find("struct s in m\n  a: int\n") !=
        std::string::npos);
  CHECK(textOf(plain, plain.size()).find("layout") == std::string::npos);

  const Bytes aligned = file({16, 16, {{0}}});
  CHECK(textOf(aligned, aligned.size()).find("layout size=16 align=16 at 0") !=
        std::string::npos);
  const Bytes bitfield = file({4, 4, {{0, 3}}});
  CHECK(textOf(bitfield, bitfield.size())
            .find("layout size=4 align=4 at 0.0/3") != std::string::npos);

  for (size_t size = 0; size < kHeaderSize; ++size) {
    CHECK(isRejected(plain, size));
  }
  for (size_t index : {0, 4}) {
    Bytes other = plain;
    other[index] ^= 2;
    CHECK(isRejected(other, other.size()));
  }
}

}  // namespace

void testFormat() {
  testHashName();
  testDefaultLayout();
  testFile();
}
