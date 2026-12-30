#include <cstdio>
#include <string>

#include "metagen/Dump.h"
#include "metagen/Reader.h"
#include "metagen/Selection.h"

using namespace metagen;

namespace {

int failures = 0;

void check(bool condition, const char* text, int line) {
  if (!condition) {
    std::fprintf(stderr, "tests.cpp:%d: %s\n", line, text);
    ++failures;
  }
}
#define CHECK(condition) check(condition, #condition, __LINE__)

void testMatchesPath() {
  CHECK(matchesPath("/ndk/include/vulkan/vulkan.h", "vulkan/vulkan.h"));
  CHECK(matchesPath("vulkan/vulkan.h", "vulkan/vulkan.h"));
  CHECK(matchesPath("C:/ndk/vulkan/vulkan.h", "vulkan/*.h"));
  CHECK(!matchesPath("/ndk/myvulkan/vulkan.h", "vulkan/vulkan.h"));
  CHECK(!matchesPath("/ndk/vulkan/video/codec.h", "vulkan/*.h"));
  CHECK(matchesPath("/ndk/vulkan/video/codec.h", "vulkan/**.h"));
  CHECK(!matchesPath("/ndk/vulkan/vulkan.hpp", "vulkan/*.h"));
}

struct Class : ExtendedDeclaration {
  std::string kind() const override { return "class"; }
  std::string dump() const override { return ""; }
};

// A little of Objective-C, which every libclang can parse on every host.
struct TestExtension : Extension {
  bool type(Reader&, CXType type, Type& result) override {
    if (type.kind != CXType_BlockPointer &&
        type.kind != CXType_ObjCObjectPointer) {
      return false;
    }
    result.kind = TypeKind::Extended;
    result.name = type.kind == CXType_BlockPointer ? "block" : "object";
    return true;
  }

  bool declaration(Reader& reader, CXCursor cursor) override {
    if (lib().getCursorKind(cursor) != CXCursor_ObjCInterfaceDecl) {
      return false;
    }
    auto result = std::make_unique<Class>();
    result->name = toString(lib().getCursorSpelling(cursor));
    reader.declarations().extended.push_back(std::move(result));
    return true;
  }

  void annotate(Reader&, CXCursor cursor,
                std::vector<std::string>& facts) override {
    if (toString(lib().getCursorSpelling(cursor)) == "draw") {
      facts.push_back("drawing");
    }
  }
};

ReadOptions options(const std::string& headers) {
  ReadOptions result;
  result.target = "arm64-apple-ios18.0";
  result.arguments = {"-nostdinc", "-fblocks", "-I" + headers};
  return result;
}

void testExtension(const std::string& headers) {
  TestExtension extension;
  ReadOptions options = ::options(headers);
  options.language = "objective-c";
  options.headers = {"extension.h"};
  options.extensions = {&extension};
  Reader reader(options);
  CHECK(reader.read());
  const std::string expected =
      "target arm64-apple-ios18.0\n"
      "function draw(shape: extended \"object\", done: extended \"block\") -> "
      "void drawing\n"
      "function plain_c(value: int) -> int\n"
      "class Shape\n";
  const std::string actual = dump(reader.declarations());
  CHECK(actual == expected);
  if (actual != expected) std::fputs(actual.c_str(), stderr);
}

struct Everything : Selection {
  bool exports(const std::string&) const override { return true; }
};

void testSelection(const std::string& headers) {
  Everything everything;
  ReadOptions options = ::options(headers);
  options.headers = {"umbrella/umbrella.h"};
  options.selection = &everything;
  Reader reader(options);
  CHECK(reader.read());
  CHECK(reader.declarations().functions.size() == 3);
  CHECK(reader.declarations().records.size() == 2);
}

}  // namespace

int main(int count, char** arguments) {
  if (count != 3) {
    std::fputs("usage: metagen_tests <libclang> <headers>\n", stderr);
    return 2;
  }
  std::string error;
  if (!Libclang::load(arguments[1], error)) {
    std::fprintf(stderr, "%s\n", error.c_str());
    return 1;
  }
  testMatchesPath();
  testExtension(arguments[2]);
  testSelection(arguments[2]);
  return failures == 0 ? 0 : 1;
}
