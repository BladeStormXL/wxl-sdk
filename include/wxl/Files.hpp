// SPDX-License-Identifier: GPL-3.0-or-later
// Files: the core's file reading service in C++, a whole file as the client itself would open it.

#pragma once

#include "wxl/CoreServices.hpp"
#include "wxl/Result.hpp"
#include "wxl/abi/ByteSink.h"

#include <cstdint>
#include <vector>

namespace wxl
{
    /// The core's file reads (the "wxl.files" service): `Service<Files> files;`. Main thread only: from another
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
        Result<std::vector<uint8_t>> Read(const char* name, uint32_t maxSize) const
        {
            std::vector<uint8_t> bytes;
            const WXL_ByteSink   sink{ &bytes, [](void* ctx, const void* data, unsigned int size) {
                                         auto&      out  = *static_cast<std::vector<uint8_t>*>(ctx);
                                         const auto from = static_cast<const uint8_t*>(data);
                                         if (data && size) out.insert(out.end(), from, from + size);
                                     } };
            const int status = m_api->Read(name, maxSize, &sink);
            if (status != WXL_OK) return static_cast<Error>(status);
            return bytes;
        }

    private:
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
