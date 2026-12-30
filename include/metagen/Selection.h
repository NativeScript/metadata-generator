#pragma once

#include <string>
#include <vector>

namespace metagen {

// Decides which files' declarations belong to the library. Declarations of
// other files are read only as far as the library's own use them.
class Selection {
 public:
  virtual ~Selection() = default;
  // `path` has forward slashes on every host.
  virtual bool exports(const std::string& path) const = 0;
};

// Whether `path` ends with a match of `pattern`, starting at a folder or file
// name. `*` matches within a name, `**` across folders.
bool matchesPath(const std::string& path, const std::string& pattern);

}  // namespace metagen
