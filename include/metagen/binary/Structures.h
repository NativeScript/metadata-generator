#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "metagen/binary/Layout.h"

// The records of the binary metadata format. It has no dependency on the
// reader or on libclang, and compiles as C++17 without RTTI, so that a
// generator with a model of its own can write the format too.
namespace metagen::binary {

// Relative to the start of the heap; 0 is null.
using MetaFileOffset = int32_t;
using MetaArrayCount = int32_t;

class BinaryWriter;

// Append only: runtimes mirror it by position.
enum BinaryTypeEncodingType : uint8_t {
  Void,
  Bool,
  Short,
  UShort,
  Int,
  UInt,
  Long,
  ULong,
  LongLong,
  ULongLong,
  Char,
  UChar,
  Unichar,
  CharS,
  CString,
  Float,
  Double,
  InterfaceDeclarationReference,
  StructDeclarationReference,
  UnionDeclarationReference,
  Pointer,
  VaList,
  Selector,
  Class,
  ProtocolType,
  InstanceType,
  Id,
  ConstantArray,
  IncompleteArray,
  FunctionPointer,
  Block,
  AnonymousStruct,
  AnonymousUnion,
  Vector,
  InterfaceIndexReference
};

// Stored in the lowest three bits of the flags
enum BinaryMetaType : uint8_t {
  Undefined = 0,
  Struct,
  Union,
  Function,
  JsCode,
  Var,
  Interface,
  Protocol
};

enum ModuleFlags : uint8_t {
  IsFramework = 1 << 0,
  IsSystem = 1 << 1,
  // The module carries the top-level modules it re-exports.
  HasReexports = 1 << 2,
};

enum BinaryFlags : uint16_t {
  // Common
  HasDemangledName = 1 << 8,
  HasName = 1 << 7,
  IsIosAppExtensionAvailable = 1 << 6,
  // Function
  FunctionIsVariadic = 1 << 5,
  FunctionOwnsReturnedCocoaObject = 1 << 4,
  FunctionReturnsUnmanaged = 1 << 3,
  // Struct and Union
  // The record ends with a layout: it is not defaultLayout().
  RecordHasLayout = 1 << 3,
  // Member
  MemberIsOptional = 1 << 0,
  // Method
  MethodIsInitializer = 1 << 1,
  MethodIsVariadic = 1 << 2,
  MethodIsNullTerminatedVariadic = 1 << 3,
  MethodOwnsReturnedCocoaObject = 1 << 4,
  MethodHasErrorOutParameter = 1 << 5,
  MethodHasConstructorTokens = 1 << 9,
  // JsCode
  // The record holds the members of an enum instead of a JS source string.
  JsCodeIsEnumTable = 1 << 10,
  // The record holds an integer instead of a JS source string.
  JsCodeIsInteger = 1 << 11,
  // The integer is the two's complement of an unsigned one that does not fit
  // 63 bits.
  JsCodeIsUnsigned = 1 << 12,
  // Member
  // The member belongs to another module than its class, and carries its index.
  MemberHasModule = 1 << 11,
  // Property. A property stands for a getter it implies, so none of its flags
  // may mean something else on a method.
  PropertyHasGetterRecord = 1 << 2,
  PropertyGetterIsImplied = 1 << 12,
  PropertySetterIsImplied = 1 << 13,
  MethodIsImpliedSetter = 1 << 14,
  PropertyHasSetterRecord = 1 << 15
};

// Each save() writes the record at the writer's position and returns its
// offset.

struct Meta {
  explicit Meta(BinaryMetaType type) : _flags(type) {}
  virtual ~Meta() = default;

  uint16_t _flags = 0;
  uint8_t _introduced = 0;
  MetaFileOffset _names = 0;
  // Index in the module table
  uint16_t _topLevelModule = 0;

  virtual MetaFileOffset save(BinaryWriter& writer);

 protected:
  MetaFileOffset saveHeader(BinaryWriter& writer);
};

struct RecordMeta : Meta {
  using Meta::Meta;

  MetaFileOffset _fieldNames = 0;
  MetaFileOffset _fieldsEncodings = 0;
  // Written only with BinaryFlags::RecordHasLayout
  RecordLayout _layout;

  void setLayout(const std::optional<RecordLayout>& layout);

  MetaFileOffset save(BinaryWriter& writer) override;
};

struct StructMeta : RecordMeta {
  StructMeta() : RecordMeta(BinaryMetaType::Struct) {}
};

struct UnionMeta : RecordMeta {
  UnionMeta() : RecordMeta(BinaryMetaType::Union) {}
};

struct FunctionMeta : Meta {
  FunctionMeta() : Meta(BinaryMetaType::Function) {}

  MetaFileOffset _encoding = 0;

  MetaFileOffset save(BinaryWriter& writer) override;
};

struct JsCodeMeta : Meta {
  JsCodeMeta() : Meta(BinaryMetaType::JsCode) {}

  MetaFileOffset _jsCode = 0;

  MetaFileOffset save(BinaryWriter& writer) override;
};

struct IntegerMeta final : Meta {
  IntegerMeta() : Meta(BinaryMetaType::JsCode) {
    _flags |= BinaryFlags::JsCodeIsInteger;
  }

  int64_t _value = 0;

  MetaFileOffset save(BinaryWriter& writer) override;
};

struct EnumMeta : Meta {
  EnumMeta() : Meta(BinaryMetaType::JsCode) {
    _flags |= BinaryFlags::JsCodeIsEnumTable;
  }

  struct Member {
    // The global constant the member also is, if any; otherwise only its name
    // and value count.
    bool isConstant = false;
    IntegerMeta constant;
    MetaFileOffset name = 0;
    // Where save() wrote the constant
    MetaFileOffset offset = 0;
  };

  std::vector<Member> _members;

  MetaFileOffset save(BinaryWriter& writer) override;
};

struct VarMeta : Meta {
  VarMeta() : Meta(BinaryMetaType::Var) {}

  MetaFileOffset _encoding = 0;

  MetaFileOffset save(BinaryWriter& writer) override;
};

struct MemberMeta : Meta {
  MemberMeta() : Meta(BinaryMetaType::Undefined) {}

  MetaFileOffset save(BinaryWriter& writer) override;
};

struct MethodMeta : MemberMeta {
  MetaFileOffset _encoding = 0;
  MetaFileOffset _constructorTokens = 0;

  MetaFileOffset save(BinaryWriter& writer) override;
};

struct PropertyMeta : MemberMeta {
  // The signature implied accessors are read from: void and the property's
  // type with an implied setter, otherwise the type alone.
  MetaFileOffset _encoding = 0;
  MetaFileOffset _getter = 0;
  MetaFileOffset _setter = 0;

  MetaFileOffset save(BinaryWriter& writer) override;
};

struct BaseClassMeta : Meta {
  using Meta::Meta;

  MetaFileOffset _instanceMethods = 0;
  MetaFileOffset _staticMethods = 0;
  MetaFileOffset _instanceProperties = 0;
  MetaFileOffset _staticProperties = 0;
  MetaFileOffset _protocols = 0;
  int16_t _initializersStartIndex = -1;

  MetaFileOffset save(BinaryWriter& writer) override;
};

struct ProtocolMeta : BaseClassMeta {
  ProtocolMeta() : BaseClassMeta(BinaryMetaType::Protocol) {}
};

struct InterfaceMeta : BaseClassMeta {
  InterfaceMeta() : BaseClassMeta(BinaryMetaType::Interface) {}

  MetaFileOffset _baseName = 0;

  MetaFileOffset save(BinaryWriter& writer) override;
};

struct ModuleMeta {
  uint8_t _flags = 0;
  MetaFileOffset _name = 0;
  MetaFileOffset _libraries = 0;
  // Written only with ModuleFlags::HasReexports
  MetaFileOffset _reexports = 0;

  MetaFileOffset save(BinaryWriter& writer);
};

struct LibraryMeta {
  uint8_t _flags = 0;
  MetaFileOffset _name = 0;

  MetaFileOffset save(BinaryWriter& writer);
};

struct TypeEncoding {
  explicit TypeEncoding(BinaryTypeEncodingType type) : _type(type) {}
  virtual ~TypeEncoding() = default;

  BinaryTypeEncodingType _type;

  virtual MetaFileOffset save(BinaryWriter& writer);

  // As a field. It is what a runtime takes the type for, which is not always
  // what C does: an encoding can stand for a type the format does not have.
  virtual TypeLayout layout(const DataModel& model) const;
};

struct IdEncoding : TypeEncoding {
  IdEncoding() : TypeEncoding(BinaryTypeEncodingType::Id) {}

  MetaFileOffset _protocols = 0;

  MetaFileOffset save(BinaryWriter& writer) override;
};

struct IncompleteArrayEncoding : TypeEncoding {
  IncompleteArrayEncoding()
      : TypeEncoding(BinaryTypeEncodingType::IncompleteArray) {}

  std::unique_ptr<TypeEncoding> _elementType;

  MetaFileOffset save(BinaryWriter& writer) override;
  TypeLayout layout(const DataModel& model) const override;
};

struct ConstantArrayEncoding : TypeEncoding {
  ConstantArrayEncoding()
      : TypeEncoding(BinaryTypeEncodingType::ConstantArray) {}

  int32_t _size = 0;
  std::unique_ptr<TypeEncoding> _elementType;

  MetaFileOffset save(BinaryWriter& writer) override;
  TypeLayout layout(const DataModel& model) const override;
};

struct ExtVectorEncoding : TypeEncoding {
  ExtVectorEncoding() : TypeEncoding(BinaryTypeEncodingType::Vector) {}

  int32_t _size = 0;
  std::unique_ptr<TypeEncoding> _elementType;

  MetaFileOffset save(BinaryWriter& writer) override;
  TypeLayout layout(const DataModel& model) const override;
};

struct DeclarationReferenceEncoding : TypeEncoding {
  using TypeEncoding::TypeEncoding;

  MetaFileOffset _name = 0;

  MetaFileOffset save(BinaryWriter& writer) override;
};

struct RecordReferenceEncoding : DeclarationReferenceEncoding {
  using DeclarationReferenceEncoding::DeclarationReferenceEncoding;

  // Of the record. Not written: it is what layout() returns.
  TypeLayout _layout;

  TypeLayout layout(const DataModel& model) const override;
};

struct InterfaceIndexReferenceEncoding : TypeEncoding {
  InterfaceIndexReferenceEncoding()
      : TypeEncoding(BinaryTypeEncodingType::InterfaceIndexReference) {}

  // In the class name table
  uint16_t _index = 0;

  MetaFileOffset save(BinaryWriter& writer) override;
};

struct InterfaceDeclarationReferenceEncoding : DeclarationReferenceEncoding {
  InterfaceDeclarationReferenceEncoding()
      : DeclarationReferenceEncoding(
            BinaryTypeEncodingType::InterfaceDeclarationReference) {}

  MetaFileOffset _protocols = 0;

  MetaFileOffset save(BinaryWriter& writer) override;
};

struct PointerEncoding : TypeEncoding {
  PointerEncoding() : TypeEncoding(BinaryTypeEncodingType::Pointer) {}

  std::unique_ptr<TypeEncoding> _target;

  MetaFileOffset save(BinaryWriter& writer) override;
};

// The result, then the parameters
struct SignatureEncoding : TypeEncoding {
  using TypeEncoding::TypeEncoding;

  uint8_t _encodingsCount = 0;
  std::vector<std::unique_ptr<TypeEncoding>> _encodings;

  MetaFileOffset save(BinaryWriter& writer) override;
};

struct BlockEncoding : SignatureEncoding {
  BlockEncoding() : SignatureEncoding(BinaryTypeEncodingType::Block) {}
};

struct FunctionEncoding : SignatureEncoding {
  FunctionEncoding()
      : SignatureEncoding(BinaryTypeEncodingType::FunctionPointer) {}
};

struct AnonymousRecordEncoding : TypeEncoding {
  using TypeEncoding::TypeEncoding;

  uint8_t _fieldsCount = 0;
  std::vector<MetaFileOffset> _fieldNames;
  std::vector<std::unique_ptr<TypeEncoding>> _fieldEncodings;
  // Only when it is not defaultLayout()
  std::optional<RecordLayout> _layout;

  MetaFileOffset save(BinaryWriter& writer) override;
  TypeLayout layout(const DataModel& model) const override;
};

// The layout to store with a record of these fields: none when it is
// defaultLayout().
std::optional<RecordLayout> layoutToStore(
    const RecordLayout& layout, bool isUnion,
    const std::vector<std::unique_ptr<TypeEncoding>>& fields,
    const DataModel& model);

}  // namespace metagen::binary
