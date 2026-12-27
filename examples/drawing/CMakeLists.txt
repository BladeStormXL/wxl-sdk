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
    --call "WxlDrawing_Can masks"
    --call "WxlDrawing_Mask @Art:Texture @Round:Texture"
    --call "WxlDrawing_Sweep @Art:Texture 0.25 1"
    --call "WxlDrawing_OwnDrawing @Clock:Cooldown false"
    --call "WxlDrawing_Animate @Moves:Animation @Art:Texture turn 0 1"
    --call "WxlDrawing_KeepAlpha @Group:AnimationGroup true"
    --call "WxlDrawing_Lines @Words:FontString 2 1.5"
    --call "WxlDrawing_Flat @Panel:Frame true"
    --call "WxlDrawing_Scale @Art:Texture 2"
    --expect-log "wxl-drawing: no wxl.drawing service, nothing more is drawn"
    --expect-log "script: WxlDrawing_Clip(<widget 1>) = \"refused\""
    --expect-log "script: WxlDrawing_Clip(7) raised: a widget is expected"
    --expect-log "script: WxlDrawing_Order(<widget 2>, 2) = \"refused\""
    --expect-log "script: WxlDrawing_Slices(<widget 2>, 0, 0.5, 0, 0.5, 8) = \"refused\""
    --expect-log "script: WxlDrawing_Turn(<widget 2>, 0.25) = \"refused\""
    --expect-log "script: WxlDrawing_Can(\"masks\") = false"
    --expect-log "script: WxlDrawing_Mask(<widget 2>, <widget 3>) = \"refused\""
    --expect-log "script: WxlDrawing_Sweep(<widget 2>, 0.25, 1) = \"refused\""
    --expect-log "script: WxlDrawing_OwnDrawing(<widget 4>, false) = \"refused\""
    --expect-log "script: WxlDrawing_Animate(<widget 5>, <widget 2>, \"turn\", 0, 1) = \"refused\""
    --expect-log "script: WxlDrawing_KeepAlpha(<widget 6>, true) = \"refused\""
    --expect-log "script: WxlDrawing_Lines(<widget 7>, 2, 1.5) = \"refused\""
    --expect-log "script: WxlDrawing_Flat(<widget 1>, true) = \"refused\""
    --expect-log "script: WxlDrawing_Scale(<widget 2>, 2) = \"refused\"")
