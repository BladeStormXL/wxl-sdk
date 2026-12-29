# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.20)
project(wxl-storage LANGUAGES CXX)

find_package(WarcraftXL 1.2 CONFIG REQUIRED)
enable_testing()

wxl_add_extension(wxl-storage SOURCES src/Storage.cpp)
# The fake host asks the redirects and the providers for what is read through wxl.files.
wxl_add_load_test(wxl-storage ARGS
    --expect-log "wxl-storage: #1 start: a redirect and a provider registered"
    --expect-log "wxl-storage: #2 wxl-storage\\made.txt read: 26 bytes, as provided"
    --expect-log "wxl-storage: #3 wxl-storage\\asked.txt read: 26 bytes, the redirect led to the provided file"
    --expect-log "wxl-storage: #4 wxl-storage\\none.txt: no such file, as it should be"
    --expect-log "wxl-storage: #6 stop, 0 line(s) marked wrong")
