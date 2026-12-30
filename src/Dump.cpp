#include "metagen/Dump.h"

#include <cmath>
#include <cstdio>

namespace metagen {

namespace {

const char* simpleName(TypeKind kind) {
  switch (kind) {
    case TypeKind::Void:
      return "void";
    case TypeKind::Bool:
      return "bool";
    case TypeKind::Char:
      return "char";
    case TypeKind::SignedChar:
      return "schar";
    case TypeKind::UnsignedChar:
      return "uchar";
    case TypeKind::Short:
      return "short";
    case TypeKind::UnsignedShort:
      return "ushort";
    case TypeKind::Int:
      return "int";
    case TypeKind::UnsignedInt:
      return "uint";
    case TypeKind::Long:
      return "long";
    case TypeKind::UnsignedLong:
      return "ulong";
    case TypeKind::LongLong:
      return "longlong";
    case TypeKind::UnsignedLongLong:
      return "ulonglong";
    case TypeKind::Float:
      return "float";
    case TypeKind::Double:
      return "double";
    case TypeKind::LongDouble:
      return "longdouble";
    case TypeKind::VaList:
      return "va_list";
    default:
      return "";
  }
}

std::string quoted(const std::string& text) {
  std::string result = "\"";
  for (unsigned char character : text) {
    if (character == '"' || character == '\\') {
      result += '\\';
      result += static_cast<char>(character);
    } else if (character < 0x20 || character >= 0x7f) {
      char escape[5];
      std::snprintf(escape, sizeof(escape), "\\x%02x", character);
      result += escape;
    } else {
      result += static_cast<char>(character);
    }
  }
  return result + "\"";
}

std::string signature(const Type& type,
                      const std::vector<std::string>& parameterNames) {
  std::string result = "(";
  for (size_t i = 1; i < type.elements.size(); ++i) {
    if (i > 1) result += ", ";
    if (i <= parameterNames.size() && !parameterNames[i - 1].empty()) {
      result += parameterNames[i - 1] + ": ";
    }
    result += dump(type.elements[i]);
  }
  if (type.isVariadic) result += ", ...";
  return result + ") -> " + dump(type.elements[0]);
}

std::string extras(const Declaration& declaration) {
  std::string result;
  if (!declaration.introduced.empty()) {
    result += " introduced=" + declaration.introduced;
  }
  for (const std::string& fact : declaration.facts) {
    result += " " + fact;
  }
  return result;
}

std::string extrasWithSymbol(const Declaration& declaration,
                             const std::string& symbol) {
  return (symbol != declaration.name ? " symbol=" + symbol : "") +
         extras(declaration);
}

struct ValueDump {
  std::string operator()(int64_t value) const { return std::to_string(value); }
  std::string operator()(uint64_t value) const { return std::to_string(value); }
  std::string operator()(double value) const {
    // C libraries differ in how they print these.
    if (std::isnan(value)) return "float nan";
    if (std::isinf(value)) return value < 0 ? "float -inf" : "float inf";
    char text[32];
    std::snprintf(text, sizeof(text), "%.17g", value);
    return std::string("float ") + text;
  }
  std::string operator()(const std::string& value) const {
    return quoted(value);
  }
};

std::string offset(int64_t bits) {
  std::string result = std::to_string(bits / 8);
  return bits % 8 != 0 ? result + "." + std::to_string(bits % 8) : result;
}

}  // namespace

std::string dump(const Type& type) {
  const std::string prefix = type.isConst ? "const " : "";
  switch (type.kind) {
    case TypeKind::Pointer:
      return prefix + "*" + dump(type.elements[0]);
    case TypeKind::Function:
      return prefix + "fn" + signature(type, {});
    case TypeKind::Array:
      return prefix + "[" +
             (type.count >= 0 ? std::to_string(type.count) : "") + "]" +
             dump(type.elements[0]);
    case TypeKind::Record:
      return prefix + "record " + type.name;
    case TypeKind::Enum:
      return prefix + "enum " + type.name;
    case TypeKind::Extended:
      return prefix + "extended " + quoted(type.name);
    case TypeKind::Unsupported:
      return prefix + "unsupported " + quoted(type.name);
    default:
      return prefix + simpleName(type.kind);
  }
}

std::string dump(const Declarations& declarations) {
  const binary::DataModel& model = declarations.dataModel;
  std::string out =
      "target " + declarations.target +
      " pointer=" + std::to_string(model.pointerSize) +
      " long=" + std::to_string(model.longSize) +
      " longlong-align=" + std::to_string(model.longLongAlignment) +
      " double-align=" + std::to_string(model.doubleAlignment) +
      (declarations.isCharSigned ? " signed-char" : " unsigned-char") +
      (declarations.isLongDoubleDouble ? " longdouble=double" : "") + "\n";
  for (const Function& function : declarations.functions) {
    out += "function " + function.name +
           signature(function.type, function.parameterNames) +
           (function.isInline ? " inline" + extras(function)
                              : extrasWithSymbol(function, function.symbol)) +
           "\n";
  }
  for (const Variable& variable : declarations.variables) {
    out += "variable " + variable.name + ": " + dump(variable.type) +
           extrasWithSymbol(variable, variable.symbol) + "\n";
  }
  for (const Constant& constant : declarations.constants) {
    out += "constant " + constant.name + " = " +
           std::visit(ValueDump(), constant.value) + extras(constant) + "\n";
  }
  for (const Record& record : declarations.records) {
    out += (record.isUnion ? "union " : "struct ") + record.name;
    if (record.isComplete) {
      out += " size=" + std::to_string(record.size) +
             " align=" + std::to_string(record.alignment);
    } else {
      out += " opaque";
    }
    out += std::string(record.isUnnamed ? " unnamed" : "") +
           (record.isExported ? "" : " dependency") + extras(record) + "\n";
    for (const Field& field : record.fields) {
      out += "  " + offset(field.offsetInBits) + " " +
             (field.name.empty() ? "-" : field.name) +
             (field.bitWidth >= 0 ? "/" + std::to_string(field.bitWidth) : "") +
             ": " + dump(field.type) + "\n";
    }
  }
  for (const Enum& declaration : declarations.enums) {
    out += "enum " + declaration.name + ": " + dump(declaration.type) +
           (declaration.isUnnamed ? " unnamed" : "") +
           (declaration.isExported ? "" : " dependency") + extras(declaration) +
           "\n";
    const bool isUnsignedLong =
        declaration.type.kind == TypeKind::UnsignedLong ||
        declaration.type.kind == TypeKind::UnsignedLongLong;
    for (const EnumConstant& constant : declaration.constants) {
      out +=
          "  " + constant.name + " = " +
          (isUnsignedLong
               ? std::to_string(static_cast<uint64_t>(constant.value))
               : std::to_string(constant.value)) +
          (constant.introduced.empty() ? ""
                                       : " introduced=" + constant.introduced) +
          "\n";
    }
  }
  for (const Typedef& declaration : declarations.typedefs) {
    out += "typedef " + declaration.name + " = " + dump(declaration.type) +
           extras(declaration) + "\n";
  }
  for (const auto& declaration : declarations.extended) {
    out += declaration->kind() + " " + declaration->name + declaration->dump() +
           extras(*declaration) + "\n";
  }
  for (const Skipped& skipped : declarations.skipped) {
    out += "skipped " + skipped.name + ": " + skipped.reason + "\n";
  }
  return out;
}

}  // namespace metagen
