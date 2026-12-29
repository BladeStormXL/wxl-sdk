// SPDX-License-Identifier: GPL-3.0-or-later
// A fake wxl.files: a file is the bytes a check set under its name, else the file of that name in one folder. Every
// read is a line of the fake core's log, under the tag "files". A host that keeps redirects and providers has them
// asked first (g_served). There are two tables: that of a client which lists no folder, the one PublishFiles gives, and g_wholeApi, that
// of a client which takes its files from a storage and knows them by their numbers (SetNumber).

#pragma once

#include "FakeCore.hpp"

#include "wxl/abi/Files.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

namespace fake::files
{
    inline std::map<std::string, std::vector<uint8_t>> g_set;    // by the name as the client compares it
    inline std::string                                 g_folder; // empty: none
    inline std::map<uint32_t, std::string>             g_numbers; // the files that have a number, by the name as the client compares it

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

    /// Gives the file `name` a number, for g_wholeApi. It is not there for that: Set its bytes, or have it in the folder.
    inline void SetNumber(const char* name, uint32_t number) { g_numbers[number] = Key(name); }

    /// The number that digits alone stand for, 0 for a name.
    inline uint32_t Digits(const std::string& text)
    {
        if (text.empty() || text.size() > 10 || text[0] == '0' || text.find_first_not_of("0123456789") != std::string::npos) return 0;
        const unsigned long long number = std::strtoull(text.c_str(), nullptr, 10);
        return number <= 0xFFFFFFFFu ? uint32_t(number) : 0;
    }

    /// Forgets the bytes that were set, the numbers and the folder.
    inline void Reset()
    {
        g_set.clear();
        g_numbers.clear();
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

    /// The name of the file `text` stands for, as the client compares it: "" for a number no file has.
    inline std::string Named(const std::string& text, bool numbers)
    {
        const uint32_t number = numbers ? Digits(text) : 0;
        if (!number) return Key(text.c_str());
        const auto found = g_numbers.find(number);
        return found == g_numbers.end() ? std::string() : found->second;
    }

    /// `numbers`: digits are the file of that number. `archived`: the bytes that were set alone, as if they were the archives.
    inline int ReadWith(const char* name, uint32_t maxSize, const WXL_ByteSink* sink, bool numbers, bool archived)
    {
        if (!name || !*name || !sink || !sink->Write) return WXL_E_INVALID_ARGUMENT;
        std::string          asked = name;
        std::vector<uint8_t> read;
        const bool           served = g_served && g_served(asked, read); // never found by who asks for the archives alone
        const std::string    key    = Named(asked, numbers);
        const auto           set    = served ? g_set.end() : g_set.find(key);
        const int            status = set != g_set.end() || (served && !archived) ? WXL_OK
                                      : archived || key.empty()                      ? WXL_E_NOT_FOUND
                                                                                     : FromFolder(key, read);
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

    inline int __cdecl Read(const char* name, uint32_t maxSize, const WXL_ByteSink* sink) { return ReadWith(name, maxSize, sink, false, false); }

    /// The names right inside a folder, of the bytes that were set.
    inline int __cdecl List(const char* folder, WXL_FileListFn fn, void* user)
    {
        const std::string key = Key(folder);
        if (!folder || !fn || key.find("..") != std::string::npos || key.find(':') != std::string::npos || key[0] == '\\')
            return WXL_E_INVALID_ARGUMENT;
        const std::string          in = key.empty() ? key : key + "\\";
        std::map<std::string, int> names;
        for (const auto& [name, bytes] : g_set)
        {
            if (name.compare(0, in.size(), in) != 0) continue;
            const size_t end = name.find('\\', in.size());
            names[name.substr(in.size(), end == std::string::npos ? end : end - in.size())] = end != std::string::npos;
        }
        for (const auto& [name, isFolder] : names) fn(user, name.c_str(), isFolder);
        return WXL_OK;
    }

    /// The number of a file that is there, asked as Read asks.
    inline uint32_t __cdecl Number(const char* name)
    {
        std::string          asked = name ? name : "";
        std::vector<uint8_t> read;
        if (asked.empty() || (g_served && g_served(asked, read))) return 0;
        const std::string key = Named(asked, true);
        if (key.empty() || (!g_set.contains(key) && FromFolder(key, read) == WXL_E_NOT_FOUND)) return 0;
        if (const uint32_t digits = Digits(asked)) return digits;
        for (const auto& [number, known] : g_numbers)
            if (known == key) return number;
        return 0;
    }

    /// As on a client that lists no folder: it ends before List. Digits are a name as any other.
    inline const WXL_FilesApi g_filesApi = { offsetof(WXL_FilesApi, List), WXL_FILES_API_VERSION, &Read, nullptr, nullptr, nullptr };

    /// As on a client that knows files by their numbers.
    inline const WXL_FilesApi g_wholeApi = {
        sizeof(WXL_FilesApi), WXL_FILES_API_VERSION,
        [](const char* name, uint32_t maxSize, const WXL_ByteSink* sink) { return ReadWith(name, maxSize, sink, true, false); },
        &List,
        [](const char* name, uint32_t maxSize, const WXL_ByteSink* sink) { return ReadWith(name, maxSize, sink, true, true); },
        &Number,
    };

    inline void PublishFiles()
    {
        fake::Publish(WXL_FILES_API_NAME, WXL_FILES_API_VERSION, const_cast<WXL_FilesApi*>(&g_filesApi));
    }
}
