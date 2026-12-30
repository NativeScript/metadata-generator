#include "metagen/Typings.h"

#include <set>
#include <variant>

namespace metagen {

namespace {

// They cannot name a function or a parameter in a module.
const std::set<std::string> kReservedWords = {
    "arguments", "await",      "break",     "case",    "catch",      "class",
    "const",     "continue",   "debugger",  "default", "delete",     "do",
    "else",      "enum",       "eval",      "export",  "extends",    "false",
    "finally",   "for",        "function",  "if",      "implements", "import",
    "in",        "instanceof", "interface", "let",     "new",        "null",
    "package",   "private",    "protected", "public",  "return",     "static",
    "super",     "switch",     "this",      "throw",   "true",       "try",
    "typeof",    "var",        "void",      "while",   "with",       "yield"};

// They cannot name a type.
const std::set<std::string> kTypeNames = {
    "any",    "bigint", "boolean", "never",     "number", "object",
    "string", "symbol", "unknown", "undefined", "void",   "null"};

class Typings {
 public:
  explicit Typings(const Exports& exports) : exports_(exports) {
    // Interfaces, enums and aliases share a namespace with each other, and with
    // the import at the top.
    std::set<std::string> types = {"interop"};
    for (const Record* record : exports.records) {
      types.insert(exports.nameOf(*record));
    }
    for (const Enum* enumeration : exports.enums) {
      types.insert(exports.nameOf(*enumeration));
    }
    for (const Typedef& alias : exports.declarations().typedefs) {
      const Shape shape = exports.shape(withoutProblem(alias.type));
      if ((shape.kind == Shape::Number || shape.kind == Shape::Bool ||
           shape.kind == Shape::FunctionPointer) &&
          kTypeNames.count(alias.name) == 0 &&
          kReservedWords.count(alias.name) == 0 &&
          types.insert(alias.name).second) {
        aliases_.insert(alias.name);
      }
    }
  }

  std::string write(const std::string& name) {
    const std::string module = "ns:native/" + name;
    out_ = "declare module \"" + module + "\" {\n";
    out_ += "import type * as interop from \"ns:interop\";\n";
    for (const Typedef& alias : exports_.declarations().typedefs) {
      if (aliases_.count(alias.name) == 0) continue;
      Type type = alias.type;
      type.typedefName.clear();
      out_ += "\nexport type " + alias.name + " = " + toString(type) + ";\n";
    }
    for (const Function* function : exports_.functions) write(*function);
    for (const Variable* variable : exports_.variables) {
      writeNamed("var", variable->name, ": " + toString(variable->type));
    }
    for (const Record* record : exports_.records) write(*record);
    for (const Enum* enumeration : exports_.enums) write(*enumeration);
    for (const Enum* enumeration : exports_.enums) {
      for (const EnumConstant& constant : enumeration->constants) {
        writeNamed("const", constant.name, ": " + typeName(*enumeration));
      }
    }
    for (const Constant& constant : exports_.constants) {
      writeNamed("const", constant.name,
                 std::holds_alternative<std::string>(constant.value)
                     ? ": string"
                     : ": number");
    }
    out_ += "}\n\ndeclare module \"ns:native\" {\n";
    out_ += "\tinterface NativeModules {\n";
    out_ += "\t\t\"" + module + "\": typeof import(\"" + module + "\");\n";
    out_ += "\t}\n}\n";
    return out_;
  }

 private:
  // A typedef can be of a type that has no shape.
  Type withoutProblem(const Type& type) const {
    switch (type.kind) {
      case TypeKind::VaList:
      case TypeKind::Function:
      case TypeKind::Extended:
      case TypeKind::Unsupported:
      case TypeKind::LongDouble:
        return Type();
      default:
        return type;
    }
  }

  void writeNamed(const std::string& keyword, const std::string& name,
                  const std::string& rest) {
    if (kReservedWords.count(name) == 0) {
      out_ += "\nexport " + keyword + " " + name + rest + ";\n";
    } else {
      out_ += "\n" + keyword + " _" + name + rest + ";\n";
      writeRename("_" + name, name, false);
    }
  }

  void writeRename(const std::string& name, const std::string& exportedName,
                   bool isType) {
    out_ += std::string("export ") + (isType ? "type " : "") + "{ " + name +
            " as " + exportedName + " };\n";
  }

  template <typename Tag>
  std::string typeName(const Tag& tag) const {
    const std::string& name = exports_.nameOf(tag);
    const bool isTaken =
        kReservedWords.count(name) != 0 || kTypeNames.count(name) != 0;
    return isTaken ? "_" + name : name;
  }

  void write(const Function& function) {
    std::string parameters;
    for (size_t i = 1; i < function.type.elements.size(); ++i) {
      std::string name = i <= function.parameterNames.size()
                             ? function.parameterNames[i - 1]
                             : "";
      if (name.empty()) {
        name = "p" + std::to_string(i);
      } else if (kReservedWords.count(name) != 0) {
        name = "_" + name;
      }
      parameters += (i > 1 ? ", " : "") + name + ": " +
                    toString(function.type.elements[i], true);
    }
    writeNamed("function", function.name,
               "(" + parameters + "): " + toString(function.type.elements[0]));
  }

  void write(const Record& record) {
    const std::string name = typeName(record);
    const bool isRenamed = name != exports_.nameOf(record);
    const std::string keyword = isRenamed ? "" : "export ";
    out_ += "\n" + keyword + "interface " + name + " {\n";
    for (const std::string& field : fields(record)) {
      out_ += "\t" + field + ";\n";
    }
    out_ += "}\n";
    out_ += keyword + "var " + name + ": interop.StructType<" + name + ">;\n";
    if (isRenamed) writeRename(name, exports_.nameOf(record), false);
  }

  // The fields of an unnamed member are its parent's, as in C.
  std::vector<std::string> fields(const Record& record) {
    std::vector<std::string> result;
    for (const Field& field : record.fields) {
      if (!field.name.empty()) {
        result.push_back(field.name + ": " + toString(field.type));
        continue;
      }
      const Shape shape = exports_.shape(field.type);
      if (shape.kind != Shape::Record && shape.kind != Shape::UnnamedRecord) {
        continue;
      }
      for (std::string& member : fields(*shape.record)) {
        result.push_back(std::move(member));
      }
    }
    return result;
  }

  // Values past INT64_MAX are negative, as they are in the enum object.
  void write(const Enum& enumeration) {
    const std::string name = typeName(enumeration);
    const bool isRenamed = name != exports_.nameOf(enumeration);
    out_ += isRenamed ? "\n" : "\nexport ";
    out_ += "const enum " + name + " {\n";
    std::vector<EnumMember> members = exports_.strippedMembers(enumeration);
    if (members.empty()) {
      for (const EnumConstant& constant : enumeration.constants) {
        members.push_back({constant.name, constant.value});
      }
    }
    for (size_t i = 0; i < members.size(); ++i) {
      out_ += "\t" + members[i].name + " = " +
              std::to_string(members[i].value) +
              (i + 1 < members.size() ? ",\n" : "\n");
    }
    out_ += "}\n";
    if (isRenamed) writeRename(name, exports_.nameOf(enumeration), false);
  }

  std::string toString(const Type& type, bool isParameter = false) {
    if (aliases_.count(type.typedefName) != 0) {
      return type.typedefName;
    }
    const Shape shape = exports_.shape(type);
    switch (shape.kind) {
      case Shape::Void:
        return "void";
      case Shape::Bool:
        return "boolean";
      case Shape::Number:
        return "number";
      case Shape::CString:
        return (isParameter ? "string | " : "") + pointer("any", isParameter);
      case Shape::VoidPointer:
        return pointer("any", isParameter);
      case Shape::Pointer:
        return pointer(toString(*shape.element), isParameter);
      case Shape::FunctionPointer: {
        std::string parameters;
        for (size_t i = 1; i < shape.element->elements.size(); ++i) {
          parameters += (i > 1 ? ", p" : "p") + std::to_string(i) + ": " +
                        toString(shape.element->elements[i]);
        }
        return "interop.FunctionReference<(" + parameters + ") => " +
               toString(shape.element->elements[0]) + ">";
      }
      case Shape::Array:
      case Shape::FlexibleArray:
        return "interop.Reference<" + toString(*shape.element) + ">";
      case Shape::Record:
        return typeName(*shape.record);
      case Shape::UnnamedRecord: {
        std::string result = "{ ";
        for (const std::string& field : fields(*shape.record)) {
          result += field + "; ";
        }
        return result + "}";
      }
      case Shape::Enum:
        return typeName(*shape.enumeration);
    }
    return "any";
  }

  static std::string pointer(const std::string& target, bool isParameter) {
    return "interop.Pointer | interop.Reference<" + target + ">" +
           (isParameter ? " | ArrayBufferLike | ArrayBufferView" : "") +
           " | null";
  }

  const Exports& exports_;
  std::set<std::string> aliases_;
  std::string out_;
};

}  // namespace

std::string toTypings(const Exports& exports, const std::string& name) {
  return Typings(exports).write(name);
}

}  // namespace metagen
