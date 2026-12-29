<div align="center">

<img src="assets/banner.svg" alt="wxl-sdk" width="100%">

[![License](https://img.shields.io/badge/license-GPLv3-d49a45?style=flat-square&labelColor=0a0a0a)](LICENSE)
[![Client](https://img.shields.io/badge/client-3.3.5a%20·%2012340-c9ccd1?style=flat-square&labelColor=0a0a0a)](#build-and-test)
[![SDK](https://img.shields.io/badge/SDK-1.2-d49a45?style=flat-square&labelColor=0a0a0a)](#build-and-test)
[![Platform](https://img.shields.io/badge/platform-Win64-c9ccd1?style=flat-square&labelColor=0a0a0a)](#build-and-test)

</div>

# wxl-sdk

The WarcraftXL SDK is what an extension builds against: the headers and a CMake package. It is for the 64-bit
client alone: an extension holds no address of the client, it stands on the services the core publishes.

## Build and test

With clang for mingw-w64 (llvm-mingw) and Ninja, from Linux or from Git for Windows bash:

```sh
./build.sh --test
```

The build is in `build`. An extension is a 64-bit DLL, and its `wxl.json` says so in `extension.arch`, `"x64"`: the core
refuses one that does not.

## A service or a hook

An extension asks the services first (`WXL_*Api`, and the C++ over each): `wxl.script`, `wxl.interface`, `wxl.storage`, `wxl.items` and the others.
A service says what it promises, its calls are guarded, and it is the same on the next client.

A hook is for what no service gives. `wxl::Hook` puts a function of the extension in the place of one of the client, by its name:

```cpp
#include <wxl/Hook.hpp>
#include <wxl/hooks/AddOns.hpp>          // made from the client's program

using namespace wxl;

Hook<hooks::IsAddOnLoaded> loaded;       // at namespace scope

class Mine : public Extension
{
    void OnStart() override
    {
        loaded.Attach([](const char* name) -> bool {
            return !std::strcmp(name, "Mine") || loaded.Next(name);
        });
    }
};
Export<Mine> extension;
```

`wxl.json` needs `"permissions": { "low_level": true }`. The whole of it is in `examples/hook`.

- **Before**: do it, then `return loaded.Next(...)`. **After**: call `Next`, do it, return its result or another. **Instead**: do not call `Next`.
- **Order.** `Attach(function, order)`: the lowest is called first, 0 is usual; of the same, the one attached last. `Next` goes to the next
  extension's hook, then to the client's function.
- **The headers of the functions** are made from the client's program, one for each of its source files, for one version of it. They are
  not part of the SDK; `examples/hook/src/AddOns.hpp` is written by hand to show their form. The compiler refuses a hook whose arguments
  or result are not those of the function. Write `hooks::Name` in full, for some names are also names of `wxl`. The name of an overload holds
  its arguments, and may change with the client.
- **Another client.** A function that is gone, renamed or changed there refuses the hook. The log has one error with the extension, the
  function and the reason, `Attach` answers the reason, and the extension goes on without it: say what it does then. `Hook<...>::Can()` asks
  without an error.
- **Structures.** A hook that only passes a pointer on works whatever is behind it. One that reads or writes fields says so, and is then
  refused by a client where they are others: `Hook<hooks::Something, ReadsFields>`. A structure that is itself in the call needs no
  word: the types and places of its fields are part of the signature.
- **A pointer to a class** is not one to its base: never cast between two types of the headers. `hooks::Base<hooks::types::CLayoutFrame>(frame)`
  gives a frame as a `CLayoutFrame`, and the compiler refuses a class it is not made of. A hook that uses it says `ReadsFields`.
- **A class with a copy or a destructor of its own** goes by its address, and is a pointer in the headers. As the result it is written
  `R*(R* result, ...)`: the function builds it where `result` points. Call `Next` once at most, with the same `result`, and return it; without
  `Next`, build the result there. A hook that reads or writes such a class says `ReadsFields`.
- **The end.** `Detach()` takes a hook away, on any thread: it is not called again once that has returned. The core takes them away itself
  when the extension is disabled, and those of all the extensions before the first `OnStop`; it then waits for the calls that still run, a
  second at most. A call that lasts longer finds every DLL still there, for none is freed then: `OnStop` runs all the same, by `WXL_Stop`, so
  that nothing to be saved is lost. An extension built with an SDK before `WXL_Stop` stays in memory too, but is not told, and the log has an
  error that says so. So `OnStop` saves, and frees nothing that a hook uses. The static objects of a DLL that stayed end with the process,
  when its other threads are gone: nothing in their destructors may wait for a thread.

What no client lets be hooked: what draws the world, the mathematics, the memory, the mixing of the sound, what talks to the graphics card, for
they are called too often; and what decides the rights of a script, for the rest of the interface stands on it.

In a hook:

- **`Next` may not come back.** A function of the scripts raises script errors, and one jumps over the hook. No destructor runs then: hold no
  lock, no memory and no object whose end matters across `Next` there. What must be put back goes into
  `hook.NextFinally([] { busy = false; }, arguments...)`, whose function runs in both cases; it calls nothing of the client.
- **Nothing leaves by a jump.** A C++ exception that comes out of a hook ends the client, with the extension and the function in the log:
  catch it inside. A script error of the extension's own is not raised from a hook.
- **Any thread, several at once.** Files, pictures and models are read on other threads than the main one. What the hook shares is then
  atomic or under a lock (not held across `Next`), and most services are not for there. The headers mark the functions known to run on other
  threads; without that mark it is not known.
- **Nothing guards it.** A fault in a hook is a fault of the client, which ends. `Guarded([&] { ... })` around the extension's own work, without
  `Next` in it, guards it, and tells the core whose code calls its services.
- **An argument that says whose code a script is** goes on unchanged.

## An extension of one's own

`./build.sh --install <prefix>` puts the package into a folder of your choice. An extension is a CMake project beside it, with the four lines of
any `examples/*/CMakeLists.txt`:

```sh
cmake -S my-extension -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_PREFIX_PATH=<prefix> -DCMAKE_TOOLCHAIN_FILE=<prefix>/lib/cmake/WarcraftXL/toolchain/mingw-x86_64.cmake
cmake --build build
ctest --test-dir build       # its load test, in a host that stands in for the client
```

The build has `Extensions/<name>/<name>.dll` with its `wxl.json`: that folder goes into `Extensions` beside the client's program, and
`WarcraftXL64.dll` beside the program itself. `-DCLIENT_PATH=<folder of the client>` copies the extension there at each build.

## The log

The type of the build says which lines an extension has. In Debug, all of them. In Release, and in every type that defines
`NDEBUG`, the errors alone: `Log::Trace`, `Debug`, `Info` and `Warn` are nothing, with no format and no text in the DLL, and so are
those lines of a `wxl.ecs` table logged through `Ecs::Log`.

`-DWXL_LOG_VERBOSE=ON` gives every line to an optimised build, `OFF` the errors alone to a Debug one; empty, the default, leaves it to
the type. The option is the extension's own, read when it is configured: `WarcraftXL::sdk` carries it to all that links it.
A DLL that is built already keeps the lines it has.

- `Log::kVerbose` is the answer as a constant: `if constexpr (Log::kVerbose)` leaves out what is counted for a line only.
- `Log::Info` and the others are functions: an argument that calls something is still evaluated in a build without the line.
  `WXL_LOG(Info, "{} rows", Count())` evaluates it only when the line is written.
- `WXL_LOG_LEVEL`, in the client's folder, chooses among the lines a build has, while it runs. It cannot bring back those that were
  not compiled: that takes another build. It takes both ends, too: a core built with the errors alone passes no other line.
- A load test that waits for lines of the extension (`--expect-log "<name>: ..."`) says `not checked` for the ones its build does not have:
  a Debug build, or `-DWXL_LOG_VERBOSE=ON`, checks them.

Documentation: wxl_docs/sdk

## Support

Sponsoring is optional.

<p align="center">
  <a href="https://github.com/sponsors/iThorgrim"><img src="assets/sponsor.svg" alt="Sponsor iThorgrim on GitHub" height="56"></a>
</p>
