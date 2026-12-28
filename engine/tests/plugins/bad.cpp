// A plugin of this version built on other toolkit headers: plugin_test.cpp expects it refused.
#include <paperboat/toolkit/plugin.hpp>

PAPERBOAT_PLUGIN_EXPORT const char* paperboat_plugin_abi() {
  return "paperboat " PAPERBOAT_SDK_VERSION " (headers 00000000), " PAPERBOAT_PLUGIN_STDLIB;
}
PAPERBOAT_PLUGIN_EXPORT void paperboat_plugin_register(paperboat::toolkit::Registry&) {}
