#include "metagen/Reader.h"

#include <algorithm>
#include <cstdint>
#include <functional>

namespace metagen {

namespace {

constexpr const char* kMacroPrefix = "__metagen_";

// Only declarations tell the sizes and alignments of a target.
constexpr const char* kTargetProbes = R"(
struct __metagen_pointer { void* value; };
struct __metagen_long { long value; };
struct __metagen_long_long { long long value; };
struct __metagen_double { double value; };
struct __metagen_long_double { long double value; };
char __metagen_char;
)";

void forEachChild(CXCursor parent, const std::function<void(CXCursor)>& visit) {
  lib().visitChildren(
      parent,
      [](CXCursor cursor, CXCursor, CXClientData data) {
        (*static_cast<const std::function<void(CXCursor)>*>(data))(cursor);
        return CXChildVisit_Continue;
      },
      const_cast<std::function<void(CXCursor)>*>(&visit));
}

void forEachField(CXType record, const std::function<void(CXCursor)>& visit) {
  lib().Type_visitFields(
      record,
      [](CXCursor cursor, CXClientData data) {
        (*static_cast<const std::function<void(CXCursor)>*>(data))(cursor);
        return CXVisit_Continue;
      },
      const_cast<std::function<void(CXCursor)>*>(&visit));
}

// Empty when the source gives no name. Some versions of clang describe such a
// declaration instead, as "(unnamed struct at <path>)".
std::string nameOf(CXCursor cursor) {
  std::string name = toString(lib().getCursorSpelling(cursor));
  return name.find_first_of(" (") == std::string::npos ? name : "";
}

bool isRecord(CXCursor cursor) {
  CXCursorKind kind = lib().getCursorKind(cursor);
  return kind == CXCursor_StructDecl || kind == CXCursor_UnionDecl;
}

bool isTag(CXCursor cursor) {
  return isRecord(cursor) || lib().getCursorKind(cursor) == CXCursor_EnumDecl;
}

bool isUnsigned(TypeKind kind) {
  switch (kind) {
    case TypeKind::Bool:
    case TypeKind::UnsignedChar:
    case TypeKind::UnsignedShort:
    case TypeKind::UnsignedInt:
    case TypeKind::UnsignedLong:
    case TypeKind::UnsignedLongLong:
      return true;
    default:
      return false;
  }
}

bool isInteger(CXType type) {
  return type.kind >= CXType_Bool && type.kind <= CXType_LongLong &&
         type.kind != CXType_UInt128;
}

bool isString(CXType type) {
  if (type.kind != CXType_Pointer) {
    // clang 17 does not evaluate a `char[]`.
    return false;
  }
  type = lib().getPointeeType(type);
  return type.kind == CXType_Char_S || type.kind == CXType_Char_U;
}

std::vector<std::string> tokens(CXTranslationUnit unit, CXCursor cursor) {
  CXToken* tokens = nullptr;
  unsigned count = 0;
  lib().tokenize(unit, lib().getCursorExtent(cursor), &tokens, &count);
  std::vector<std::string> result;
  for (unsigned i = 0; i < count; ++i) {
    result.push_back(toString(lib().getTokenSpelling(unit, tokens[i])));
  }
  lib().disposeTokens(unit, tokens, count);
  return result;
}

std::variant<int64_t, uint64_t, double, std::string> integer(uint64_t value) {
  if (value <= static_cast<uint64_t>(INT64_MAX)) {
    return static_cast<int64_t>(value);
  }
  return value;
}

std::string platformOf(const std::string& target) {
  if (target.find("android") != std::string::npos) return "android";
  if (target.find("-ios") != std::string::npos) {
    return target.find("macabi") != std::string::npos ? "maccatalyst" : "ios";
  }
  if (target.find("-macos") != std::string::npos) return "macos";
  if (target.find("-tvos") != std::string::npos) return "tvos";
  if (target.find("-watchos") != std::string::npos) return "watchos";
  if (target.find("-xros") != std::string::npos) return "visionos";
  return "";
}

template <typename T>
void sortByName(std::vector<T>& declarations) {
  std::stable_sort(declarations.begin(), declarations.end(),
                   [](const T& a, const T& b) { return a.name < b.name; });
}

}  // namespace

Reader::Reader(const ReadOptions& options)
    : options_(options),
      index_(lib().createIndex(0, 0)),
      platform_(platformOf(options.target)),
      hasSymbolPrefix_(options.target.find("-apple-") != std::string::npos) {
  declarations_.target = options.target;
}

Reader::~Reader() {
  if (unit_ != nullptr) {
    lib().disposeTranslationUnit(unit_);
  }
  lib().disposeIndex(index_);
}

bool Reader::read() {
  if (options_.headers.empty()) {
    errors_.push_back("no headers to read");
    return false;
  }
  unit_ = parse(includes() + kTargetProbes,
                CXTranslationUnit_DetailedPreprocessingRecord |
                    CXTranslationUnit_SkipFunctionBodies);
  if (unit_ == nullptr) {
    return false;
  }
  if (hasErrors(unit_) && !options_.allowErrors) {
    return false;
  }

  CXCursor root = lib().getTranslationUnitCursor(unit_);
  if (!readTarget(root)) {
    errors_.push_back("cannot read the sizes of the target's types");
    return false;
  }
  findExportedFiles(root);
  nameUnnamedTags(root);
  forEachChild(root, [this](CXCursor cursor) {
    // The main file has only the probes.
    if (!lib().Location_isFromMainFile(lib().getCursorLocation(cursor)) &&
        isExported(cursor)) {
      visit(cursor);
    }
  });
  readUsedTags();
  if (!readMacros(unit_)) {
    return false;
  }
  sort();
  return true;
}

std::string Reader::includes() const {
  std::string source;
  for (std::string header : options_.headers) {
    std::replace(header.begin(), header.end(), '\\', '/');
    // Not quotes: they would also look in the current folder.
    source += "#include <" + header + ">\n";
  }
  return source;
}

CXTranslationUnit Reader::parse(const std::string& source, unsigned options) {
  std::vector<std::string> arguments = {
      "-x", options_.language,
      // The default depends on the version of clang, and C23 changes what
      // `int f();` means.
      "-std=gnu17", "-target", options_.target, "-ferror-limit=0"};
  arguments.insert(arguments.end(), options_.arguments.begin(),
                   options_.arguments.end());
  std::vector<const char*> pointers;
  for (const std::string& argument : arguments) {
    pointers.push_back(argument.c_str());
  }

  const char* path = "metagen-input";
  CXUnsavedFile file = {path, source.data(),
                        static_cast<unsigned long>(source.size())};
  CXTranslationUnit unit = nullptr;
  CXErrorCode code = lib().parseTranslationUnit2(
      index_, path, pointers.data(), static_cast<int>(pointers.size()), &file,
      1, options, &unit);
  if (code != CXError_Success) {
    errors_.push_back("clang cannot parse the headers, error " +
                      std::to_string(code) + "; are its arguments valid?");
    return nullptr;
  }
  return unit;
}

bool Reader::hasErrors(CXTranslationUnit unit) {
  bool found = false;
  for (unsigned i = 0; i < lib().getNumDiagnostics(unit); ++i) {
    CXDiagnostic diagnostic = lib().getDiagnostic(unit, i);
    if (lib().getDiagnosticSeverity(diagnostic) >= CXDiagnostic_Error) {
      errors_.push_back(toString(lib().formatDiagnostic(
          diagnostic, lib().defaultDiagnosticDisplayOptions())));
      found = true;
    }
    lib().disposeDiagnostic(diagnostic);
  }
  return found;
}

void Reader::findExportedFiles(CXCursor root) {
  forEachChild(root, [this](CXCursor cursor) {
    if (lib().getCursorKind(cursor) == CXCursor_InclusionDirective &&
        lib().Location_isFromMainFile(lib().getCursorLocation(cursor))) {
      if (CXFile file = lib().getIncludedFile(cursor)) {
        exportedFiles_.push_back(file);
      }
    }
  });
}

bool Reader::isExported(CXCursor cursor) const {
  CXFile file = nullptr;
  lib().getExpansionLocation(lib().getCursorLocation(cursor), &file, nullptr,
                             nullptr, nullptr);
  if (file == nullptr) {
    return false;
  }
  auto known = isFileExported_.find(file);
  if (known != isFileExported_.end()) {
    return known->second;
  }

  std::string path = toString(lib().getFileName(file));
  std::replace(path.begin(), path.end(), '\\', '/');
  bool result;
  if (options_.selection != nullptr) {
    result = options_.selection->exports(path);
  } else {
    result = std::any_of(exportedFiles_.begin(), exportedFiles_.end(),
                         [file](CXFile exported) {
                           return lib().File_isEqual(file, exported) != 0;
                         }) ||
             std::any_of(options_.exports.begin(), options_.exports.end(),
                         [&path](const std::string& pattern) {
                           return matchesPath(path, pattern);
                         });
  }
  isFileExported_.emplace(file, result);
  return result;
}

bool Reader::readTarget(CXCursor root) {
  int found = 0;
  forEachChild(root, [&](CXCursor cursor) {
    if (!lib().Location_isFromMainFile(lib().getCursorLocation(cursor))) {
      return;
    }
    const std::string name = nameOf(cursor);
    const CXType type = lib().getCursorType(cursor);
    const auto size = static_cast<uint8_t>(lib().Type_getSizeOf(type));
    const auto alignment = static_cast<uint8_t>(lib().Type_getAlignOf(type));
    binary::DataModel& model = declarations_.dataModel;
    if (name == "__metagen_pointer") {
      model.pointerSize = size;
    } else if (name == "__metagen_long") {
      model.longSize = size;
    } else if (name == "__metagen_long_long") {
      model.longLongAlignment = alignment;
    } else if (name == "__metagen_double") {
      model.doubleAlignment = alignment;
    } else if (name == "__metagen_long_double") {
      declarations_.isLongDoubleDouble = size == 8;
    } else if (name == "__metagen_char") {
      declarations_.isCharSigned = type.kind == CXType_Char_S;
    } else {
      return;
    }
    ++found;
  });
  return found == 6;
}

// A struct, union or enum takes the name of the typedef that follows it, as in
// `typedef struct tag {} name;`. One without a name of its own takes that of
// what declares it: another typedef or a variable here, a field in
// readRecord().
void Reader::nameUnnamedTags(CXCursor root) {
  CXCursor previous = lib().getNullCursor();
  forEachChild(root, [&](CXCursor cursor) {
    CXCursorKind kind = lib().getCursorKind(cursor);
    if (kind == CXCursor_TypedefDecl) {
      CXType type = lib().getTypedefDeclUnderlyingType(cursor);
      if (type.kind == CXType_Elaborated) {
        type = lib().Type_getNamedType(type);
      }
      if (isTag(previous) &&
          (type.kind == CXType_Record || type.kind == CXType_Enum)) {
        const CXCursor tag = lib().getTypeDeclaration(type);
        const CXCursor definition = lib().getCursorDefinition(tag);
        if (lib().equalCursors(tag, previous) ||
            lib().equalCursors(definition, previous)) {
          nameTag(tag, nameOf(cursor));
        }
      }
      nameTagIn(type, nameOf(cursor), true);
    } else if (kind == CXCursor_VarDecl) {
      nameTagIn(lib().getCursorType(cursor), nameOf(cursor), false);
    }
    previous = cursor;
  });
  forEachChild(root, [this](CXCursor cursor) {
    if (isTag(cursor) && !nameOf(cursor).empty() &&
        lib().equalCursors(cursor, lib().getCursorDefinition(cursor))) {
      tagName(cursor);
      definedTags_.emplace(nameOf(cursor), cursor);
    }
  });
}

void Reader::nameTagIn(CXType type, const std::string& name, bool isTypedef) {
  type = lib().getCanonicalType(type);
  for (;;) {
    if (type.kind == CXType_Pointer) {
      type = lib().getPointeeType(type);
    } else if (type.kind == CXType_ConstantArray ||
               type.kind == CXType_IncompleteArray) {
      type = lib().getArrayElementType(type);
    } else {
      break;
    }
  }
  if (type.kind != CXType_Record && type.kind != CXType_Enum) {
    return;
  }
  CXCursor tag = lib().getCanonicalCursor(lib().getTypeDeclaration(type));
  if (!nameOf(tag).empty() || tagNames_.count(tag) != 0) {
    return;
  }
  nameTag(tag, name);
  if (!isTypedef) {
    unnamedTags_.insert(tag);
  }
}

void Reader::nameTag(CXCursor tag, const std::string& name) {
  tag = lib().getCanonicalCursor(tag);
  if (tagNames_.count(tag) != 0) {
    return;
  }
  std::string unique = name;
  for (int i = 2; !usedTagNames_.insert(unique).second; ++i) {
    unique = name + "~" + std::to_string(i);
  }
  tagNames_.emplace(tag, unique);
}

std::string Reader::tagName(CXCursor tag) {
  tag = lib().getCanonicalCursor(tag);
  auto known = tagNames_.find(tag);
  if (known != tagNames_.end()) {
    return known->second;
  }
  std::string name = nameOf(tag);
  const std::string base = name.empty() ? "unnamed" : name;
  std::string unique = base;
  for (int i = 2; !usedTagNames_.insert(unique).second; ++i) {
    unique = base + "~" + std::to_string(i);
  }
  tagNames_.emplace(tag, unique);
  return unique;
}

// A tag that a prototype is the first to mention is a type of its own in C:
// `void f(struct s *); struct s {};` has two. The definition is what is meant.
CXCursor Reader::definedTag(CXCursor tag) const {
  if (lib().Cursor_isNull(lib().getCursorDefinition(tag))) {
    auto defined = definedTags_.find(nameOf(tag));
    if (defined != definedTags_.end() &&
        lib().getCursorKind(defined->second) == lib().getCursorKind(tag)) {
      return defined->second;
    }
  }
  return tag;
}

void Reader::visit(CXCursor cursor) {
  if (lib().isInvalidDeclaration(cursor)) {
    declarations_.skipped.push_back({nameOf(cursor), "clang rejects it"});
    return;
  }
  switch (lib().getCursorKind(cursor)) {
    case CXCursor_FunctionDecl:
      readFunction(cursor);
      return;
    case CXCursor_VarDecl:
      readVariable(cursor);
      return;
    case CXCursor_StructDecl:
    case CXCursor_UnionDecl:
      readRecord(cursor, true);
      return;
    case CXCursor_EnumDecl:
      readEnum(cursor, true);
      return;
    case CXCursor_TypedefDecl:
      readTypedef(cursor);
      return;
    default:
      for (Extension* extension : options_.extensions) {
        if (extension->declaration(*this, cursor)) {
          return;
        }
      }
  }
}

void Reader::readFunction(CXCursor cursor) {
  Function function;
  function.name = nameOf(cursor);
  Availability available = availability(cursor);
  if (available.isUnavailable) {
    declarations_.skipped.push_back({function.name, "unavailable"});
    return;
  }
  function.introduced = available.introduced;
  function.symbol = symbol(cursor);
  function.isInline = lib().getCursorLinkage(cursor) != CXLinkage_External ||
                      lib().Cursor_isFunctionInlined(cursor) != 0;
  functionType(lib().getCursorType(cursor), function.type);
  for (int i = 0; i < lib().Cursor_getNumArguments(cursor); ++i) {
    function.parameterNames.push_back(
        nameOf(lib().Cursor_getArgument(cursor, i)));
  }
  annotate(cursor, function);

  auto [known, isNew] =
      functions_.emplace(function.name, declarations_.functions.size());
  if (isNew) {
    declarations_.functions.push_back(std::move(function));
    return;
  }

  Function& earlier = declarations_.functions[known->second];
  // One declaration without `inline` is enough for the library to export it.
  if (earlier.isInline && !function.isInline) {
    earlier.isInline = false;
    earlier.symbol = function.symbol;
  }
  if (earlier.introduced.empty()) {
    earlier.introduced = function.introduced;
  }
  if (function.parameterNames.size() > earlier.parameterNames.size()) {
    // The earlier one was `f()`, which does not say what it takes.
    earlier.type = function.type;
    earlier.parameterNames = function.parameterNames;
  }
  for (size_t i = 0; i < function.parameterNames.size(); ++i) {
    if (earlier.parameterNames[i].empty()) {
      earlier.parameterNames[i] = function.parameterNames[i];
    }
  }
  for (std::string& fact : function.facts) {
    if (std::find(earlier.facts.begin(), earlier.facts.end(), fact) ==
        earlier.facts.end()) {
      earlier.facts.push_back(std::move(fact));
    }
  }
}

void Reader::readVariable(CXCursor cursor) {
  const std::string name = nameOf(cursor);
  Availability available = availability(cursor);
  if (available.isUnavailable) {
    declarations_.skipped.push_back({name, "unavailable"});
    return;
  }
  if (lib().getCursorLinkage(cursor) != CXLinkage_External) {
    Constant constant;
    constant.name = name;
    constant.introduced = available.introduced;
    if (lib().isConstQualifiedType(
            lib().getCanonicalType(lib().getCursorType(cursor))) &&
        evaluate(cursor, constant)) {
      if (constants_.insert(name).second) {
        annotate(cursor, constant);
        declarations_.constants.push_back(std::move(constant));
      }
    } else {
      declarations_.skipped.push_back({name, "static, and not a constant"});
    }
    return;
  }
  if (!variables_.insert(name).second) {
    return;
  }
  Variable variable;
  variable.name = name;
  variable.introduced = available.introduced;
  variable.symbol = symbol(cursor);
  variable.type = type(lib().getCursorType(cursor));
  annotate(cursor, variable);
  declarations_.variables.push_back(std::move(variable));
}

void Reader::readRecord(CXCursor cursor, bool isExported) {
  if (!readTags_.insert(lib().getCanonicalCursor(cursor)).second) {
    return;
  }
  Record record;
  record.name = tagName(cursor);
  record.isUnnamed = unnamedTags_.count(lib().getCanonicalCursor(cursor)) != 0;
  record.isExported = isExported;
  record.isUnion = lib().getCursorKind(cursor) == CXCursor_UnionDecl;

  CXCursor definition = lib().getCursorDefinition(cursor);
  if (!lib().Cursor_isNull(definition)) {
    cursor = definition;
    CXType recordType = lib().getCursorType(definition);
    record.isComplete = true;
    record.size = lib().Type_getSizeOf(recordType);
    record.alignment = lib().Type_getAlignOf(recordType);
    int index = 0;
    forEachField(recordType, [&](CXCursor cursor) {
      Field field;
      field.name = nameOf(cursor);
      if (lib().Cursor_isBitField(cursor)) {
        // An unnamed bitfield is padding.
        if (field.name.empty()) return;
        field.bitWidth = lib().getFieldDeclBitWidth(cursor);
      }
      CXType fieldType = lib().getCursorType(cursor);
      nameTagIn(fieldType,
                record.name + "." +
                    (field.name.empty() ? std::to_string(index) : field.name),
                false);
      field.type = type(fieldType);
      field.offsetInBits = lib().Cursor_getOffsetOfField(cursor);
      record.fields.push_back(std::move(field));
      ++index;
    });
  }
  record.introduced = availability(cursor).introduced;
  annotate(cursor, record);
  declarations_.records.push_back(std::move(record));
}

void Reader::readEnum(CXCursor cursor, bool isExported) {
  CXCursor canonical = lib().getCanonicalCursor(cursor);
  if (!readTags_.insert(canonical).second) {
    return;
  }
  CXCursor definition = lib().getCursorDefinition(cursor);
  if (!lib().Cursor_isNull(definition)) {
    cursor = definition;
  }

  Enum result;
  result.type = type(lib().getEnumDeclIntegerType(cursor));
  const bool hasUnsignedValues = isUnsigned(result.type.kind);
  forEachChild(cursor, [&](CXCursor child) {
    if (lib().getCursorKind(child) != CXCursor_EnumConstantDecl) return;
    EnumConstant constant;
    constant.name = nameOf(child);
    constant.introduced = availability(child).introduced;
    constant.value = hasUnsignedValues
                         ? static_cast<int64_t>(
                               lib().getEnumConstantDeclUnsignedValue(child))
                         : lib().getEnumConstantDeclValue(child);
    result.constants.push_back(std::move(constant));
  });

  if (nameOf(cursor).empty() && tagNames_.count(canonical) == 0) {
    if (!isExported) return;
    for (EnumConstant& value : result.constants) {
      if (!constants_.insert(value.name).second) continue;
      Constant constant;
      constant.name = value.name;
      constant.introduced = value.introduced;
      constant.value = hasUnsignedValues
                           ? integer(static_cast<uint64_t>(value.value))
                           : value.value;
      declarations_.constants.push_back(std::move(constant));
    }
    return;
  }

  result.name = tagName(cursor);
  result.isUnnamed = unnamedTags_.count(canonical) != 0;
  result.isExported = isExported;
  result.introduced = availability(cursor).introduced;
  annotate(cursor, result);
  declarations_.enums.push_back(std::move(result));
}

void Reader::readTypedef(CXCursor cursor) {
  Typedef result;
  result.name = nameOf(cursor);
  if (!typedefs_.insert(result.name).second) {
    return;
  }
  result.type = type(lib().getTypedefDeclUnderlyingType(cursor));
  const bool isTagName = (result.type.kind == TypeKind::Record ||
                          result.type.kind == TypeKind::Enum) &&
                         result.type.name == result.name;
  if (!isTagName) {
    annotate(cursor, result);
    declarations_.typedefs.push_back(std::move(result));
  }
}

void Reader::readUsedTags() {
  // Reading a tag can add more.
  for (size_t i = 0; i < usedTags_.size(); ++i) {
    CXCursor tag = usedTags_[i];
    if (isRecord(tag)) {
      readRecord(tag, isExported(tag));
    } else {
      readEnum(tag, isExported(tag));
    }
  }
}

// Only the preprocessor knows macros, so clang evaluates them as the values of
// variables, in a second parse.
bool Reader::readMacros(CXTranslationUnit unit) {
  std::vector<std::string> names;
  forEachChild(lib().getTranslationUnitCursor(unit), [&](CXCursor cursor) {
    if (lib().getCursorKind(cursor) != CXCursor_MacroDefinition ||
        lib().Cursor_isMacroBuiltin(cursor)) {
      return;
    }
    std::string name = nameOf(cursor);
    macros_[name] = Macro{cursor};
    if (!lib().Cursor_isMacroFunctionLike(cursor) && isExported(cursor) &&
        constants_.count(name) == 0) {
      names.push_back(name);
    }
  });

  std::string source = includes();
  bool isEmpty = true;
  for (const std::string& name : names) {
    Macro& macro = macros_[name];
    std::vector<std::string> definition = tokens(unit, macro.cursor);
    // `#define A` has no value, and `#define A A` only says that A exists.
    if (definition.size() < 2 ||
        (definition.size() == 2 && definition[1] == name) ||
        !isExpression(unit, macro)) {
      continue;
    }
    source += "static const __auto_type " + (kMacroPrefix + name) + " = " +
              name + ";\n";
    isEmpty = false;
  }
  if (isEmpty) {
    return true;
  }

  CXTranslationUnit values = parse(source, CXTranslationUnit_None);
  if (values == nullptr) {
    return false;
  }
  forEachChild(lib().getTranslationUnitCursor(values), [&](CXCursor cursor) {
    if (lib().getCursorKind(cursor) != CXCursor_VarDecl) return;
    std::string name = nameOf(cursor);
    if (name.rfind(kMacroPrefix, 0) != 0) return;
    Constant constant;
    constant.name = name.substr(std::char_traits<char>::length(kMacroPrefix));
    if (evaluate(cursor, constant) && constants_.insert(constant.name).second) {
      declarations_.constants.push_back(std::move(constant));
    }
  });
  lib().disposeTranslationUnit(values);
  return true;
}

// Whether what a macro expands to can be one expression. A bracket that is not
// closed would take in the variables after it, and `1, 2` would read as 1.
bool Reader::isExpression(CXTranslationUnit unit, Macro& macro) {
  if (macro.state != Macro::Unknown) {
    return macro.state == Macro::Expression;
  }
  // The answer for a macro that refers to itself: it is not expanded again.
  macro.state = Macro::Expression;

  std::string open;
  bool isExpression = true;
  for (const std::string& token : tokens(unit, macro.cursor)) {
    if (token == "(" || token == "[" || token == "{") {
      open += token;
    } else if (token == ")" || token == "]" || token == "}") {
      const char expected = token == ")" ? '(' : token == "]" ? '[' : '{';
      isExpression = !open.empty() && open.back() == expected;
      if (isExpression) open.pop_back();
    } else if (token == ";" || token == ",") {
      isExpression = !open.empty();
    } else if (auto other = macros_.find(token); other != macros_.end()) {
      isExpression = this->isExpression(unit, other->second);
    }
    if (!isExpression) break;
  }
  macro.state =
      isExpression && open.empty() ? Macro::Expression : Macro::NotExpression;
  return macro.state == Macro::Expression;
}

bool Reader::evaluate(CXCursor variable, Constant& constant) {
  CXEvalResult result = lib().Cursor_Evaluate(variable);
  if (result == nullptr) {
    return false;
  }
  const CXType type = lib().getCanonicalType(lib().getCursorType(variable));
  bool isKnown = false;
  switch (lib().EvalResult_getKind(result)) {
    case CXEval_Int:
      if (type.kind == CXType_Enum || isInteger(type)) {
        constant.value =
            lib().EvalResult_isUnsignedInt(result)
                ? integer(lib().EvalResult_getAsUnsigned(result))
                : static_cast<int64_t>(lib().EvalResult_getAsLongLong(result));
        isKnown = true;
      }
      break;
    case CXEval_Float:
      constant.value = lib().EvalResult_getAsDouble(result);
      isKnown = true;
      break;
    case CXEval_StrLiteral:
      if (isString(type)) {
        constant.value = std::string(lib().EvalResult_getAsStr(result));
        isKnown = true;
      }
      break;
    default:
      break;
  }
  lib().EvalResult_dispose(result);
  return isKnown;
}

Type Reader::type(CXType type) {
  Type result;
  // One step at a time: the canonical type of a va_list is an ordinary pointer
  // or struct on some targets.
  for (;;) {
    result.isConst = result.isConst || lib().isConstQualifiedType(type) != 0;
    for (Extension* extension : options_.extensions) {
      if (extension->type(*this, type, result)) {
        return result;
      }
    }
    if (type.kind == CXType_Elaborated) {
      type = lib().Type_getNamedType(type);
    } else if (type.kind == CXType_Typedef) {
      CXCursor declaration = lib().getTypeDeclaration(type);
      if (result.typedefName.empty()) {
        result.typedefName = nameOf(declaration);
      }
      if (nameOf(declaration) == "__builtin_va_list") {
        result.kind = TypeKind::VaList;
        return result;
      }
      type = lib().getTypedefDeclUnderlyingType(declaration);
    } else if (type.kind == CXType_Unexposed) {
      // Parentheses around a function type, which its parameters are read
      // through, or something with no more to say than its canonical type
      if (lib().getResultType(type).kind != CXType_Invalid) {
        functionType(type, result);
        return result;
      }
      CXType canonical = lib().getCanonicalType(type);
      if (canonical.kind == CXType_Unexposed) {
        break;
      }
      type = canonical;
    } else {
      break;
    }
  }

  switch (type.kind) {
#define METAGEN_KIND(from, to)  \
  case CXType_##from:           \
    result.kind = TypeKind::to; \
    return result;
    METAGEN_KIND(Void, Void)
    METAGEN_KIND(Bool, Bool)
    METAGEN_KIND(Char_S, Char)
    METAGEN_KIND(Char_U, Char)
    METAGEN_KIND(SChar, SignedChar)
    METAGEN_KIND(UChar, UnsignedChar)
    METAGEN_KIND(Short, Short)
    METAGEN_KIND(UShort, UnsignedShort)
    METAGEN_KIND(Int, Int)
    METAGEN_KIND(UInt, UnsignedInt)
    METAGEN_KIND(Long, Long)
    METAGEN_KIND(ULong, UnsignedLong)
    METAGEN_KIND(LongLong, LongLong)
    METAGEN_KIND(ULongLong, UnsignedLongLong)
    METAGEN_KIND(Float, Float)
    METAGEN_KIND(Double, Double)
    METAGEN_KIND(LongDouble, LongDouble)
#undef METAGEN_KIND
    case CXType_Pointer:
      result.kind = TypeKind::Pointer;
      result.elements.push_back(this->type(lib().getPointeeType(type)));
      return result;
    case CXType_FunctionProto:
    case CXType_FunctionNoProto:
      functionType(type, result);
      return result;
    case CXType_ConstantArray:
    case CXType_IncompleteArray:
      result.kind = TypeKind::Array;
      result.count = type.kind == CXType_ConstantArray
                         ? static_cast<int64_t>(lib().getArraySize(type))
                         : -1;
      result.elements.push_back(this->type(lib().getArrayElementType(type)));
      return result;
    case CXType_Record:
    case CXType_Enum: {
      const CXCursor tag = definedTag(lib().getTypeDeclaration(type));
      if (isTag(tag)) {
        result.kind =
            type.kind == CXType_Record ? TypeKind::Record : TypeKind::Enum;
        result.name = tagName(tag);
        usedTags_.push_back(tag);
        return result;
      }
      break;
    }
    default:
      break;
  }
  result.kind = TypeKind::Unsupported;
  result.name = toString(lib().getTypeSpelling(lib().getCanonicalType(type)));
  return result;
}

void Reader::functionType(CXType type, Type& result) {
  result.kind = TypeKind::Function;
  result.elements.push_back(this->type(lib().getResultType(type)));
  // `f()` also counts as variadic to clang.
  const int count = std::max(lib().getNumArgTypes(type), 0);
  result.isVariadic = count > 0 && lib().isFunctionTypeVariadic(type) != 0;
  for (int i = 0; i < count; ++i) {
    Type parameter = this->type(lib().getArgType(type, i));
    // Some versions of clang give the type as it is written, others as C
    // passes it.
    if (parameter.kind == TypeKind::Array) {
      parameter.kind = TypeKind::Pointer;
      parameter.count = 0;
    } else if (parameter.kind == TypeKind::Function) {
      Type pointer;
      pointer.kind = TypeKind::Pointer;
      pointer.elements.push_back(std::move(parameter));
      parameter = std::move(pointer);
    }
    result.elements.push_back(std::move(parameter));
  }
}

Reader::Availability Reader::availability(CXCursor cursor) const {
  Availability result;
  CXPlatformAvailability platforms[16];
  int count = lib().getCursorPlatformAvailability(
      cursor, nullptr, nullptr, nullptr, nullptr, platforms, 16);
  // Also when the target's version no longer has it
  result.isUnavailable =
      lib().getCursorAvailability(cursor) == CXAvailability_NotAvailable;
  for (int i = 0; i < std::min(count, 16); ++i) {
    CXPlatformAvailability& platform = platforms[i];
    const char* name = lib().getCString(platform.Platform);
    if (name != nullptr && name == platform_) {
      const CXVersion& version = platform.Introduced;
      if (version.Major > 0) {
        result.introduced = std::to_string(version.Major);
        if (version.Minor > 0 || version.Subminor > 0) {
          result.introduced += "." + std::to_string(std::max(version.Minor, 0));
        }
        if (version.Subminor > 0) {
          result.introduced += "." + std::to_string(version.Subminor);
        }
      }
    }
    lib().disposeCXPlatformAvailability(&platform);
  }
  return result;
}

std::string Reader::symbol(CXCursor cursor) const {
  std::string name = toString(lib().Cursor_getMangling(cursor));
  // dlsym() adds the underscore that Mach-O symbols start with.
  if (hasSymbolPrefix_ && !name.empty() && name[0] == '_') {
    name.erase(0, 1);
  }
  return name;
}

void Reader::annotate(CXCursor cursor, Declaration& declaration) {
  for (Extension* extension : options_.extensions) {
    extension->annotate(*this, cursor, declaration.facts);
  }
}

void Reader::sort() {
  sortByName(declarations_.functions);
  sortByName(declarations_.variables);
  sortByName(declarations_.constants);
  sortByName(declarations_.records);
  sortByName(declarations_.enums);
  sortByName(declarations_.typedefs);
  sortByName(declarations_.skipped);
  std::stable_sort(
      declarations_.extended.begin(), declarations_.extended.end(),
      [](const auto& a, const auto& b) { return a->name < b->name; });
}

}  // namespace metagen
