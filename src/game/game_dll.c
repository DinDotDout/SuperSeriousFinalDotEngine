#include "dot_engine/dot_engine.h"
#include "game/game_include.h"

////////////////////////////////////////////////////////////////
/// GAME_DLL_FUNCTIONS

DOT_GAME_API void
game_get_api(void *api)
{
    *cast(DOT_GameProcedures*)api = (DOT_GameProcedures){
        .state_size_align = game_state_size_align,
        .init             = game_init,
        .tick             = game_tick,
    };
}
