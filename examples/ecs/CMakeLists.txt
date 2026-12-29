# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.20)
project(wxl-ecs LANGUAGES CXX)

find_package(WarcraftXL 1.2 CONFIG REQUIRED)
enable_testing()

wxl_add_extension(wxl-ecs SOURCES src/Ecs.cpp)
# The fake host has no world of entities: the extension says so and stays loaded.
wxl_add_load_test(wxl-ecs ARGS --expect-log "wxl-ecs: #1 start: no wxl.ecs service, nothing to follow")
