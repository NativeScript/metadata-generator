#include "metagen/binary/MetaFile.h"

#include <algorithm>
#include <fstream>
#include <stdexcept>

namespace metagen::binary {

namespace {

constexpr size_t kMinimumBucketCount = 100;

}  // namespace

MetaFile::MetaFile(size_t bucketCount, const DataModel& model)
    : _dataModel(model),
      _globalTableSymbolsJs(std::max(bucketCount, kMinimumBucketCount)),
      _globalTableSymbolsNativeProtocols(
          std::max(bucketCount, kMinimumBucketCount) / 10),
      _globalTableSymbolsNativeInterfaces(
          std::max(bucketCount, kMinimumBucketCount) / 10),
      // Offset 0 is null.
      _heap(std::make_shared<Bytes>(1)),
      _strings(std::make_shared<BinaryStringTable>()) {}

void MetaFile::registerInGlobalTables(BinaryMetaType type,
                                      const GlobalNames& names,
                                      MetaFileOffset offset) {
  _globalTableSymbolsJs.add(names.jsName, offset);

  if (type == BinaryMetaType::Protocol) {
    _globalTableSymbolsNativeProtocols.add(names.name, offset);
    if (!names.demangledName.empty()) {
      _globalTableSymbolsNativeProtocols.add(names.demangledName, offset);
    }
    return;
  }

  // Runtimes search this table only for names the JS table does not have, so a
  // row under the declaration's own JS name is never read. Interfaces keep
  // theirs: this is the table of native class names.
  auto addNativeName = [&](const std::string& name) {
    if (type == BinaryMetaType::Interface || name != names.jsName) {
      _globalTableSymbolsNativeInterfaces.add(name, offset);
    }
  };
  addNativeName(names.name);
  if (!names.demangledName.empty()) {
    addNativeName(names.demangledName);
  }
}

uint16_t MetaFile::registerInTopLevelModulesTable(const std::string& moduleName,
                                                  MetaFileOffset offset) {
  if (_topLevelModules.size() > UINT16_MAX) {
    throw std::length_error("Too many modules for a 16-bit module index.");
  }
  uint16_t index = static_cast<uint16_t>(_topLevelModules.size());
  _topLevelModules.push_back(offset);
  _topLevelModuleIndices.emplace(moduleName, index);
  return index;
}

bool MetaFile::tryGetTopLevelModuleIndex(const std::string& moduleName,
                                         uint16_t& index) const {
  auto it = _topLevelModuleIndices.find(moduleName);
  if (it == _topLevelModuleIndices.end()) {
    return false;
  }
  index = it->second;
  return true;
}

bool MetaFile::internClassName(const std::string& name,
                               BinaryWriter& heapWriter, uint16_t& index) {
  auto it = _classNameIndices.find(name);
  if (it != _classNameIndices.end()) {
    index = it->second;
    return true;
  }
  if (_classNames.size() > UINT16_MAX) {
    return false;
  }

  index = static_cast<uint16_t>(_classNames.size());
  _classNames.push_back(heapWriter.push_string(name));
  _classNameIndices.emplace(name, index);
  return true;
}

bool MetaFile::tryGetEncodingList(const std::string& bytes,
                                  MetaFileOffset& offset) const {
  auto it = _encodingLists.find(bytes);
  if (it == _encodingLists.end()) {
    return false;
  }
  offset = it->second;
  return true;
}

void MetaFile::recordEncodingList(const std::string& bytes,
                                  MetaFileOffset offset) {
  _encodingLists.emplace(bytes, offset);
}

BinaryWriter MetaFile::heap_writer() { return BinaryWriter(_heap, _strings); }

Bytes MetaFile::finish() {
  auto file = std::make_shared<Bytes>();
  BinaryWriter writer(file);
  BinaryWriter heapWriter = heap_writer();

  file->insert(file->end(), std::begin(kMagic), std::end(kMagic));
  writer.push_short(kVersion);
  writer.push_byte(_dataModel.pointerSize);
  writer.push_byte(_dataModel.longSize);
  writer.push_byte(_dataModel.longLongAlignment);
  writer.push_byte(_dataModel.doubleAlignment);
  writer.push_short(0);

  for (const BinaryHashtable* table :
       {&_globalTableSymbolsJs, &_globalTableSymbolsNativeProtocols,
        &_globalTableSymbolsNativeInterfaces}) {
    writer.push_binaryArray(table->serialize(heapWriter),
                            /*shouldIntern*/ false);
  }
  writer.push_binaryArray(_topLevelModules, /*shouldIntern*/ false);

  // Must stay the last table before the heap: runtimes locate the heap by
  // walking the tables in order.
  _strings->write(*_heap);
  std::vector<MetaFileOffset> classNames;
  for (MetaFileOffset name : _classNames) {
    classNames.push_back(_strings->resolve(name));
  }
  writer.push_binaryArray(classNames, /*shouldIntern*/ false);

  file->insert(file->end(), _heap->begin(), _heap->end());
  return std::move(*file);
}

void MetaFile::save(const std::string& path) {
  Bytes bytes = finish();
  std::ofstream file(path, std::ios::binary | std::ios::trunc);
  file.write(reinterpret_cast<const char*>(bytes.data()),
             static_cast<std::streamsize>(bytes.size()));
  file.close();
  if (!file) {
    throw std::runtime_error("Unable to write file " + path);
  }
}

}  // namespace metagen::binary
