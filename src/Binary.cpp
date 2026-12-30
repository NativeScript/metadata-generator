#include "metagen/Binary.h"

#include <charconv>
#include <cmath>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <unordered_map>

#include "metagen/binary/BinaryWriter.h"
#include "metagen/binary/MetaFile.h"
#include "metagen/binary/Structures.h"

namespace metagen {

namespace {

using binary::BinaryFlags;
using binary::BinaryTypeEncodingType;
using binary::MetaFileOffset;
using Encoding = std::unique_ptr<binary::TypeEncoding>;

BinaryTypeEncodingType numberEncoding(TypeKind kind) {
  switch (kind) {
    case TypeKind::SignedChar:
      return BinaryTypeEncodingType::Char;
    case TypeKind::UnsignedChar:
      return BinaryTypeEncodingType::UChar;
    case TypeKind::Short:
      return BinaryTypeEncodingType::Short;
    case TypeKind::UnsignedShort:
      return BinaryTypeEncodingType::UShort;
    case TypeKind::Int:
      return BinaryTypeEncodingType::Int;
    case TypeKind::UnsignedInt:
      return BinaryTypeEncodingType::UInt;
    case TypeKind::Long:
      return BinaryTypeEncodingType::Long;
    case TypeKind::UnsignedLong:
      return BinaryTypeEncodingType::ULong;
    case TypeKind::LongLong:
      return BinaryTypeEncodingType::LongLong;
    case TypeKind::UnsignedLongLong:
      return BinaryTypeEncodingType::ULongLong;
    case TypeKind::Float:
      return BinaryTypeEncodingType::Float;
    case TypeKind::Double:
      return BinaryTypeEncodingType::Double;
    default:
      throw std::logic_error("not a number");
  }
}

binary::RecordLayout layoutOf(const Record& record) {
  binary::RecordLayout result;
  result.size = static_cast<uint64_t>(record.size);
  result.alignment = static_cast<uint32_t>(record.alignment);
  for (const Field& field : record.fields) {
    result.fields.push_back(
        {static_cast<uint64_t>(field.offsetInBits), field.bitWidth});
  }
  return result;
}

class Serializer {
 public:
  Serializer(const Exports& exports, const ModuleOptions& module)
      : exports_(exports),
        file_((exports.functions.size() + exports.variables.size() +
               exports.constants.size() + exports.records.size() +
               exports.enums.size()) /
                  10,
              exports.declarations().dataModel),
        writer_(file_.heap_writer()),
        isAndroid_(exports.declarations().target.find("android") !=
                   std::string::npos) {
    writeModule(module);
  }

  binary::Bytes write() {
    for (const Function* function : exports_.functions) write(*function);
    for (const Variable* variable : exports_.variables) write(*variable);
    for (const Record* record : exports_.records) write(*record);
    for (const Enum* enumeration : exports_.enums) write(*enumeration);
    for (const Constant& constant : exports_.constants) write(constant);
    return file_.finish();
  }

 private:
  void writeModule(const ModuleOptions& module) {
    binary::ModuleMeta meta;
    if (module.isSystem) meta._flags |= binary::ModuleFlags::IsSystem;
    meta._name = writer_.push_string(module.name);
    std::vector<MetaFileOffset> libraries;
    for (const std::string& library : module.libraries) {
      binary::LibraryMeta libraryMeta;
      libraryMeta._name = writer_.push_string(library);
      libraries.push_back(libraryMeta.save(writer_));
    }
    meta._libraries = writer_.push_binaryArray(libraries);
    file_.registerInTopLevelModulesTable(module.name, meta.save(writer_));
  }

  // On Android the byte is the API level, elsewhere the major version times
  // eight plus the minor one. 0 when it does not fit.
  uint8_t introduced(const std::string& version) const {
    if (version.empty()) return 0;
    int major = 0;
    int minor = 0;
    const char* end = version.data() + version.size();
    const auto parsed = std::from_chars(version.data(), end, major);
    if (parsed.ptr != end) std::from_chars(parsed.ptr + 1, end, minor);
    const int result = isAndroid_ ? major : major * 8 + minor;
    return result <= UINT8_MAX && minor < 8 ? static_cast<uint8_t>(result) : 0;
  }

  // `name` is the native one: a symbol, or a tag as the header has it.
  void writeNames(const std::string& jsName, const std::string& name,
                  const std::string& version, binary::Meta& meta) {
    meta._introduced = introduced(version);
    if (jsName == name) {
      meta._names = writer_.push_string(jsName);
    } else {
      meta._flags |= BinaryFlags::HasName;
      meta._names = writer_.push_nameList(
          {writer_.push_string(jsName), writer_.push_string(name)});
    }
  }

  void add(const std::string& jsName, const std::string& name,
           binary::Meta& meta) {
    file_.registerInGlobalTables(
        static_cast<binary::BinaryMetaType>(meta._flags & 0x7),
        {jsName, name, ""}, meta.save(writer_));
  }

  void write(const Function& function) {
    binary::FunctionMeta meta;
    writeNames(function.name, function.symbol, function.introduced, meta);
    std::vector<Encoding> signature;
    for (const Type& type : function.type.elements) {
      signature.push_back(encode(type));
    }
    meta._encoding = save(signature);
    add(function.name, function.symbol, meta);
  }

  void write(const Variable& variable) {
    binary::VarMeta meta;
    writeNames(variable.name, variable.symbol, variable.introduced, meta);
    meta._encoding = encode(variable.type)->save(writer_);
    add(variable.name, variable.symbol, meta);
  }

  void write(const Record& record) {
    if (record.isUnion) {
      binary::UnionMeta meta;
      write(record, meta);
    } else {
      binary::StructMeta meta;
      write(record, meta);
    }
  }

  void write(const Record& record, binary::RecordMeta& meta) {
    const std::string& jsName = exports_.nameOf(record);
    writeNames(jsName, nativeName(record.name), record.introduced, meta);
    std::vector<MetaFileOffset> names;
    std::vector<Encoding> encodings;
    for (const Field& field : record.fields) {
      names.push_back(writer_.push_string(field.name));
      encodings.push_back(encode(field.type));
    }
    meta._fieldNames = writer_.push_binaryArray(names);
    meta._fieldsEncodings = save(encodings);
    meta.setLayout(layoutToStore(layoutOf(record), record.isUnion, encodings,
                                 file_.dataModel()));
    add(jsName, nativeName(record.name), meta);
  }

  // The members are the stripped names, then the full ones, which are global
  // constants too.
  void write(const Enum& enumeration) {
    const std::string& jsName = exports_.nameOf(enumeration);
    binary::EnumMeta meta;
    writeNames(jsName, nativeName(enumeration.name), enumeration.introduced,
               meta);

    std::unordered_map<std::string, size_t> positions;
    for (const EnumMember& member : exports_.strippedMembers(enumeration)) {
      auto [position, isNew] =
          positions.emplace(member.name, meta._members.size());
      if (isNew) {
        meta._members.emplace_back();
        meta._members.back().name = writer_.push_string(member.name);
      }
      meta._members[position->second].constant._value = member.value;
    }
    const bool isUnsigned = enumeration.type.kind == TypeKind::UnsignedLong ||
                            enumeration.type.kind == TypeKind::UnsignedLongLong;
    for (const EnumConstant& constant : enumeration.constants) {
      auto [position, isNew] =
          positions.emplace(constant.name, meta._members.size());
      if (isNew) meta._members.emplace_back();
      binary::EnumMeta::Member& member = meta._members[position->second];
      member.isConstant = true;
      member.constant._value = constant.value;
      if (isUnsigned && constant.value < 0) {
        member.constant._flags |= BinaryFlags::JsCodeIsUnsigned;
      }
      writeNames(constant.name, constant.name, constant.introduced,
                 member.constant);
    }

    const MetaFileOffset offset = meta.save(writer_);
    file_.registerInGlobalTables(binary::BinaryMetaType::JsCode,
                                 {jsName, nativeName(enumeration.name), ""},
                                 offset);
    size_t constant = 0;
    for (const EnumConstant& value : enumeration.constants) {
      constant = positions.at(value.name);
      file_.registerInGlobalTables(binary::BinaryMetaType::JsCode,
                                   {value.name, value.name, ""},
                                   meta._members[constant].offset);
    }
  }

  void write(const Constant& constant) {
    const auto* signedValue = std::get_if<int64_t>(&constant.value);
    const auto* unsignedValue = std::get_if<uint64_t>(&constant.value);
    if (signedValue != nullptr || unsignedValue != nullptr) {
      binary::IntegerMeta meta;
      writeNames(constant.name, constant.name, constant.introduced, meta);
      if (signedValue != nullptr) {
        meta._value = *signedValue;
      } else {
        meta._value = static_cast<int64_t>(*unsignedValue);
        meta._flags |= BinaryFlags::JsCodeIsUnsigned;
      }
      add(constant.name, constant.name, meta);
      return;
    }
    binary::JsCodeMeta meta;
    writeNames(constant.name, constant.name, constant.introduced, meta);
    meta._jsCode = writer_.push_string(toJavaScript(constant));
    add(constant.name, constant.name, meta);
  }

  static void write(const std::vector<Encoding>& encodings,
                    binary::BinaryWriter& writer) {
    writer.push_arrayCount(
        static_cast<binary::MetaArrayCount>(encodings.size()));
    for (const Encoding& encoding : encodings) encoding->save(writer);
  }

  // Identical lists are written once.
  MetaFileOffset save(const std::vector<Encoding>& encodings) {
    auto bytes = std::make_shared<binary::Bytes>();
    binary::BinaryWriter scratch(bytes);
    write(encodings, scratch);
    const std::string key(bytes->begin(), bytes->end());
    MetaFileOffset offset = 0;
    if (!file_.tryGetEncodingList(key, offset)) {
      offset = writer_.currentPosition();
      write(encodings, writer_);
      file_.recordEncodingList(key, offset);
    }
    return offset;
  }

  Encoding encode(const Type& type) {
    const Shape shape = exports_.shape(type);
    switch (shape.kind) {
      case Shape::Void:
        return simple(BinaryTypeEncodingType::Void);
      case Shape::Bool:
        return simple(BinaryTypeEncodingType::Bool);
      case Shape::Number:
        return simple(numberEncoding(shape.number));
      case Shape::CString:
        return simple(BinaryTypeEncodingType::CString);
      case Shape::VoidPointer:
        return pointer(simple(BinaryTypeEncodingType::Void));
      case Shape::Pointer:
        return pointer(encode(*shape.element));
      case Shape::FunctionPointer: {
        auto result = std::make_unique<binary::FunctionEncoding>();
        if (shape.element->elements.size() > UINT8_MAX) {
          throw std::runtime_error("a function pointer has too many arguments");
        }
        result->_encodingsCount =
            static_cast<uint8_t>(shape.element->elements.size());
        for (const Type& element : shape.element->elements) {
          result->_encodings.push_back(encode(element));
        }
        return result;
      }
      case Shape::Array: {
        auto result = std::make_unique<binary::ConstantArrayEncoding>();
        result->_size = static_cast<int32_t>(shape.count);
        result->_elementType = encode(*shape.element);
        return result;
      }
      case Shape::FlexibleArray: {
        auto result = std::make_unique<binary::IncompleteArrayEncoding>();
        result->_elementType = encode(*shape.element);
        return result;
      }
      case Shape::Record: {
        auto result = std::make_unique<binary::RecordReferenceEncoding>(
            shape.record->isUnion
                ? BinaryTypeEncodingType::UnionDeclarationReference
                : BinaryTypeEncodingType::StructDeclarationReference);
        result->_name = writer_.push_string(exports_.nameOf(*shape.record));
        result->_layout = {static_cast<uint64_t>(shape.record->size),
                           static_cast<uint32_t>(shape.record->alignment)};
        return result;
      }
      case Shape::UnnamedRecord:
        return unnamedRecord(*shape.record);
      case Shape::Enum:
        return encode(shape.enumeration->type);
    }
    throw std::logic_error("unknown shape");
  }

  static Encoding simple(BinaryTypeEncodingType type) {
    return std::make_unique<binary::TypeEncoding>(type);
  }

  static Encoding pointer(Encoding target) {
    auto result = std::make_unique<binary::PointerEncoding>();
    result->_target = std::move(target);
    return result;
  }

  Encoding unnamedRecord(const Record& record) {
    auto result = std::make_unique<binary::AnonymousRecordEncoding>(
        record.isUnion ? BinaryTypeEncodingType::AnonymousUnion
                       : BinaryTypeEncodingType::AnonymousStruct);
    result->_fieldsCount = static_cast<uint8_t>(record.fields.size());
    for (const Field& field : record.fields) {
      result->_fieldNames.push_back(writer_.push_string(field.name));
      result->_fieldEncodings.push_back(encode(field.type));
    }
    result->_layout = layoutToStore(layoutOf(record), record.isUnion,
                                    result->_fieldEncodings, file_.dataModel());
    return result;
  }

  const Exports& exports_;
  binary::MetaFile file_;
  binary::BinaryWriter writer_;
  bool isAndroid_;
};

struct ToJavaScript {
  std::string operator()(int64_t value) const { return std::to_string(value); }
  std::string operator()(uint64_t value) const { return std::to_string(value); }
  std::string operator()(double value) const {
    if (std::isnan(value)) return "NaN";
    if (std::isinf(value)) return value < 0 ? "-Infinity" : "Infinity";
    char text[32];
    std::snprintf(text, sizeof(text), "%.17g", value);
    return text;
  }
  // Bytes above 0x7f stay as they are: the source is UTF-8, as are the strings
  // of nearly every header.
  std::string operator()(const std::string& value) const {
    std::string result = "\"";
    for (char character : value) {
      const auto byte = static_cast<unsigned char>(character);
      if (character == '"' || character == '\\') {
        result += '\\';
        result += character;
      } else if (byte < 0x20 || byte == 0x7f) {
        char escape[8];
        std::snprintf(escape, sizeof(escape), "\\x%02x", byte);
        result += escape;
      } else {
        result += character;
      }
    }
    return result + "\"";
  }
};

}  // namespace

binary::Bytes toBinary(const Exports& exports, const ModuleOptions& module) {
  return Serializer(exports, module).write();
}

std::string toJavaScript(const Constant& constant) {
  return std::visit(ToJavaScript(), constant.value);
}

}  // namespace metagen
