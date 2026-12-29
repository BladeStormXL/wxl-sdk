# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.20)
project(wxl-dbc LANGUAGES CXX)

find_package(WarcraftXL 1.2 CONFIG REQUIRED)
enable_testing()

wxl_add_extension(wxl-dbc SOURCES src/Dbc.cpp)
# The fake host holds no table of the game: the extension says so and goes on.
wxl_add_load_test(wxl-dbc ARGS --expect-log "wxl-dbc: no wxl.dbc service, nothing to do")
