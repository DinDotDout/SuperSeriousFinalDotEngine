// The hot reload host: the exe that stays loaded for the whole run. It holds base with hot
// reload and the third party libraries (third_party.c, its own translation unit), and loads the
// engine module. Changes here need a restart
#define DOT_HOT_RELOAD_HOST 1
#include "dot_engine/dot_engine_config.h"
#include "base/base_include.h"
