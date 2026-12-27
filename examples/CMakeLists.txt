# SPDX-License-Identifier: GPL-3.0-or-later
# The examples, one extension per pattern, each its own project too, built against the installed SDK.
cmake_minimum_required(VERSION 3.20)
project(wxl-examples LANGUAGES CXX)

enable_testing() # each example adds a load test in the fake host

add_subdirectory(events)    # overrides and handlers: priority, once, a filter, answers
add_subdirectory(service)   # publish a service and use it
add_subdirectory(lua)       # a global script function, an interface event and a script around the load
add_subdirectory(storage)   # a file name answered with another, a file that is on no disk, both read back
add_subdirectory(script)    # script functions, a widget and a kept script function, one source for both clients
add_subdirectory(dbc)       # the rows of the game's own tables: a value by id, a table read whole
add_subdirectory(drawing)   # a frame that cuts what it holds, a level, an order inside a layer, where the client can

# The world of entities is a 64-bit client's: this one builds in x64 only.
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    add_subdirectory(ecs)       # entities that come and go, their fields, a component and a system
endif()

# The Game facade, the object handles, interceptors and hooks are the 32-bit client's: these build in x86 only.
if(CMAKE_SIZEOF_VOID_P EQUAL 4)
    add_subdirectory(hello)     # the smallest extension: an override and a handler
    add_subdirectory(observe)   # observable properties, object handles, the Game facade
    add_subdirectory(settings)  # annotated settings and a coroutine
    add_subdirectory(intercept) # interceptors on client functions
    add_subdirectory(hook)      # a raw hook, with low_level
endif()
