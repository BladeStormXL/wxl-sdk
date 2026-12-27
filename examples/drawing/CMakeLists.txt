# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.20)
project(wxl-drawing LANGUAGES CXX)

find_package(WarcraftXL 1.2 CONFIG REQUIRED)

wxl_add_extension(wxl-drawing SOURCES src/Drawing.cpp)
# The fake host draws nothing, as a 32-bit client: the extension says so once, and its functions tell the scripts.
wxl_add_load_test(wxl-drawing ARGS
    --load game
    --call "WxlDrawing_Clip @Panel:Frame"
    --call "WxlDrawing_Clip 7"
    --call "WxlDrawing_Order @Art:Texture 2"
    --call "WxlDrawing_Slices @Art:Texture 0 0.5 0 0.5 8"
    --call "WxlDrawing_Turn @Art:Texture 0.25"
    --expect-log "wxl-drawing: no wxl.drawing service, nothing more is drawn"
    --expect-log "script: WxlDrawing_Clip(<widget 1>) = \"refused\""
    --expect-log "script: WxlDrawing_Clip(7) raised: a widget is expected"
    --expect-log "script: WxlDrawing_Order(<widget 2>, 2) = \"refused\""
    --expect-log "script: WxlDrawing_Slices(<widget 2>, 0, 0.5, 0, 0.5, 8) = \"refused\""
    --expect-log "script: WxlDrawing_Turn(<widget 2>, 0.25) = \"refused\"")
