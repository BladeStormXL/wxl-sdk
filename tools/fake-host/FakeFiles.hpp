// SPDX-License-Identifier: GPL-3.0-or-later
// A fake wxl.files: a file is the bytes a check set under its name, else the file of that name in one folder. Every
// read is a line of the fake core's log, under the tag "files". A host that keeps redirects and providers has them
// asked first (g_served).

#pragma once

#include "FakeCore.hpp"

#include "wxl/abi/Files.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

namespace fake::files
{
    inline std::map<std::string, std::vector<uint8_t>> g_set;    // by the name as the client compares it
    inline std::string                                 g_folder; // empty: none

    /// Asked before the bytes that were set and the folder: it may put another name in `name`, and answers true once
    /// `bytes` holds the file. Null: none.
    inline bool (*g_served)(std::string& name, std::vector<uint8_t>& bytes) = nullptr;

    /// A name as the client compares it: lowercase, with backslashes.
    inline std::string Key(const char* name)
    {
        std::string key = name ? name : "";
        for (char& c : key)
        {
            if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
            if (c == '/') c = '\\';
        }
        return key;
    }

    /// Gives the file `name` these bytes, whatever the folder holds.
    inline void Set(const char* name, std::vector<uint8_t> bytes) { g_set[Key(name)] = std::move(bytes); }
    inline void Set(const char* name, const std::string& bytes)
    {
        Set(name, std::vector<uint8_t>(bytes.begin(), bytes.end()));
    }

    /// Forgets the bytes that were set, and the folder.
    inline void Reset()
    {
        g_set.clear();
        g_folder.clear();
    }

    /// The file of the folder: WXL_OK, WXL_E_NOT_FOUND, or WXL_E_MISMATCH when it was not read whole. A name that
    /// would leave the folder is not found.
    inline int FromFolder(const std::string& key, std::vector<uint8_t>& bytes)
    {
        if (g_folder.empty() || key.find("..") != std::string::npos || key.find(':') != std::string::npos || key[0] == '\\')
            return WXL_E_NOT_FOUND;
        std::string path = g_folder + "/" + key;
        for (char& c : path)
            if (c == '\\') c = '/';
        std::FILE* file = std::fopen(path.c_str(), "rb");
        if (!file) return WXL_E_NOT_FOUND;
        int  status = WXL_E_MISMATCH;
        long size   = -1;
        if (std::fseek(file, 0, SEEK_END) == 0 && (size = std::ftell(file)) >= 0 && std::fseek(file, 0, SEEK_SET) == 0)
        {
            bytes.resize(size_t(size));
            if (!size || std::fread(bytes.data(), 1, bytes.size(), file) == bytes.size()) status = WXL_OK;
        }
        std::fclose(file);
        return status;
    }

    inline int __cdecl Read(const char* name, uint32_t maxSize, const WXL_ByteSink* sink)
    {
        if (!name || !*name || !sink || !sink->Write) return WXL_E_INVALID_ARGUMENT;
        std::string          asked = name;
        std::vector<uint8_t> read;
        const bool           served = g_served && g_served(asked, read);
        const std::string    key    = Key(asked.c_str());
        const auto           set    = served ? g_set.end() : g_set.find(key);
        const int            status = served || set != g_set.end() ? WXL_OK : FromFolder(key, read);
        if (status != WXL_OK)
        {
            fake::Log(WXL_LOG_INFO, "files", "%s: %s", name, status == WXL_E_NOT_FOUND ? "no such file" : "not read whole");
            return status;
        }
        const std::vector<uint8_t>& bytes = set != g_set.end() ? set->second : read;
        if (bytes.size() > maxSize)
        {
            fake::Log(WXL_LOG_INFO, "files", "%s: %u bytes, more than the %u taken", name, unsigned(bytes.size()), maxSize);
            return WXL_E_DENIED;
        }
        if (!bytes.empty()) sink->Write(sink->ctx, bytes.data(), unsigned(bytes.size()));
        fake::Log(WXL_LOG_INFO, "files", "%s: %u bytes read", name, unsigned(bytes.size()));
        return WXL_OK;
    }

    /// As on a client that lists no folder: it ends before List.
    inline const WXL_FilesApi g_filesApi = { offsetof(WXL_FilesApi, List), WXL_FILES_API_VERSION, &Read, nullptr, nullptr };

    inline void PublishFiles()
    {
        fake::Publish(WXL_FILES_API_NAME, WXL_FILES_API_VERSION, const_cast<WXL_FilesApi*>(&g_filesApi));
    }
}
