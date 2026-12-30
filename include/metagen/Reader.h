#pragma once

#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "metagen/Declarations.h"
#include "metagen/Libclang.h"
#include "metagen/Selection.h"

namespace metagen {

class Reader;

// Adds a language whose declarations and types appear in C headers.
class Extension {
 public:
  virtual ~Extension() = default;

  // Reads a type C does not have. Called for every type before C's own rules.
  virtual bool type(Reader&, CXType, Type&) { return false; }

  // Reads a declaration C does not have, by adding to Reader::declarations().
  // Called for exported declarations only.
  virtual bool declaration(Reader&, CXCursor) { return false; }

  // Adds to what is known about a function, variable, record or enum.
  virtual void annotate(Reader&, CXCursor,
                        std::vector<std::string>& /*facts*/) {}
};

struct ReadOptions {
  std::string target;
  // As written in an #include <>, or absolute paths. The library exports what
  // these files declare, and nothing they include.
  std::vector<std::string> headers;
  // Patterns for more files to export, for headers that only include others.
  // See matchesPath().
  std::vector<std::string> exports;
  // Replaces the two rules above
  const Selection* selection = nullptr;
  // The value of clang's -x
  std::string language = "c";
  std::vector<std::string> arguments;
  std::vector<Extension*> extensions;
  // Reads what it can when clang reports errors, instead of failing
  bool allowErrors = false;
};

class Reader {
 public:
  explicit Reader(const ReadOptions& options);
  ~Reader();
  Reader(const Reader&) = delete;
  Reader& operator=(const Reader&) = delete;

  // Returns false with a message in errors() when the headers cannot be read.
  bool read();

  Declarations& declarations() { return declarations_; }
  const std::vector<std::string>& errors() const { return errors_; }

  // For extensions
  Type type(CXType type);
  bool isExported(CXCursor cursor) const;

 private:
  struct CursorHash {
    size_t operator()(const CXCursor& cursor) const {
      return lib().hashCursor(cursor);
    }
  };
  struct CursorEqual {
    bool operator()(const CXCursor& a, const CXCursor& b) const {
      return lib().equalCursors(a, b) != 0;
    }
  };

  struct Availability {
    std::string introduced;
    bool isUnavailable = false;
  };

  struct Macro {
    CXCursor cursor = {};
    enum { Unknown, Expression, NotExpression } state = Unknown;
  };

  std::string includes() const;
  CXTranslationUnit parse(const std::string& source, unsigned options);
  bool hasErrors(CXTranslationUnit unit);
  void findExportedFiles(CXCursor root);

  void nameUnnamedTags(CXCursor root);
  void nameTagIn(CXType type, const std::string& name, bool isTypedef);
  void nameTag(CXCursor tag, const std::string& name);
  std::string tagName(CXCursor tag);
  CXCursor definedTag(CXCursor tag) const;

  void visit(CXCursor cursor);
  void readFunction(CXCursor cursor);
  void readVariable(CXCursor cursor);
  void readRecord(CXCursor cursor, bool isExported);
  void readEnum(CXCursor cursor, bool isExported);
  void readTypedef(CXCursor cursor);
  void readUsedTags();
  bool readTarget(CXCursor root);
  bool readMacros(CXTranslationUnit unit);
  bool isExpression(CXTranslationUnit unit, Macro& macro);
  bool evaluate(CXCursor variable, Constant& constant);

  void functionType(CXType type, Type& result);
  Availability availability(CXCursor cursor) const;
  std::string symbol(CXCursor cursor) const;
  void annotate(CXCursor cursor, Declaration& declaration);
  void sort();

  const ReadOptions& options_;
  CXIndex index_ = nullptr;
  CXTranslationUnit unit_ = nullptr;
  // The target's name in availability attributes, or empty
  std::string platform_;
  bool hasSymbolPrefix_ = false;
  Declarations declarations_;
  std::vector<std::string> errors_;

  std::vector<CXFile> exportedFiles_;
  mutable std::unordered_map<CXFile, bool> isFileExported_;

  std::unordered_map<CXCursor, std::string, CursorHash, CursorEqual> tagNames_;
  std::set<std::string> usedTagNames_;
  // By the name after `struct`, `union` or `enum`
  std::unordered_map<std::string, CXCursor> definedTags_;
  // Those named after a field or variable
  std::unordered_set<CXCursor, CursorHash, CursorEqual> unnamedTags_;
  std::unordered_set<CXCursor, CursorHash, CursorEqual> readTags_;
  std::vector<CXCursor> usedTags_;
  std::unordered_map<std::string, size_t> functions_;
  std::set<std::string> variables_;
  std::set<std::string> constants_;
  std::set<std::string> typedefs_;
  std::unordered_map<std::string, Macro> macros_;
};

}  // namespace metagen
