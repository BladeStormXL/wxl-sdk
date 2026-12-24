// SPDX-License-Identifier: GPL-3.0-or-later
// A redirect and a provider through wxl.storage: one name of its own answered with another, one file that is on no
// disk, and both read back through wxl.files at the first frame. One numbered line for each step; a line says WRONG
// when something the services promise is not so.

#include <wxl/wxl.hpp>

#include <atomic>
#include <cstring>
#include <string_view>

using namespace wxl;

namespace
{
    constexpr const char*      kAsked = "wxl-storage\\asked.txt"; ///< answered with kMade
    constexpr const char*      kMade  = "wxl-storage\\made.txt";  ///< on no disk: its bytes are kBytes
    constexpr const char*      kNone  = "wxl-storage\\none.txt";  ///< nobody's
    constexpr std::string_view kBytes = "made by wxl-storage, 26 b.";

    /// The redirect and the provider run on any thread of a 64-bit client, two at once: they count and nothing more.
    std::atomic<uint32_t> g_redirected{ 0 }, g_provided{ 0 };

    /// A client spells a name in either case, with either slash.
    bool Same(const char* name, const char* mine)
    {
        for (;; ++name, ++mine)
        {
            char a = *name == '/' ? '\\' : *name, b = *mine;
            if (a >= 'A' && a <= 'Z') a = char(a - 'A' + 'a');
            if (a != b) return false;
            if (!a) return true;
        }
    }
}

class StorageExample : public Extension
{
    Service<Storage> storage;
    Service<Files>   files;

    unsigned m_line  = 0;
    unsigned m_wrong = 0;

    template <class... A>
    void Line(std::format_string<A...> format, A&&... args)
    {
        char       text[400];
        const auto end = std::format_to_n(text, sizeof text - 1, format, std::forward<A>(args)...);
        text[end.size < 0 ? 0 : (size_t(end.size) < sizeof text - 1 ? size_t(end.size) : sizeof text - 1)] = 0;
        Log::Info("#{} {}", ++m_line, text);
    }

    template <class... A>
    void Wrong(std::format_string<A...> format, A&&... args)
    {
        char       text[400];
        const auto end = std::format_to_n(text, sizeof text - 1, format, std::forward<A>(args)...);
        text[end.size < 0 ? 0 : (size_t(end.size) < sizeof text - 1 ? size_t(end.size) : sizeof text - 1)] = 0;
        ++m_wrong;
        Log::Info("#{} WRONG: {}", ++m_line, text);
    }

    void OnStart() override
    {
        if (!storage || !files)
        {
            Line("start: no {} service, nothing to do", storage ? "wxl.files" : "wxl.storage");
            return;
        }
        storage->AddRedirect([](const char* name, std::span<char> out) {
            if (!Same(name, kAsked) || out.size() <= std::strlen(kMade)) return false;
            ++g_redirected;
            std::memcpy(out.data(), kMade, std::strlen(kMade) + 1);
            return true;
        });
        storage->AddProvider([](const char* name, ByteSink& out) {
            if (!Same(name, kMade)) return false;
            ++g_provided;
            out.Write(kBytes.data(), kBytes.size());
            return true;
        });
        Line("start: a redirect and a provider registered");
        // The client opens its files from the "engine" stage on, on its main thread: the first frame is both.
        Once<Update>([this](auto&) { ReadBack(); });
    }

    /// Whether `name` reads as the provided bytes.
    bool Reads(const char* name, const char* how)
    {
        const auto read = files->Read(name, 4096);
        if (!read)
        {
            Wrong("{} is not read: {}", name, read.Message());
            return false;
        }
        const std::vector<uint8_t>& bytes = *read;
        if (bytes.size() != kBytes.size() || std::memcmp(bytes.data(), kBytes.data(), kBytes.size()) != 0)
        {
            Wrong("{} read: {} bytes that are not the {} provided", name, bytes.size(), kBytes.size());
            return false;
        }
        Line("{} read: {} bytes, {}", name, bytes.size(), how);
        return true;
    }

    void ReadBack()
    {
        const uint32_t provided = g_provided.load();
        if (Reads(kMade, "as provided") && g_provided.load() == provided)
            Wrong("{} was read without the provider being asked", kMade);
        const uint32_t redirected = g_redirected.load();
        if (Reads(kAsked, "the redirect led to the provided file") && g_redirected.load() == redirected)
            Wrong("{} was read without the redirect being asked", kAsked);
        const auto none = files->Read(kNone, 4096);
        if (none) Wrong("{} is read, {} bytes, and nobody provides it", kNone, none->size());
        else if (none.Code() != Error::NotFound) Wrong("{}: {}, not a file that is missing", kNone, none.Message());
        else Line("{}: no such file, as it should be", kNone);
        Line("asked so far: the redirect {} time(s), the provider {} time(s)", g_redirected.load(), g_provided.load());
    }

    void OnStop() override { Line("stop, {} line(s) marked wrong", m_wrong); }
};

Export<StorageExample> extension;
