#include <cstdio>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "metagen/Binary.h"
#include "metagen/Dump.h"
#include "metagen/Exports.h"
#include "metagen/Reader.h"
#include "metagen/Typings.h"
#include "metagen/binary/Describe.h"

#ifdef _WIN32
#define NOMINMAX
#include <fcntl.h>
#include <io.h>
#include <windows.h>
#endif

namespace {

constexpr const char* kUsage =
    R"(usage: metadata-generator generate --module <name> --libclang <path>
           --target <triple> --header <header>... [options]
           [-- <clang arguments>]
       metadata-generator dump --libclang <path> --target <triple>
           --header <header>... [options] [-- <clang arguments>]
       metadata-generator describe <metadata file>

`generate` writes the metadata and typings of a C library for one target.
`dump` prints what the library declares. `describe` prints what a metadata file
holds, after checking that it is valid.

  --libclang <path>   the libclang shared library to load, 17 or newer
  --target <triple>   such as aarch64-linux-android35
  --header <header>   a header to read, as written in an #include <>, or an
                      absolute path. What it declares is exported; what it
                      includes is not.
  --export <pattern>  also export what matching headers declare, for a header
                      that only includes others: 'vulkan/*.h'. '**' also
                      matches folders.
  --allow-errors      read what can be read when clang reports errors

dump:
  --output <path>     write to a file instead of the standard output

generate:
  --module <name>     what follows "ns:native/" in an import: android/sqlite3
  --library <name>    what the runtime loads to find the symbols: libsqlite3.so
  --system            the library belongs to the platform
  --output <path>     where to write the metadata
  --typings <path>    where to write the TypeScript declarations
  --skipped <path>    where to list what is left out, and why
)";

struct CommandLine {
  std::string libclang;
  std::string output;
  std::string typings;
  std::string skipped;
  bool isGenerate = false;
  metagen::ModuleOptions module;
  metagen::ReadOptions options;
};

bool parse(const std::vector<std::string>& arguments, CommandLine& result,
           std::string& error) {
  if (arguments.empty() ||
      (arguments[0] != "dump" && arguments[0] != "generate")) {
    error = arguments.empty() ? "no command" : "no command " + arguments[0];
    return false;
  }
  result.isGenerate = arguments[0] == "generate";
  for (size_t i = 1; i < arguments.size(); ++i) {
    const std::string& name = arguments[i];
    if (name == "--") {
      result.options.arguments.assign(arguments.begin() + i + 1,
                                      arguments.end());
      break;
    }
    if (name == "--allow-errors") {
      result.options.allowErrors = true;
      continue;
    }
    if (name == "--system" && result.isGenerate) {
      result.module.isSystem = true;
      continue;
    }
    std::string value;
    if (i + 1 < arguments.size()) {
      value = arguments[i + 1];
    }
    if (name == "--libclang") {
      result.libclang = value;
    } else if (name == "--target") {
      result.options.target = value;
    } else if (name == "--header") {
      result.options.headers.push_back(value);
    } else if (name == "--export") {
      result.options.exports.push_back(value);
    } else if (name == "--output") {
      result.output = value;
    } else if (name == "--module" && result.isGenerate) {
      result.module.name = value;
    } else if (name == "--library" && result.isGenerate) {
      result.module.libraries.push_back(value);
    } else if (name == "--typings" && result.isGenerate) {
      result.typings = value;
    } else if (name == "--skipped" && result.isGenerate) {
      result.skipped = value;
    } else {
      error = "no option " + name;
      return false;
    }
    if (value.empty()) {
      error = name + " needs a value";
      return false;
    }
    ++i;
  }
  if (result.libclang.empty()) {
    error = "--libclang is missing";
  } else if (result.options.target.empty()) {
    error = "--target is missing";
  } else if (result.options.headers.empty()) {
    error = "--header is missing: a library has to be named to be read";
  } else if (result.isGenerate && result.module.name.empty()) {
    error = "--module is missing";
  } else if (result.isGenerate && result.output.empty() &&
             result.typings.empty()) {
    error = "--output and --typings are missing: there is nothing to write";
  }
  return error.empty();
}

std::filesystem::path pathOf(const std::string& utf8) {
  return std::filesystem::path(std::u8string(utf8.begin(), utf8.end()));
}

int describe(const std::string& path) {
  std::ifstream file(pathOf(path), std::ios::binary);
  const std::vector<char> bytes((std::istreambuf_iterator<char>(file)),
                                std::istreambuf_iterator<char>());
  if (!file.is_open() || file.bad()) {
    std::fprintf(stderr, "cannot read %s\n", path.c_str());
    return 1;
  }
  std::string text;
  std::string error;
  if (!metagen::binary::describe(reinterpret_cast<const uint8_t*>(bytes.data()),
                                 bytes.size(), text, error)) {
    std::fprintf(stderr, "%s: %s\n", path.c_str(), error.c_str());
    return 1;
  }
  std::fwrite(text.data(), 1, text.size(), stdout);
  return 0;
}

bool write(const std::string& path, const char* data, size_t size) {
  std::ofstream file(pathOf(path), std::ios::binary);
  file.write(data, static_cast<std::streamsize>(size));
  file.close();
  if (!file) {
    std::fprintf(stderr, "cannot write %s\n", path.c_str());
    return false;
  }
  return true;
}

bool write(const std::string& path, const std::string& text) {
  return write(path, text.data(), text.size());
}

int generate(const CommandLine& commandLine,
             const metagen::Declarations& declarations) {
  const metagen::Exports exports(declarations);
  if (!commandLine.output.empty()) {
    metagen::binary::Bytes bytes;
    try {
      bytes = metagen::toBinary(exports, commandLine.module);
    } catch (const std::runtime_error& failure) {
      std::fprintf(stderr, "%s\n", failure.what());
      return 1;
    }
    if (!write(commandLine.output, reinterpret_cast<const char*>(bytes.data()),
               bytes.size())) {
      return 1;
    }
  }
  if (!commandLine.typings.empty() &&
      !write(commandLine.typings,
             metagen::toTypings(exports, commandLine.module.name))) {
    return 1;
  }
  if (!commandLine.skipped.empty()) {
    std::string text;
    for (const std::vector<metagen::Skipped>* list :
         {&declarations.skipped, &exports.skipped}) {
      for (const metagen::Skipped& skipped : *list) {
        text += skipped.name + ": " + skipped.reason + "\n";
      }
    }
    if (!write(commandLine.skipped, text)) return 1;
  }
  return 0;
}

int run(const std::vector<std::string>& arguments) {
  if (arguments.size() == 2 && arguments[0] == "describe") {
    return describe(arguments[1]);
  }
  CommandLine commandLine;
  std::string error;
  if (!parse(arguments, commandLine, error)) {
    std::fprintf(stderr, "%s\n\n%s", error.c_str(), kUsage);
    return 2;
  }
  if (!metagen::Libclang::load(commandLine.libclang, error)) {
    std::fprintf(stderr, "%s\n", error.c_str());
    return 1;
  }

  metagen::Reader reader(commandLine.options);
  const bool isRead = reader.read();
  for (const std::string& message : reader.errors()) {
    std::fprintf(stderr, "%s\n", message.c_str());
  }
  if (!isRead) {
    return 1;
  }

  if (commandLine.isGenerate) {
    return generate(commandLine, reader.declarations());
  }
  const std::string text = metagen::dump(reader.declarations());
  if (commandLine.output.empty()) {
    std::fwrite(text.data(), 1, text.size(), stdout);
    return 0;
  }
  return write(commandLine.output, text) ? 0 : 1;
}

}  // namespace

#ifdef _WIN32
int wmain(int count, wchar_t** values) {
  // The output is the same on every host, line ends included.
  _setmode(_fileno(stdout), _O_BINARY);
  std::vector<std::string> arguments;
  for (int i = 1; i < count; ++i) {
    int size = WideCharToMultiByte(CP_UTF8, 0, values[i], -1, nullptr, 0,
                                   nullptr, nullptr);
    std::string argument(size, '\0');
    WideCharToMultiByte(CP_UTF8, 0, values[i], -1, argument.data(), size,
                        nullptr, nullptr);
    argument.pop_back();
    arguments.push_back(argument);
  }
  return run(arguments);
}
#else
int main(int count, char** values) {
  return run(std::vector<std::string>(values + 1, values + count));
}
#endif
