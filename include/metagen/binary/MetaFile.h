#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "metagen/binary/BinaryHashtable.h"
#include "metagen/binary/BinaryStringTable.h"
#include "metagen/binary/BinaryWriter.h"
#include "metagen/binary/Layout.h"
#include "metagen/binary/Structures.h"

namespace metagen::binary {

// The names a declaration is found under
struct GlobalNames {
  std::string jsName;
  std::string name;
  // Empty when it is the same as the name
  std::string demangledName;
};

// The start of every file, twelve bytes: the magic, the version, the four
// numbers of the DataModel, and two zeros. A runtime refuses a file whose
// version is not its own, or whose model is not that of its process.
inline constexpr char kMagic[4] = {'N', 'S', 'M', 'D'};
// Incremented by any change a reader of the previous version would misread
inline constexpr uint16_t kVersion = 1;
inline constexpr size_t kHeaderSize = 12;

// A metadata file: a header, tables that find declarations by name, then a
// heap with the declarations.
class MetaFile {
 public:
  // The number of buckets of the table of JS names; at least 100 are used.
  MetaFile(size_t bucketCount, const DataModel& model);

  const DataModel& dataModel() const { return _dataModel; }

  // Adds a declaration to the tables of global names.
  void registerInGlobalTables(BinaryMetaType type, const GlobalNames& names,
                              MetaFileOffset offset);

  // Adds a top-level module to the module table and returns its index.
  uint16_t registerInTopLevelModulesTable(const std::string& moduleName,
                                          MetaFileOffset offset);

  // Returns false if the module is not in the table.
  bool tryGetTopLevelModuleIndex(const std::string& moduleName,
                                 uint16_t& index) const;

  // Sets the index of a class name in the class name table, adding it when it
  // is new. Returns false if the table is full: the caller must then use an
  // encoding that carries a name pointer.
  bool internClassName(const std::string& name, BinaryWriter& heapWriter,
                       uint16_t& index);

  // Finds an encoding list that was written with the same bytes.
  bool tryGetEncodingList(const std::string& bytes,
                          MetaFileOffset& offset) const;
  void recordEncodingList(const std::string& bytes, MetaFileOffset offset);

  BinaryWriter heap_writer();

  // The contents of the file. Call it once, after everything is written.
  Bytes finish();

  // Writes finish() to a file. Throws std::runtime_error when it cannot.
  void save(const std::string& path);

 private:
  DataModel _dataModel;
  BinaryHashtable _globalTableSymbolsJs;
  // In tables of their own because an interface and a protocol may share a
  // name.
  BinaryHashtable _globalTableSymbolsNativeProtocols;
  BinaryHashtable _globalTableSymbolsNativeInterfaces;

  std::vector<MetaFileOffset> _topLevelModules;
  std::map<std::string, uint16_t> _topLevelModuleIndices;
  // The names InterfaceIndexReference encodings refer to
  std::vector<MetaFileOffset> _classNames;
  std::map<std::string, uint16_t> _classNameIndices;
  // By their exact bytes. Those hold heap offsets but none that depend on
  // where the list itself lands, so identical lists are interchangeable.
  std::map<std::string, MetaFileOffset> _encodingLists;
  std::shared_ptr<Bytes> _heap;
  std::shared_ptr<BinaryStringTable> _strings;
};

}  // namespace metagen::binary
