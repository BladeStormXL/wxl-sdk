# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.20)
project(wxl-hook LANGUAGES CXX)

find_package(WarcraftXL 1.2 CONFIG REQUIRED)
enable_testing()

# wxl.json is written by hand for its permission, "low_level".
wxl_add_extension(wxl-hook SOURCES src/Hook.cpp MANIFEST wxl.json)
# The fake host makes the function up, and calls it as the client would.
wxl_add_load_test(wxl-hook ARGS
    --hookable "IsAddOnLoaded=false"
    --call-hookable "IsAddOnLoaded WxlHookGhost"
    --call-hookable "IsAddOnLoaded Other"
    --expect-log "wxl-hook: hooked"
    --expect-log "hooks: on IsAddOnLoaded"
    --expect-log "hooks: IsAddOnLoaded(WxlHookGhost) = true"
    --expect-log "hooks: IsAddOnLoaded(Other) = false"
    --expect-log "hooks: off IsAddOnLoaded")
