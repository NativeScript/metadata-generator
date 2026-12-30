#include "metagen/Libclang.h"

namespace metagen {

void Libclang::useLinked() {
  Libclang& table = instance();
#define METAGEN_LINK(name) table.name = &::clang_##name;
  METAGEN_LIBCLANG_FUNCTIONS(METAGEN_LINK)
#undef METAGEN_LINK
}

}  // namespace metagen
