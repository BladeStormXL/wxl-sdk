# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.20)
project(wxl-lua LANGUAGES CXX)

find_package(WarcraftXL 1.2 CONFIG REQUIRED)
enable_testing()

wxl_add_extension(wxl-lua SOURCES src/Lua.cpp)
# The login screens, the game, an addon, a /reload: a frame five seconds after each interface, then the function.
wxl_add_load_test(wxl-lua ARGS
    --load glue --update 5000
    --load game --update 5000
    --load addon:Example --load reload --update 5000
    --call WxlLua_Raised
    --expect-log "lua: function WxlLua_Raised"
    --expect-log "interface: event WXL_LUA_TICK declared for glue+game"
    --expect-log "interface: script wxl-lua run after load 1 (glue)"
    --expect-log "interface: WXL_LUA_TICK raised in glue: 1, \"tick\""
    --expect-log "interface: script wxl-lua run after load 2 (game)"
    --expect-log "interface: WXL_LUA_TICK raised in game: 2, \"tick\""
    --expect-log "interface: script wxl-lua run after load 4 (game)"
    --expect-log "interface: WXL_LUA_TICK raised in game: 3, \"tick\""
    --expect-log "wxl-lua: raised WXL_LUA_TICK 3"
    --expect-log "lua: WxlLua_Raised() = 3")
