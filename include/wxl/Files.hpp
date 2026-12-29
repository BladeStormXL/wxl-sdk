// SPDX-License-Identifier: GPL-3.0-or-later
// Files: the core's file reading service in C++, a whole file as the client itself would open it.

#pragma once

#include "wxl/CoreServices.hpp"
#include "wxl/Result.hpp"
#include "wxl/abi/ByteSink.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace wxl
{
    /// The core's file reads (the "wxl.files" service): `Service<Files> files;`. Main thread only, but for Number: from another
    /// thread a read answers Error::Denied. The client can open its files from the "engine" stage on.
    class Files
    {
    public:
        Files() = default;
        explicit Files(const WXL_FilesApi* api) : m_api(api) {}

        /// Reads the whole file `name` ("DBFilesClient\\Map.dbc"): the copy the client would open, patch archives
        /// and what extensions serve included. `maxSize`: the largest size taken, in bytes. An empty file is no
        /// bytes. Error::NotFound: no such file, or the client cannot open files yet; Error::Denied: larger than
        /// `maxSize`; Error::Mismatch: its size is unknown or it was not read whole; Error::InvalidArgument: no name.
        Result<std::vector<uint8_t>> Read(const char* name, uint32_t maxSize) const { return ReadWith(m_api->Read, name, maxSize); }

        /// Whether this core and this client have List and ReadArchived.
        bool CanList() const
        {
            return m_api && m_api->structSize >= offsetof(WXL_FilesApi, ReadArchived) + sizeof m_api->ReadArchived;
        }

        /// Read, of the archives and the patch folders alone, never of a loose file. Error::Unsupported: see CanList.
        Result<std::vector<uint8_t>> ReadArchived(const char* name, uint32_t maxSize) const
        {
            if (!CanList()) return Error::Unsupported;
            return ReadWith(m_api->ReadArchived, name, maxSize);
        }

        /// Whether this core and this client know files by their numbers: Number answers, and digits alone, "12345", are the file of
        /// that number everywhere a path is taken (wxl/abi/Files.h).
        bool KnowsNumbers() const { return m_api && m_api->structSize >= offsetof(WXL_FilesApi, Number) + sizeof m_api->Number; }

        /// The number of the file the client would open for this name: `if (const auto number = files->Number("Creature\\Bear\\Bear.m2"))`.
        /// Error::NotFound: no such file, or none whose number is known, as one from the archives themselves (wxl/abi/Files.h).
        /// Error::Unsupported: see KnowsNumbers. From any thread, once the main thread has found the service.
        Result<uint32_t> Number(const char* name) const
        {
            if (!KnowsNumbers()) return Error::Unsupported;
            const uint32_t number = m_api->Number(name);
            if (!number) return Error::NotFound;
            return number;
        }

        /// One name of a folder, without a path.
        struct Entry
        {
            std::string name;
            bool        folder = false;
        };

        /// The names right inside a folder ("Interface\\AddOns") in the archives and the patch folders, none for a folder that is
        /// nowhere. The client reads the list of every archive at each call: keep the answer. Error::InvalidArgument: a folder the
        /// client does not take (wxl/abi/Files.h); Error::NotFound: the client cannot open files yet; Error::Unsupported: see CanList.
        Result<std::vector<Entry>> List(const char* folder) const
        {
            if (!CanList()) return Error::Unsupported;
            std::vector<Entry> names;
            const int          status = m_api->List(folder, [](void* user, const char* name, int isFolder) {
                static_cast<std::vector<Entry>*>(user)->push_back(Entry{ name, isFolder != 0 });
            }, &names);
            if (status != WXL_OK) return static_cast<Error>(status);
            return names;
        }

    private:
        Result<std::vector<uint8_t>> ReadWith(decltype(WXL_FilesApi::Read) read, const char* name, uint32_t maxSize) const
        {
            std::vector<uint8_t> bytes;
            const WXL_ByteSink   sink{ &bytes, [](void* ctx, const void* data, unsigned int size) {
                                         auto&      out  = *static_cast<std::vector<uint8_t>*>(ctx);
                                         const auto from = static_cast<const uint8_t*>(data);
                                         if (data && size) out.insert(out.end(), from, from + size);
                                     } };
            const int status = read(name, maxSize, &sink);
            if (status != WXL_OK) return static_cast<Error>(status);
            return bytes;
        }

        const WXL_FilesApi* m_api = nullptr;
    };

    template <>
    struct ServiceTraits<Files>
    {
        using Table                           = WXL_FilesApi;
        static constexpr const char* kName    = ServiceTraits<WXL_FilesApi>::kName;
        static constexpr uint32_t    kVersion = ServiceTraits<WXL_FilesApi>::kVersion;
    };
}
