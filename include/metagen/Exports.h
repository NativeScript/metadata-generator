#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include "metagen/Declarations.h"

namespace metagen {

// What a runtime takes a type for. The binary format and the typings both come
// from it, so they cannot disagree.
struct Shape {
  enum Kind {
    Void,
    Bool,
    Number,
    CString,
    // Also a pointer to something no runtime can read or call
    VoidPointer,
    Pointer,
    FunctionPointer,
    Array,
    FlexibleArray,
    Record,
    // Its fields are part of the type.
    UnnamedRecord,
    Enum,
  } kind = Void;
  // Number
  TypeKind number = TypeKind::Int;
  // Pointer, Array and FlexibleArray: the element. FunctionPointer: the
  // function.
  const Type* element = nullptr;
  int64_t count = 0;
  const metagen::Record* record = nullptr;
  const metagen::Enum* enumeration = nullptr;
};

struct EnumMember {
  std::string name;
  int64_t value = 0;
};

// A tag's name in C. The reader tells those with the same one apart: `name~2`.
std::string nativeName(const std::string& tag);

// The part of a library that a runtime can use, with the names JavaScript sees.
class Exports {
 public:
  explicit Exports(const Declarations& declarations);

  const Declarations& declarations() const { return declarations_; }

  // Records and enums include those of other libraries that this one uses.
  std::vector<const Function*> functions;
  std::vector<const Variable*> variables;
  std::vector<const Record*> records;
  std::vector<const Enum*> enums;
  // With those of unnamed enums
  std::vector<Constant> constants;
  std::vector<Skipped> skipped;

  // C can give a struct and a function the same name. The struct, union or enum
  // is then renamed: `stat` and `statStruct`.
  const std::string& nameOf(const Record& record) const;
  const std::string& nameOf(const Enum& enumeration) const;

  Shape shape(const Type& type) const;

  // The members of the enum object: without the prefix they share with its
  // name. Empty when they share none.
  std::vector<EnumMember> strippedMembers(const Enum& enumeration) const;

 private:
  // Why a type cannot be used by value, or empty
  std::string problem(const Type& type) const;
  std::string problem(const Record& record) const;
  bool isCallable(const Type& function) const;
  std::string nameTag(const std::string& tag, const char* suffix);

  const Declarations& declarations_;
  std::unordered_map<std::string, const Record*> recordsByName_;
  std::unordered_map<std::string, const Enum*> enumsByName_;
  mutable std::unordered_map<const Record*, std::string> problems_;
  std::unordered_map<std::string, bool> usedNames_;
  std::unordered_map<const void*, std::string> tagNames_;
};

}  // namespace metagen
