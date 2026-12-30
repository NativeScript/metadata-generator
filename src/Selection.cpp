#include "metagen/Selection.h"

namespace metagen {

namespace {

bool matches(const char* text, const char* pattern) {
  while (*pattern != '\0') {
    if (*pattern == '*') {
      const bool acrossFolders = pattern[1] == '*';
      pattern += acrossFolders ? 2 : 1;
      for (;; ++text) {
        if (matches(text, pattern)) {
          return true;
        }
        if (*text == '\0' || (*text == '/' && !acrossFolders)) {
          return false;
        }
      }
    }
    if (*text != *pattern) {
      return false;
    }
    ++text;
    ++pattern;
  }
  return *text == '\0';
}

}  // namespace

bool matchesPath(const std::string& path, const std::string& pattern) {
  if (matches(path.c_str(), pattern.c_str())) {
    return true;
  }
  for (size_t slash = path.find('/'); slash != std::string::npos;
       slash = path.find('/', slash + 1)) {
    if (matches(path.c_str() + slash + 1, pattern.c_str())) {
      return true;
    }
  }
  return false;
}

}  // namespace metagen
