// SPDX-License-Identifier: GPL-3.0-or-later
// wxl-files-check.exe: wxl::Files over the fake file service, from bytes a case sets and from a folder.

#include "FakeCore.hpp"
#include "FakeFiles.hpp"

#include "wxl/Files.hpp"

#include <windows.h>

#include <cstddef>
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
    // A folder, and a file of the archives alone: a table that stops before them, as on a client without them, is not read past its end.
    {
        CHECK(!files->CanList() && files->List("Interface").Code() == Error::Unsupported);
        CHECK(Code(files->ReadArchived("any", 64)) == Error::Unsupported);
        CHECK(!files->KnowsNumbers() && files->Number("any").Code() == Error::Unsupported);
        static WXL_FilesApi table = fake::files::g_filesApi;
        table.List                = [](const char* folder, WXL_FileListFn fn, void* user) -> int {
            if (!folder || std::string(folder) == "..") return WXL_E_INVALID_ARGUMENT;
            if (std::string(folder) != "Interface\\AddOns") return WXL_OK;
            fn(user, "One", 1);
            fn(user, "two.txt", 0);
            return WXL_OK;
        };
        table.ReadArchived = [](const char* name, uint32_t maxSize, const WXL_ByteSink* sink) -> int {
            if (maxSize < 8) return WXL_E_DENIED;
            sink->Write(sink->ctx, name, 3);
            return WXL_OK;
        };
        table.structSize = offsetof(WXL_FilesApi, ReadArchived); // half of the two is none of them
        const Files whole(&table);
        CHECK(!whole.CanList() && !whole.List("Interface\\AddOns") && !whole.ReadArchived("any", 64));
        table.structSize = offsetof(WXL_FilesApi, Number); // a client from before the numbers has the two all the same
        CHECK(!whole.KnowsNumbers() && whole.Number("any").Code() == Error::Unsupported);
        const auto names = whole.List("Interface\\AddOns");
        CHECK(whole.CanList() && names && names->size() == 2 && (*names)[0].name == "One" && (*names)[0].folder && (*names)[1].name == "two.txt" &&
              !(*names)[1].folder);
        CHECK(whole.List("nowhere") && whole.List("nowhere")->empty() && whole.List("..").Code() == Error::InvalidArgument);
        CHECK(Text(whole.ReadArchived("any", 64)) == "any" && Code(whole.ReadArchived("any", 7)) == Error::Denied);
    }
    // The files by their numbers.
    {
        using namespace fake::files;
        const Files whole(&g_wholeApi);
        Set("Interface\\Icons\\One.blp", std::string("one"));
        Set("7", std::string("seven"));
        Set("007", std::string("agent"));
        SetNumber("Interface\\Icons\\One.blp", 4294967295u);
        SetNumber("Interface\\Icons\\Gone.blp", 12);
        CHECK(whole.KnowsNumbers() && whole.CanList());
        const auto one = whole.Number("interface/icons/ONE.blp");
        CHECK(one && *one == 4294967295u && whole.Number("4294967295") && *whole.Number("4294967295") == 4294967295u);
        CHECK(Text(whole.Read("4294967295", 8)) == "one" && Text(whole.ReadArchived("4294967295", 8)) == "one");
        // No such file, a number whose file is not there, a file without one, digits that are a name, nothing.
        for (const char* none : { "Interface\\Icons\\None.blp", "Interface\\Icons\\Gone.blp", "12", "13", "007", "0", "4294967296", "" })
            CHECK(whole.Number(none).Code() == Error::NotFound);
        CHECK(whole.Number(nullptr).Code() == Error::NotFound && Code(whole.Read("12", 8)) == Error::NotFound);
        CHECK(Text(whole.Read("007", 8)) == "agent" && Code(whole.Read("7", 8)) == Error::NotFound);
        // For a client that does not know them, digits are a name.
        CHECK(Text(files->Read("7", 8)) == "seven" && Code(files->Read("4294967295", 8)) == Error::NotFound);
        const auto icons = whole.List("Interface\\Icons");
        CHECK(icons && icons->size() == 1 && (*icons)[0].name == "one.blp" && !(*icons)[0].folder);
        // A redirect is followed, a file that is served has no number.
        g_served = [](std::string& name, std::vector<uint8_t>&) {
            if (name == "other.blp") name = "4294967295";
            return name == "served.blp";
        };
        CHECK(whole.Number("other.blp") && *whole.Number("other.blp") == 4294967295u && !whole.Number("served.blp"));
        g_served = nullptr;
        Reset();
        CHECK(!whole.Number("4294967295"));
    }
    CHECK(fake::g_refused.empty());

    std::printf("%d failure(s)\n", g_failures);
    ExitProcess(g_failures ? 1 : 0); // the SDK's statics still reach the fake core at exit
}
