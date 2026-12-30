#pragma once

#include <clang-c/Index.h>

#include <string>

namespace metagen {

// Every libclang function the generator may call. All of them exist in LLVM 17,
// the oldest version supported.
#define METAGEN_LIBCLANG_FUNCTIONS(X) \
  X(createIndex)                      \
  X(disposeIndex)                     \
  X(parseTranslationUnit2)            \
  X(disposeTranslationUnit)           \
  X(getTranslationUnitCursor)         \
  X(getClangVersion)                  \
  X(getNumDiagnostics)                \
  X(getDiagnostic)                    \
  X(getDiagnosticSeverity)            \
  X(formatDiagnostic)                 \
  X(defaultDiagnosticDisplayOptions)  \
  X(disposeDiagnostic)                \
  X(getCString)                       \
  X(disposeString)                    \
  X(visitChildren)                    \
  X(hashCursor)                       \
  X(equalCursors)                     \
  X(getNullCursor)                    \
  X(Cursor_isNull)                    \
  X(getCanonicalCursor)               \
  X(getCursorDefinition)              \
  X(getCursorKind)                    \
  X(getCursorSpelling)                \
  X(getCursorType)                    \
  X(isInvalidDeclaration)             \
  X(getCursorLinkage)                 \
  X(getCursorLocation)                \
  X(getCursorExtent)                  \
  X(getCursorAvailability)            \
  X(getCursorPlatformAvailability)    \
  X(disposeCXPlatformAvailability)    \
  X(getExpansionLocation)             \
  X(Location_isFromMainFile)          \
  X(getFileName)                      \
  X(File_isEqual)                     \
  X(getIncludedFile)                  \
  X(Cursor_getMangling)               \
  X(Cursor_isBitField)                \
  X(Cursor_isFunctionInlined)         \
  X(Cursor_isMacroBuiltin)            \
  X(Cursor_isMacroFunctionLike)       \
  X(Cursor_getOffsetOfField)          \
  X(Cursor_getNumArguments)           \
  X(Cursor_getArgument)               \
  X(getFieldDeclBitWidth)             \
  X(getEnumDeclIntegerType)           \
  X(getEnumConstantDeclValue)         \
  X(getEnumConstantDeclUnsignedValue) \
  X(getTypedefDeclUnderlyingType)     \
  X(getTypeDeclaration)               \
  X(getCanonicalType)                 \
  X(getTypeSpelling)                  \
  X(isConstQualifiedType)             \
  X(getPointeeType)                   \
  X(getResultType)                    \
  X(getNumArgTypes)                   \
  X(getArgType)                       \
  X(isFunctionTypeVariadic)           \
  X(getArrayElementType)              \
  X(getArraySize)                     \
  X(Type_getNamedType)                \
  X(Type_getSizeOf)                   \
  X(Type_getAlignOf)                  \
  X(Type_visitFields)                 \
  X(Cursor_Evaluate)                  \
  X(EvalResult_getKind)               \
  X(EvalResult_getAsLongLong)         \
  X(EvalResult_getAsUnsigned)         \
  X(EvalResult_isUnsignedInt)         \
  X(EvalResult_getAsDouble)           \
  X(EvalResult_getAsStr)              \
  X(EvalResult_dispose)               \
  X(tokenize)                         \
  X(getTokenSpelling)                 \
  X(disposeTokens)

// libclang as a table, so that one build of the reader works both with a
// libclang loaded at run time and with one linked in.
struct Libclang {
#define METAGEN_DECLARE(name) decltype(&::clang_##name) name = nullptr;
  METAGEN_LIBCLANG_FUNCTIONS(METAGEN_DECLARE)
#undef METAGEN_DECLARE

  // Loads a libclang shared library for the rest of the process.
  static bool load(const std::string& path, std::string& error);

  // Uses the libclang linked into the process. Only in the
  // metagen_linked_libclang library, which an embedder links with its own.
  static void useLinked();

  static const Libclang& get();

 private:
  static Libclang& instance();
};

inline const Libclang& lib() { return Libclang::get(); }

// Takes ownership of the string.
std::string toString(CXString string);

}  // namespace metagen
