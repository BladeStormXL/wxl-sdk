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
