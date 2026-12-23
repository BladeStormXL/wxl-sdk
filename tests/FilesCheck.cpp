// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-files-check.exe: wxl::Files over the fake file service, from bytes a case sets and from a folder.

#include "FakeCore.hpp"
#include "FakeFiles.hpp"

#include "wxl/Files.hpp"

#include <windows.h>

#include <cstdio>
#include <string>
#include <vector>

using namespace wxl;

namespace
{
    int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failures; } } while (0)

    Error Code(const Result<std::vector<uint8_t>>& result) { return result ? Error{} : result.Code(); }

    std::string Text(const Result<std::vector<uint8_t>>& result)
    {
        return result ? std::string(result->begin(), result->end()) : std::string("(none)");
    }

    void Put(const std::string& path, const std::string& bytes)
    {
        std::FILE* file = std::fopen(path.c_str(), "wb");
        CHECK(file != nullptr);
        if (!file) return;
        if (!bytes.empty()) CHECK(std::fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size());
        std::fclose(file);
    }

    // A service that writes half a file, then says it was not read whole.
    int __cdecl ReadHalf(const char*, uint32_t, const WXL_ByteSink* sink)
    {
        sink->Write(sink->ctx, "half", 4);
        return WXL_E_MISMATCH;
    }

    uint32_t g_writes = 0;
    void __cdecl CountWrite(void*, const void*, unsigned int) { ++g_writes; }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    static const WXL_Api api = fake::MakeApi();
    CHECK(Bind(&api, "check", "1.0.0"));

    // The service is absent until the core publishes it.
    Service<Files> files;
    CHECK(!files);
    fake::files::PublishFiles();
    CHECK(files);
    if (!files) return 1;

    // The bytes a case set, under the name as the client compares it; a zero byte is one of them.
    const std::string map("WDBC\0\0\0\1rest", 12);
    fake::files::Set("DBFilesClient\\Map.dbc", map);
    fake::files::Set("Interface\\Empty.txt", std::string());
    CHECK(Text(files->Read("DBFilesClient\\Map.dbc", 1 << 20)) == map);
    CHECK(Text(files->Read("dbfilesclient/MAP.DBC", 1 << 20)) == map);
    CHECK(fake::Logged("files: DBFilesClient\\Map.dbc: 12 bytes read"));

    // The largest size taken: exactly that size is read, one byte more is refused.
    CHECK(Text(files->Read("DBFilesClient\\Map.dbc", 12)) == map);
    CHECK(Code(files->Read("DBFilesClient\\Map.dbc", 11)) == Error::Denied);
    CHECK(Code(files->Read("DBFilesClient\\Map.dbc", 0)) == Error::Denied);
    CHECK(fake::Logged("files: DBFilesClient\\Map.dbc: 12 bytes, more than the 11 taken"));

    // An empty file is read, as no bytes and without a write.
    {
        const auto empty = files->Read("Interface\\Empty.txt", 0);
        CHECK(empty && empty->empty());
        const WXL_ByteSink sink{ nullptr, &CountWrite };
        CHECK(fake::files::g_filesApi.Read("Interface\\Empty.txt", 16, &sink) == WXL_OK && g_writes == 0);
        CHECK(fake::files::g_filesApi.Read("DBFilesClient\\Map.dbc", 16, &sink) == WXL_OK && g_writes == 1);
        CHECK(fake::files::g_filesApi.Read("DBFilesClient\\Map.dbc", 4, &sink) == WXL_E_DENIED && g_writes == 1);
    }

    // No such file, no name, no sink.
    CHECK(Code(files->Read("DBFilesClient\\None.dbc", 1 << 20)) == Error::NotFound);
    CHECK(fake::Logged("files: DBFilesClient\\None.dbc: no such file"));
    CHECK(Code(files->Read(nullptr, 1 << 20)) == Error::InvalidArgument);
    CHECK(Code(files->Read("", 1 << 20)) == Error::InvalidArgument);
    CHECK(fake::files::g_filesApi.Read("DBFilesClient\\Map.dbc", 16, nullptr) == WXL_E_INVALID_ARGUMENT);

    // A file of the folder, when no bytes were set under its name; a name that would leave the folder is not found.
    {
        char temp[MAX_PATH];
        CHECK(GetTempPathA(sizeof temp, temp) != 0);
        const std::string folder = std::string(temp) + "wxl-files-check-" + std::to_string(GetCurrentProcessId());
        const std::string sub    = folder + "\\interface";
        CHECK(CreateDirectoryA(folder.c_str(), nullptr) && CreateDirectoryA(sub.c_str(), nullptr));
        Put(sub + "\\list.txt", std::string("one\r\ntwo\0three", 14));
        Put(sub + "\\empty.txt", "");
        Put(folder + "\\map.dbc", "the folder's");
        fake::files::g_folder = folder;
        CHECK(Text(files->Read("Interface\\List.txt", 64)) == std::string("one\r\ntwo\0three", 14));
        CHECK(Text(files->Read("interface/list.txt", 14)) == std::string("one\r\ntwo\0three", 14));
        CHECK(Code(files->Read("Interface\\List.txt", 13)) == Error::Denied);
        const auto empty = files->Read("Interface\\Empty.txt", 0);
        CHECK(empty && empty->empty());
        CHECK(Code(files->Read("Interface\\Missing.txt", 64)) == Error::NotFound);
        CHECK(Code(files->Read("Interface\\..\\map.dbc", 64)) == Error::NotFound);
        CHECK(Code(files->Read("\\map.dbc", 64)) == Error::NotFound);
        CHECK(Text(files->Read("map.dbc", 64)) == "the folder's");
        fake::files::Set("map.dbc", std::string("set"));
        CHECK(Text(files->Read("Map.dbc", 64)) == "set");
        fake::files::Reset();
        CHECK(Code(files->Read("map.dbc", 64)) == Error::NotFound);
        CHECK(Code(files->Read("DBFilesClient\\Map.dbc", 64)) == Error::NotFound);
        DeleteFileA((sub + "\\list.txt").c_str());
        DeleteFileA((sub + "\\empty.txt").c_str());
        DeleteFileA((folder + "\\map.dbc").c_str());
        CHECK(RemoveDirectoryA(sub.c_str()) && RemoveDirectoryA(folder.c_str()));
    }

    // A read that did not answer WXL_OK gives its error, never the bytes written before it.
    {
        static const WXL_FilesApi half = { sizeof(WXL_FilesApi), WXL_FILES_API_VERSION, &ReadHalf };
        const Files               wrapped(&half);
        const auto                read = wrapped.Read("any", 64);
        CHECK(!read && read.Code() == Error::Mismatch);
    }
    CHECK(fake::g_refused.empty());

    std::printf("%d failure(s)\n", g_failures);
    ExitProcess(g_failures ? 1 : 0); // the SDK's statics still reach the fake core at exit
}
