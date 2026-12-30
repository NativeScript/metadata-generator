#include "metagen/Exports.h"

#include <algorithm>

namespace metagen {

namespace {

bool isDigit(char c) { return c >= '0' && c <= '9'; }
bool isUpper(char c) { return c >= 'A' && c <= 'Z'; }
bool isLetter(char c) { return isUpper(c) || (c >= 'a' && c <= 'z'); }

// Past the end of a string is '\0'.
char at(const std::string& text, size_t index) {
  return index < text.size() ? text[index] : '\0';
}

bool allOf(const std::vector<EnumConstant>& constants, size_t index,
           bool (*matches)(char)) {
  return std::all_of(constants.begin(), constants.end(),
                     [&](const EnumConstant& constant) {
                       return matches(at(constant.name, index));
                     });
}

// The length to strip: a name must not start with a digit, or with an
// underscore that they all have.
size_t validPrefix(const std::vector<EnumConstant>& constants, size_t length) {
  while (length > 0) {
    auto digit = std::find_if(constants.begin(), constants.end(),
                              [length](const EnumConstant& constant) {
                                return isDigit(at(constant.name, length));
                              });
    if (digit != constants.end()) {
      size_t shorter = length;
      while (shorter > 0 && !isUpper(at(digit->name, shorter))) --shorter;
      length = shorter;
    } else if (allOf(constants, length, [](char c) { return c == '_'; })) {
      ++length;
    } else {
      break;
    }
  }
  return length;
}

size_t sharedPrefix(const std::string& enumName,
                    const std::vector<EnumConstant>& constants) {
  for (size_t length = 0; length < enumName.size(); ++length) {
    for (const EnumConstant& constant : constants) {
      if (at(constant.name, length) == enumName[length]) continue;
      while (length > 0 && (!isUpper(at(constant.name, length)) ||
                            !allOf(constants, length, isLetter))) {
        --length;
      }
      return validPrefix(constants, length);
    }
  }
  return validPrefix(constants, enumName.size());
}

}  // namespace

std::string nativeName(const std::string& tag) {
  return tag.substr(0, tag.find('~'));
}

Exports::Exports(const Declarations& declarations)
    : declarations_(declarations) {
  for (const Record& record : declarations.records) {
    recordsByName_.emplace(record.name, &record);
  }
  for (const Enum& enumeration : declarations.enums) {
    enumsByName_.emplace(enumeration.name, &enumeration);
  }

  for (const Function& function : declarations.functions) {
    std::string reason;
    if (function.isInline) {
      reason = "inline: the library has no symbol for it";
    } else if (function.type.isVariadic) {
      reason = "variadic";
    }
    for (const Type& type : function.type.elements) {
      if (reason.empty()) reason = problem(type);
    }
    if (reason.empty()) {
      functions.push_back(&function);
      usedNames_[function.name] = true;
    } else {
      skipped.push_back({function.name, reason});
    }
  }
  for (const Variable& variable : declarations.variables) {
    std::string reason = problem(variable.type);
    if (reason.empty()) {
      variables.push_back(&variable);
      usedNames_[variable.name] = true;
    } else {
      skipped.push_back({variable.name, reason});
    }
  }

  constants = declarations.constants;
  for (const Enum& enumeration : declarations.enums) {
    if (!enumeration.isUnnamed) continue;
    for (const EnumConstant& member : enumeration.constants) {
      Constant constant;
      constant.name = member.name;
      constant.introduced = member.introduced;
      const TypeKind type = enumeration.type.kind;
      if (member.value < 0 && (type == TypeKind::UnsignedLong ||
                               type == TypeKind::UnsignedLongLong)) {
        constant.value = static_cast<uint64_t>(member.value);
      } else {
        constant.value = member.value;
      }
      constants.push_back(std::move(constant));
    }
  }
  std::erase_if(constants, [this](const Constant& constant) {
    if (usedNames_.emplace(constant.name, true).second) return false;
    skipped.push_back(
        {constant.name, "a constant with the name of something else"});
    return true;
  });
  std::stable_sort(
      constants.begin(), constants.end(),
      [](const Constant& a, const Constant& b) { return a.name < b.name; });
  for (const Enum& enumeration : declarations.enums) {
    if (enumeration.isUnnamed) continue;
    for (const EnumConstant& member : enumeration.constants) {
      usedNames_[member.name] = true;
    }
  }

  for (const Record& record : declarations.records) {
    if (record.isUnnamed || !record.isComplete) continue;
    std::string reason = problem(record);
    if (reason.empty()) {
      records.push_back(&record);
      tagNames_[&record] =
          nameTag(record.name, record.isUnion ? "Union" : "Struct");
    } else {
      skipped.push_back({record.name, reason});
    }
  }
  for (const Enum& enumeration : declarations.enums) {
    if (enumeration.isUnnamed || enumeration.constants.empty()) continue;
    enums.push_back(&enumeration);
    tagNames_[&enumeration] = nameTag(enumeration.name, "Enum");
  }
  std::stable_sort(
      skipped.begin(), skipped.end(),
      [](const Skipped& a, const Skipped& b) { return a.name < b.name; });
}

std::string Exports::nameTag(const std::string& tag, const char* suffix) {
  const std::string name = nativeName(tag);
  std::string unique = name;
  for (int i = 1; !usedNames_.emplace(unique, true).second; ++i) {
    unique = name + suffix + (i > 1 ? std::to_string(i) : "");
  }
  return unique;
}

const std::string& Exports::nameOf(const Record& record) const {
  return tagNames_.at(&record);
}

const std::string& Exports::nameOf(const Enum& enumeration) const {
  return tagNames_.at(&enumeration);
}

Shape Exports::shape(const Type& type) const {
  Shape result;
  switch (type.kind) {
    case TypeKind::Void:
      break;
    case TypeKind::Bool:
      result.kind = Shape::Bool;
      break;
    case TypeKind::Char:
      result.kind = Shape::Number;
      result.number = declarations_.isCharSigned ? TypeKind::SignedChar
                                                 : TypeKind::UnsignedChar;
      break;
    case TypeKind::LongDouble:
      result.kind = Shape::Number;
      result.number = TypeKind::Double;
      break;
    case TypeKind::Pointer: {
      const Type& pointee = type.elements[0];
      result.element = &pointee;
      if (pointee.kind == TypeKind::Char ||
          pointee.kind == TypeKind::UnsignedChar) {
        result.kind = Shape::CString;
      } else if (pointee.kind == TypeKind::Function) {
        result.kind =
            isCallable(pointee) ? Shape::FunctionPointer : Shape::VoidPointer;
      } else if (pointee.kind == TypeKind::Void || !problem(pointee).empty()) {
        result.kind = Shape::VoidPointer;
      } else {
        result.kind = Shape::Pointer;
      }
      break;
    }
    case TypeKind::Array:
      result.kind = type.count < 0 ? Shape::FlexibleArray : Shape::Array;
      result.element = &type.elements[0];
      result.count = type.count;
      break;
    case TypeKind::Record:
      result.record = recordsByName_.at(type.name);
      result.kind =
          result.record->isUnnamed ? Shape::UnnamedRecord : Shape::Record;
      break;
    case TypeKind::Enum: {
      result.enumeration = enumsByName_.at(type.name);
      if (tagNames_.count(result.enumeration) != 0) {
        result.kind = Shape::Enum;
        break;
      }
      return shape(result.enumeration->type);
    }
    default:
      result.kind = Shape::Number;
      result.number = type.kind;
  }
  return result;
}

// A variadic one is: a callback can ignore the arguments it has no names for.
bool Exports::isCallable(const Type& function) const {
  return std::all_of(
      function.elements.begin(), function.elements.end(),
      [this](const Type& type) { return problem(type).empty(); });
}

std::string Exports::problem(const Type& type) const {
  switch (type.kind) {
    case TypeKind::VaList:
      return "uses va_list";
    case TypeKind::Function:
      return "uses a function by value";
    case TypeKind::LongDouble:
      return declarations_.isLongDoubleDouble ? "" : "uses long double";
    case TypeKind::Array:
      return type.count > INT32_MAX ? "uses an array that is too long"
                                    : problem(type.elements[0]);
    case TypeKind::Record:
      return problem(*recordsByName_.at(type.name));
    case TypeKind::Extended:
    case TypeKind::Unsupported:
      return "uses " + type.name;
    default:
      return "";
  }
}

std::string Exports::problem(const Record& record) const {
  auto known = problems_.find(&record);
  if (known != problems_.end()) {
    return known->second;
  }
  std::string result;
  if (!record.isComplete) {
    result = "uses " + record.name + ", which has no definition";
  } else if (record.isUnnamed && record.fields.size() > UINT8_MAX) {
    result = "uses an unnamed struct with too many fields";
  }
  for (const Field& field : record.fields) {
    if (result.empty()) result = problem(field.type);
  }
  problems_.emplace(&record, result);
  return result;
}

std::vector<EnumMember> Exports::strippedMembers(
    const Enum& enumeration) const {
  size_t length = sharedPrefix(nameOf(enumeration), enumeration.constants);
  std::vector<EnumMember> result;
  const bool isWholeName =
      std::any_of(enumeration.constants.begin(), enumeration.constants.end(),
                  [length](const EnumConstant& constant) {
                    return constant.name.size() <= length;
                  });
  if (length > 0 && !isWholeName) {
    for (const EnumConstant& constant : enumeration.constants) {
      result.push_back({constant.name.substr(length), constant.value});
    }
  }
  return result;
}

}  // namespace metagen
