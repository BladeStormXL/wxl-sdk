# SPDX-License-Identifier: GPL-3.0-or-later
# The examples, one extension per pattern, each its own project too, built against the installed SDK.
cmake_minimum_required(VERSION 3.20)
project(wxl-examples LANGUAGES CXX)

enable_testing() # each example adds a load test in the fake host

add_subdirectory(events)    # overrides and handlers: priority, once, a filter, answers
add_subdirectory(service)   # publish a service and use it
add_subdirectory(lua)       # a global script function, an interface event and a script around the load
add_subdirectory(storage)   # a file name answered with another, a file that is on no disk, both read back
add_subdirectory(script)    # script functions, a widget and a kept script function
add_subdirectory(dbc)       # the rows of the game's own tables: a value by id, a table read whole
add_subdirectory(drawing)   # a frame that cuts what it holds, a level, an order inside a layer, where the client can
add_subdirectory(ecs)       # entities that come and go, their fields, a component and a system
add_subdirectory(settings)  # annotated settings, and what is done when one changes
add_subdirectory(hook)      # a function of the client hooked by its name
