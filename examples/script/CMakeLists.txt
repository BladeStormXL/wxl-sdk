# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.20)
project(wxl-script LANGUAGES CXX)

find_package(WarcraftXL 1.2 CONFIG REQUIRED)

wxl_add_extension(wxl-script SOURCES src/Script.cpp)
# The fake host calls the functions as a script would: a widget described, a sum that fails, a function of an addon
# kept and called at the next frame, a widget followed over a reload.
wxl_add_load_test(wxl-script ARGS
    --load game
    --call "WxlScript_Describe @Panel:Button"
    --call "WxlScript_Sum 1 2 3"
    --call "WxlScript_Sum 1 two"
    --call "WxlScript_Describe 7"
    --call "WxlScript_Watch @Panel:Button"
    --call-addon "WxlScript_Later &AnAddon/callback"
    --update 16
    --load reload --update 16
    --expect-log "wxl-script: #1 start: four functions added"
    --expect-log "wxl-script: #2 describe: Panel is a Button (a Frame), 0 wide, parent (none)"
    --expect-log "script: WxlScript_Describe(<widget 1>) = \"Panel\", \"Button\", 0"
    --expect-log "wxl-script: #3 sum: 1+2+3 = 6"
    --expect-log "wxl-script: #4 sum: argument 2 is not a number, the call fails with 1 object(s) alive"
    --expect-log "script: WxlScript_Sum(1, \"two\") raised: a number is expected at argument 2"
    --expect-log "script: WxlScript_Describe(7) raised: a widget is expected"
    --expect-log "wxl-script: #5 watch: Panel followed"
    --expect-log "wxl-script: #6 later: a function kept, given by an addon"
    --expect-log "script: callback(4, \"later\") called as AnAddon"
    --expect-log "wxl-script: #7 later: the function was called and returned"
    --expect-log "wxl-script: #8 watch: the widget is gone, its handle answers nothing"
    --expect-log "wxl-script: #9 stop, 0 line(s) marked wrong")
