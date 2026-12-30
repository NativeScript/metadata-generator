#include "metagen/binary/Describe.h"

#include <algorithm>
#include <map>
#include <set>
#include <stdexcept>
#include <vector>

#include "metagen/binary/BinaryHashtable.h"
#include "metagen/binary/Layout.h"
#include "metagen/binary/MetaFile.h"
#include "metagen/binary/Structures.h"

// It reads the format from its description and shares no code with the writer,
// except for the hash and the default layout, which are part of the format.
namespace metagen::binary {

namespace {

class Cursor {
 public:
  Cursor(const uint8_t* bytes, size_t size, size_t position)
      : bytes_(bytes), size_(size), position_(position) {
    if (position > size) fail("an offset is outside the file");
  }

  [[noreturn]] static void fail(const std::string& message) {
    throw std::runtime_error(message);
  }

  size_t position() const { return position_; }

  uint8_t u8() {
    if (position_ >= size_) fail("the file ends inside a record");
    return bytes_[position_++];
  }

  uint16_t u16() {
    uint16_t low = u8();
    return static_cast<uint16_t>(low | u8() << 8);
  }

  int32_t i32() {
    uint32_t low = u16();
    return static_cast<int32_t>(low | static_cast<uint32_t>(u16()) << 16);
  }

  size_t count() {
    int32_t value = i32();
    if (value < 0 || static_cast<size_t>(value) > size_) {
      fail("an array is longer than the file");
    }
    return static_cast<size_t>(value);
  }

  uint64_t varint() {
    uint64_t value = 0;
    for (int shift = 0; shift < 64; shift += 7) {
      uint8_t byte = u8();
      value |= static_cast<uint64_t>(byte & 0x7f) << shift;
      if ((byte & 0x80) == 0) return value;
    }
    fail("a number has more than 64 bits");
  }

  int64_t signedVarint() {
    uint64_t value = varint();
    return static_cast<int64_t>(value >> 1 ^ (~(value & 1) + 1));
  }

  std::string string() {
    std::string result;
    while (uint8_t character = u8()) {
      result += static_cast<char>(character);
    }
    return result;
  }

 private:
  const uint8_t* bytes_;
  size_t size_;
  size_t position_;
};

const char* simpleName(uint8_t type) {
  switch (type) {
    case BinaryTypeEncodingType::Void:
      return "void";
    case BinaryTypeEncodingType::Bool:
      return "bool";
    case BinaryTypeEncodingType::Short:
      return "short";
    case BinaryTypeEncodingType::UShort:
      return "ushort";
    case BinaryTypeEncodingType::Int:
      return "int";
    case BinaryTypeEncodingType::UInt:
      return "uint";
    case BinaryTypeEncodingType::Long:
      return "long";
    case BinaryTypeEncodingType::ULong:
      return "ulong";
    case BinaryTypeEncodingType::LongLong:
      return "longlong";
    case BinaryTypeEncodingType::ULongLong:
      return "ulonglong";
    case BinaryTypeEncodingType::Char:
      return "char";
    case BinaryTypeEncodingType::UChar:
      return "uchar";
    case BinaryTypeEncodingType::Unichar:
      return "unichar";
    case BinaryTypeEncodingType::CharS:
      return "char_s";
    case BinaryTypeEncodingType::CString:
      return "cstring";
    case BinaryTypeEncodingType::Float:
      return "float";
    case BinaryTypeEncodingType::Double:
      return "double";
    case BinaryTypeEncodingType::VaList:
      return "va_list";
    case BinaryTypeEncodingType::Selector:
      return "selector";
    case BinaryTypeEncodingType::Class:
      return "class";
    case BinaryTypeEncodingType::ProtocolType:
      return "protocol";
    case BinaryTypeEncodingType::InstanceType:
      return "instancetype";
    default:
      return nullptr;
  }
}

class Describer {
 public:
  Describer(const uint8_t* bytes, size_t size) : bytes_(bytes), size_(size) {}

  std::string describe() {
    readTables();
    std::string result = header_ + modules_;
    std::multimap<std::string, std::string> declarations;
    for (const auto& [offset, name] : declarations_) {
      try {
        declarations.emplace(name, describeDeclaration(offset));
      } catch (const std::runtime_error& failure) {
        Cursor::fail(name + ": " + failure.what());
      }
    }
    for (const auto& [name, text] : declarations) {
      result += text;
    }
    return result;
  }

 private:
  Cursor atFile(size_t position) const {
    return Cursor(bytes_, size_, position);
  }

  Cursor at(int32_t offset) const {
    if (offset <= 0) Cursor::fail("an offset is null or negative");
    return Cursor(bytes_, size_, heap_ + static_cast<size_t>(offset));
  }

  std::string string(int32_t offset) const { return at(offset).string(); }

  std::vector<int32_t> array(Cursor cursor) const {
    std::vector<int32_t> result(cursor.count());
    for (int32_t& element : result) element = cursor.i32();
    return result;
  }

  std::vector<int32_t> optionalArray(int32_t offset) const {
    return offset == 0 ? std::vector<int32_t>() : array(at(offset));
  }

  void readTables() {
    Cursor cursor = atFile(0);
    for (char expected : kMagic) {
      if (cursor.u8() != static_cast<uint8_t>(expected)) {
        Cursor::fail("not a metadata file");
      }
    }
    uint16_t version = cursor.u16();
    if (version != kVersion) {
      Cursor::fail("version " + std::to_string(version) + ", not " +
                   std::to_string(kVersion));
    }
    model_.pointerSize = cursor.u8();
    model_.longSize = cursor.u8();
    model_.longLongAlignment = cursor.u8();
    model_.doubleAlignment = cursor.u8();
    cursor.u16();
    header_ = "pointer=" + std::to_string(model_.pointerSize) +
              " long=" + std::to_string(model_.longSize) +
              " longlong-align=" + std::to_string(model_.longLongAlignment) +
              " double-align=" + std::to_string(model_.doubleAlignment) + "\n";

    std::vector<std::vector<int32_t>> tables;
    for (int i = 0; i < 5; ++i) {
      tables.push_back(array(cursor));
      cursor = atFile(cursor.position() + 4 + 4 * tables.back().size());
    }
    heap_ = cursor.position();
    moduleOffsets_ = tables[3];
    classNames_ = tables[4];

    for (int32_t offset : moduleOffsets_) {
      modules_ += describeModule(offset);
    }
    for (int table = 0; table < 3; ++table) {
      const std::vector<int32_t>& buckets = tables[table];
      for (size_t bucket = 0; bucket < buckets.size(); ++bucket) {
        for (int32_t offset : optionalArray(buckets[bucket])) {
          Names names = this->names(offset);
          const std::string& name = table == 0 ? names.jsName : names.name;
          bool isFound =
              hashName(name) % buckets.size() == bucket ||
              (table != 0 && !names.demangledName.empty() &&
               hashName(names.demangledName) % buckets.size() == bucket);
          if (!isFound) Cursor::fail(name + " is in the wrong bucket");
          if (table == 0) {
            declarations_[offset] = names.jsName;
          } else {
            (table == 1 ? protocols_ : natives_).insert(offset);
          }
        }
      }
    }
    // Every declaration is found by its JS name, and by its native one where
    // that differs.
    for (const auto& [offset, unused] : declarations_) {
      Names names = this->names(offset);
      uint8_t type = names.flags & 0x7;
      bool isNative =
          type == BinaryMetaType::Interface ||
          (type != BinaryMetaType::Protocol && names.name != names.jsName);
      if ((type == BinaryMetaType::Protocol && !protocols_.count(offset)) ||
          (isNative && !natives_.count(offset))) {
        Cursor::fail(names.name + " is missing from a native table");
      }
    }
  }

  struct Names {
    uint16_t flags = 0;
    uint8_t introduced = 0;
    std::string jsName;
    std::string name;
    std::string demangledName;
  };

  Names names(Cursor& cursor) const {
    Names result;
    result.flags = cursor.u16();
    result.introduced = cursor.u8();
    int32_t offset = cursor.i32();
    if ((result.flags &
         (BinaryFlags::HasName | BinaryFlags::HasDemangledName)) == 0) {
      result.jsName = result.name = string(offset);
      return result;
    }
    Cursor list = at(offset);
    result.jsName = string(list.i32());
    result.name = result.flags & BinaryFlags::HasName ? string(list.i32())
                                                      : result.jsName;
    if (result.flags & BinaryFlags::HasDemangledName) {
      result.demangledName = string(list.i32());
    }
    return result;
  }

  Names names(int32_t offset) const {
    Cursor cursor = at(offset);
    return names(cursor);
  }

  std::string moduleName(uint16_t index) const {
    if (index >= moduleOffsets_.size()) Cursor::fail("no such module");
    Cursor cursor = at(moduleOffsets_[index]);
    cursor.u8();
    return string(cursor.i32());
  }

  std::string describeModule(int32_t offset) const {
    Cursor cursor = at(offset);
    uint8_t flags = cursor.u8();
    std::string result = "module " + string(cursor.i32());
    if (flags & ModuleFlags::IsFramework) result += " framework";
    if (flags & ModuleFlags::IsSystem) result += " system";
    for (int32_t library : array(at(cursor.i32()))) {
      Cursor libraryCursor = at(library);
      result += libraryCursor.u8() & 1 ? " framework=" : " library=";
      result += string(libraryCursor.i32());
    }
    if (flags & ModuleFlags::HasReexports) {
      for (int32_t name : array(at(cursor.i32()))) {
        result += " reexports=" + string(name);
      }
    }
    return result + "\n";
  }

  static std::string attributes(const Names& names, uint16_t commonFlags) {
    std::string result;
    if (names.name != names.jsName) result += " name=" + names.name;
    if (!names.demangledName.empty()) {
      result += " demangled=" + names.demangledName;
    }
    if (names.introduced != 0) {
      result += " introduced=" + std::to_string(names.introduced);
    }
    uint16_t flags = static_cast<uint16_t>(
        names.flags &
        ~(commonFlags | BinaryFlags::HasName | BinaryFlags::HasDemangledName));
    for (int bit = 0; bit < 16; ++bit) {
      if (flags >> bit & 1) result += " flag" + std::to_string(bit);
    }
    return result;
  }

  std::string protocolNames(int32_t offset) const {
    std::string result;
    for (int32_t name : optionalArray(offset)) {
      result += (result.empty() ? "<" : ", ") + string(name);
    }
    return result.empty() ? result : result + ">";
  }

  std::string describeLayout(Cursor& cursor, size_t fieldCount) const {
    std::string result = "size=" + std::to_string(cursor.varint());
    result += " align=" + std::to_string(cursor.varint()) + " at";
    for (size_t i = 0; i < fieldCount; ++i) {
      uint64_t value = cursor.varint();
      uint64_t bits = value >> 1;
      result += " " + std::to_string(bits / 8);
      if (value & 1) {
        result += "." + std::to_string(bits % 8) + "/" +
                  std::to_string(cursor.varint());
      } else if (bits % 8 != 0) {
        Cursor::fail("a field that is not a bitfield starts inside a byte");
      }
    }
    return result;
  }

  std::string signature(Cursor& cursor, size_t count) const {
    std::vector<std::string> types;
    for (size_t i = 0; i < count; ++i) types.push_back(type(cursor));
    if (types.empty()) Cursor::fail("a signature has no result");
    std::string result = "(";
    for (size_t i = 1; i < types.size(); ++i) {
      result += (i > 1 ? ", " : "") + types[i];
    }
    return result + ") -> " + types[0];
  }

  std::string type(Cursor& cursor) const {
    uint8_t encoding = cursor.u8();
    if (const char* name = simpleName(encoding)) return name;
    switch (encoding) {
      case BinaryTypeEncodingType::Id:
        return "id" + protocolNames(cursor.i32());
      case BinaryTypeEncodingType::ConstantArray:
      case BinaryTypeEncodingType::Vector: {
        std::string length = std::to_string(cursor.i32());
        return (encoding == BinaryTypeEncodingType::Vector ? "vector" : "") +
               ("[" + length + "]") + type(cursor);
      }
      case BinaryTypeEncodingType::IncompleteArray:
        return "[]" + type(cursor);
      case BinaryTypeEncodingType::InterfaceDeclarationReference: {
        std::string name = string(cursor.i32());
        return "interface " + name + protocolNames(cursor.i32());
      }
      case BinaryTypeEncodingType::InterfaceIndexReference: {
        uint16_t index = cursor.u16();
        if (index >= classNames_.size()) Cursor::fail("no such class name");
        return "interface " + string(classNames_[index]);
      }
      case BinaryTypeEncodingType::StructDeclarationReference:
        return "struct " + string(cursor.i32());
      case BinaryTypeEncodingType::UnionDeclarationReference:
        return "union " + string(cursor.i32());
      case BinaryTypeEncodingType::Pointer:
        return "*" + type(cursor);
      case BinaryTypeEncodingType::Block:
        return "block" + signature(cursor, cursor.u8());
      case BinaryTypeEncodingType::FunctionPointer:
        return "fn" + signature(cursor, cursor.u8());
      case BinaryTypeEncodingType::AnonymousStruct:
      case BinaryTypeEncodingType::AnonymousUnion: {
        size_t count = cursor.u8();
        std::vector<std::string> names;
        for (size_t i = 0; i < count; ++i) {
          names.push_back(string(cursor.i32()));
        }
        std::string result = encoding == BinaryTypeEncodingType::AnonymousStruct
                                 ? "struct {"
                                 : "union {";
        for (size_t i = 0; i < count; ++i) {
          result += (i > 0 ? ", " : "") + names[i] + ": " + type(cursor);
        }
        if (cursor.u8() != 0) {
          result += "; " + describeLayout(cursor, count);
        }
        return result + "}";
      }
      default:
        Cursor::fail("unknown type " + std::to_string(encoding));
    }
  }

  std::string signatureAt(int32_t offset) const {
    Cursor cursor = at(offset);
    size_t count = cursor.count();
    return signature(cursor, count);
  }

  std::string describeEnum(Cursor cursor) const {
    std::string result;
    while (uint64_t run = cursor.varint()) {
      for (uint64_t i = 0; i < run >> 1; ++i) {
        if (run & 1) {
          size_t position = cursor.position() - heap_;
          Names constant = names(cursor);
          cursor.u16();
          result += "  " + constant.jsName + " = " +
                    integer(cursor.signedVarint(), constant.flags);
          if (!declarations_.count(static_cast<int32_t>(position))) {
            Cursor::fail(constant.jsName + " is not registered");
          }
        } else {
          result += "  ." + string(cursor.i32());
          result += " = " + std::to_string(cursor.signedVarint());
        }
        result += "\n";
      }
    }
    return result;
  }

  static std::string integer(int64_t value, uint16_t flags) {
    return flags & BinaryFlags::JsCodeIsUnsigned
               ? std::to_string(static_cast<uint64_t>(value))
               : std::to_string(value);
  }

  std::string describeMember(Cursor cursor, const std::string& kind,
                             uint16_t module) const {
    Names names = this->names(cursor);
    std::string result = "  " + kind + names.jsName + attributes(names, 0);
    if (names.flags & BinaryFlags::MemberHasModule) module = cursor.u16();
    return result + " in " + moduleName(module);
  }

  std::string describeMethod(int32_t offset, const std::string& kind,
                             uint16_t module) const {
    Cursor cursor = at(offset);
    std::string result = describeMember(cursor, kind, module);
    Names names = this->names(cursor);
    if (names.flags & BinaryFlags::MemberHasModule) cursor.u16();
    result += " " + signatureAt(cursor.i32());
    if (names.flags & BinaryFlags::MethodHasConstructorTokens) {
      result += " tokens=" + string(cursor.i32());
    }
    return result + "\n";
  }

  std::string describeProperty(int32_t offset, const std::string& kind,
                               uint16_t module) const {
    Cursor cursor = at(offset);
    std::string result = describeMember(cursor, kind, module);
    Names names = this->names(cursor);
    if (names.flags & BinaryFlags::MemberHasModule) module = cursor.u16();
    if (names.flags & (BinaryFlags::PropertyGetterIsImplied |
                       BinaryFlags::PropertySetterIsImplied)) {
      result += " " + signatureAt(cursor.i32());
    }
    result += "\n";
    if (names.flags & BinaryFlags::PropertyHasGetterRecord) {
      result += "  " + describeMethod(cursor.i32(), "get ", module);
    }
    if (names.flags & BinaryFlags::PropertyHasSetterRecord) {
      result += "  " + describeMethod(cursor.i32(), "set ", module);
    }
    return result;
  }

  std::string describeDeclaration(int32_t offset) const {
    Cursor cursor = at(offset);
    Names names = this->names(cursor);
    uint16_t module = cursor.u16();
    std::string head = names.jsName + " in " + moduleName(module);
    switch (names.flags & 0x7) {
      case BinaryMetaType::Struct:
      case BinaryMetaType::Union: {
        std::string result =
            ((names.flags & 0x7) == BinaryMetaType::Struct ? "struct "
                                                           : "union ") +
            head + attributes(names, 0x7 | BinaryFlags::RecordHasLayout) + "\n";
        std::vector<int32_t> fields = array(at(cursor.i32()));
        Cursor encodings = at(cursor.i32());
        if (encodings.count() != fields.size()) {
          Cursor::fail(names.jsName + " has fields without a type");
        }
        for (int32_t field : fields) {
          std::string name = string(field);
          result += "  " + (name.empty() ? "-" : name) + ": " +
                    type(encodings) + "\n";
        }
        if (names.flags & BinaryFlags::RecordHasLayout) {
          result += "  layout " + describeLayout(cursor, fields.size()) + "\n";
        }
        return result;
      }
      case BinaryMetaType::Function:
        return "function " + head + attributes(names, 0x7) + " " +
               signatureAt(cursor.i32()) + "\n";
      case BinaryMetaType::Var: {
        Cursor encoding = at(cursor.i32());
        return "variable " + head + attributes(names, 0x7) + " " +
               type(encoding) + "\n";
      }
      case BinaryMetaType::JsCode: {
        std::string text =
            attributes(names, 0x7 | BinaryFlags::JsCodeIsEnumTable |
                                  BinaryFlags::JsCodeIsInteger |
                                  BinaryFlags::JsCodeIsUnsigned);
        if (names.flags & BinaryFlags::JsCodeIsEnumTable) {
          return "enum " + head + text + "\n" + describeEnum(cursor);
        }
        return "constant " + head + text + " = " +
               (names.flags & BinaryFlags::JsCodeIsInteger
                    ? integer(cursor.signedVarint(), names.flags)
                    : string(cursor.i32())) +
               "\n";
      }
      case BinaryMetaType::Interface:
      case BinaryMetaType::Protocol: {
        bool isInterface = (names.flags & 0x7) == BinaryMetaType::Interface;
        std::string members;
        for (const char* kind : {"- ", "+ "}) {
          for (int32_t method : optionalArray(cursor.i32())) {
            members += describeMethod(method, kind, module);
          }
        }
        for (const char* kind : {"-@ ", "+@ "}) {
          for (int32_t property : optionalArray(cursor.i32())) {
            members += describeProperty(property, kind, module);
          }
        }
        std::string protocols = protocolNames(cursor.i32());
        int16_t initializers = static_cast<int16_t>(cursor.u16());
        std::string result = (isInterface ? "interface " : "protocol ") + head +
                             attributes(names, 0x7) + protocols;
        if (initializers >= 0) {
          result += " initializers=" + std::to_string(initializers);
        }
        if (isInterface) {
          int32_t base = cursor.i32();
          if (base != 0) result += " extends " + string(base);
        }
        return result + "\n" + members;
      }
      default:
        Cursor::fail(names.jsName + " has no type");
    }
  }

  const uint8_t* bytes_;
  size_t size_;
  size_t heap_ = 0;
  DataModel model_;
  std::string header_;
  std::string modules_;
  std::vector<int32_t> moduleOffsets_;
  std::vector<int32_t> classNames_;
  // The JS names in the first table, and the offsets in the other two
  std::map<int32_t, std::string> declarations_;
  std::set<int32_t> protocols_;
  std::set<int32_t> natives_;
};

}  // namespace

bool describe(const uint8_t* bytes, size_t size, std::string& result,
              std::string& error) {
  try {
    result = Describer(bytes, size).describe();
    return true;
  } catch (const std::runtime_error& failure) {
    error = failure.what();
    return false;
  }
}

}  // namespace metagen::binary
