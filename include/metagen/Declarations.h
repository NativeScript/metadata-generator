#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <variant>
#include <vector>

#include "metagen/binary/Layout.h"

namespace metagen {

enum class TypeKind : uint8_t {
  Void,
  Bool,
  // Plain `char`, whose sign depends on the target. A pointer to it is a
  // string.
  Char,
  SignedChar,
  UnsignedChar,
  Short,
  UnsignedShort,
  Int,
  UnsignedInt,
  Long,
  UnsignedLong,
  LongLong,
  UnsignedLongLong,
  Float,
  Double,
  LongDouble,
  VaList,
  // elements: the pointee
  Pointer,
  // elements: the result, then the parameters
  Function,
  // elements: the element type
  Array,
  // A struct or union, by name
  Record,
  Enum,
  // A type an Extension read
  Extended,
  // A type the model has no representation for, such as a vector
  Unsupported,
};

struct Type {
  TypeKind kind = TypeKind::Void;
  bool isConst = false;
  // Function: takes more arguments than its parameters
  bool isVariadic = false;
  // Array: the length, or -1 for a flexible array member
  int64_t count = 0;
  // Record and Enum: the name in Declarations. Extended and Unsupported: how
  // the type is written.
  std::string name;
  // The typedef the type is written as, or empty
  std::string typedefName;
  std::vector<Type> elements;
};

struct Declaration {
  std::string name;
  // The version of the target's platform that added it, or empty
  std::string introduced;
  // What extensions add, in the order they add it
  std::vector<std::string> facts;
};

struct Function : Declaration {
  // The name to pass to dlsym() or GetProcAddress()
  std::string symbol;
  Type type;
  // One per parameter, empty where the header gives none
  std::vector<std::string> parameterNames;
  // The library exports no symbol for it: it exists only as source.
  bool isInline = false;
};

struct Variable : Declaration {
  std::string symbol;
  Type type;
};

struct Field {
  // Empty for a member that is an unnamed struct or union
  std::string name;
  Type type;
  int64_t offsetInBits = 0;
  // -1 when it is not a bitfield
  int bitWidth = -1;
};

struct Record : Declaration {
  bool isUnion = false;
  // Without a definition the record can only be pointed to
  bool isComplete = false;
  // Declared by one of the library's own headers. The others are here because
  // the library's declarations use them.
  bool isExported = false;
  // C gives it no name: it has that of the field or variable it is declared in.
  bool isUnnamed = false;
  int64_t size = 0;
  int64_t alignment = 0;
  std::vector<Field> fields;
};

struct EnumConstant {
  std::string name;
  std::string introduced;
  // Two's complement; unsigned when the enum's type is
  int64_t value = 0;
};

struct Enum : Declaration {
  bool isExported = false;
  bool isUnnamed = false;
  Type type;
  std::vector<EnumConstant> constants;
};

// Of an exported header, except one that only gives a struct, union or enum its
// name
struct Typedef : Declaration {
  Type type;
};

// A macro, a `static const` variable, or a constant of an unnamed enum
struct Constant : Declaration {
  // An integer is unsigned only when it does not fit in int64_t.
  std::variant<int64_t, uint64_t, double, std::string> value;
};

// A declaration that C does not have, read by an Extension
struct ExtendedDeclaration : Declaration {
  virtual ~ExtendedDeclaration() = default;
  virtual std::string kind() const = 0;
  // What dump() prints after the kind and the name. May span lines.
  virtual std::string dump() const = 0;
};

// Something a header declares that the output leaves out. Macros that are not
// constants are not listed.
struct Skipped {
  std::string name;
  std::string reason;
};

// What a library declares for one target, each list sorted by name
struct Declarations {
  std::string target;
  binary::DataModel dataModel;
  // Of plain `char`
  bool isCharSigned = true;
  bool isLongDoubleDouble = false;
  std::vector<Function> functions;
  std::vector<Variable> variables;
  std::vector<Constant> constants;
  std::vector<Record> records;
  std::vector<Enum> enums;
  std::vector<Typedef> typedefs;
  std::vector<std::unique_ptr<ExtendedDeclaration>> extended;
  std::vector<Skipped> skipped;
};

}  // namespace metagen
