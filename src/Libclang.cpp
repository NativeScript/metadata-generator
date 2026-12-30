#include "metagen/Libclang.h"

#include <cstdio>
#include <cstdlib>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace metagen {

namespace {

#ifdef _WIN32
void* openLibrary(const std::string& path, std::string& error) {
  int length = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, nullptr, 0);
  std::wstring wide(length, L'\0');
  MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, wide.data(), length);
  HMODULE module = LoadLibraryW(wide.c_str());
  if (module == nullptr) {
    error = "cannot load " + path + ": error " + std::to_string(GetLastError());
  }
  return module;
}

void* findSymbol(void* library, const char* name) {
  return reinterpret_cast<void*>(
      GetProcAddress(static_cast<HMODULE>(library), name));
}
#else
void* openLibrary(const std::string& path, std::string& error) {
  void* library = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
  if (library == nullptr) {
    error = dlerror();
  }
  return library;
}

void* findSymbol(void* library, const char* name) {
  return dlsym(library, name);
}
#endif

}  // namespace

Libclang& Libclang::instance() {
  static Libclang table;
  return table;
}

const Libclang& Libclang::get() {
  const Libclang& table = instance();
  if (table.createIndex == nullptr) {
    std::fputs("libclang is used before it is loaded\n", stderr);
    std::abort();
  }
  return table;
}

bool Libclang::load(const std::string& path, std::string& error) {
  void* library = openLibrary(path, error);
  if (library == nullptr) {
    return false;
  }
  Libclang table;
#define METAGEN_LOAD(name)                                   \
  table.name = reinterpret_cast<decltype(table.name)>(       \
      findSymbol(library, "clang_" #name));                  \
  if (table.name == nullptr) {                               \
    error = path + " has no clang_" #name ", it is too old"; \
    return false;                                            \
  }
  METAGEN_LIBCLANG_FUNCTIONS(METAGEN_LOAD)
#undef METAGEN_LOAD
  instance() = table;
  return true;
}

std::string toString(CXString string) {
  const char* characters = lib().getCString(string);
  std::string result = characters != nullptr ? characters : "";
  lib().disposeString(string);
  return result;
}

}  // namespace metagen
