#include <SDL3/SDL_stdinc.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace waffle::connected {
namespace {

struct ZipEntry {
    std::string name;
    std::uint32_t offset{}, size{}, crc{};
};

void little(std::ostream& out, std::uint32_t value, unsigned bytes)
{
    for (unsigned i = 0; i < bytes; ++i, value >>= 8) out.put(static_cast<char>(value & 255));
}

// Standard ZIP store entries. A data descriptor lets us copy and checksum
// each file in a single pass without holding the dump in memory.
void commonFields(std::ostream& out)
{
    little(out, 20, 2); // ZIP 2.0 needed for the data descriptor.
    little(out, 8, 2);  // CRC and sizes follow the data.
    little(out, 0, 2);  // Stored.
    little(out, 0x00210000, 4); // 1980-01-01, 00:00 UTC.
}

void sizes(std::ostream& out, const ZipEntry& entry)
{
    little(out, entry.crc, 4);
    little(out, entry.size, 4);
    little(out, entry.size, 4);
}

std::uint32_t offset(std::ostream& out)
{
    const auto position = out.tellp();
    if (position < 0 || position > UINT32_MAX) throw std::runtime_error("Diagnostics ZIP exceeds format limit");
    return static_cast<std::uint32_t>(position);
}

}

void writeDiagnosticsZip(const std::filesystem::path& output, const std::vector<std::filesystem::path>& files,
    std::string_view preferencesJson)
{
    std::ofstream out;
    out.exceptions(std::ios::badbit | std::ios::failbit);
    out.open(output, std::ios::binary | std::ios::trunc);
    std::vector<ZipEntry> directory;
    std::array<char, 64 * 1024> buffer;
    const auto writeEntry = [&](std::string name, std::istream& in) {
        ZipEntry entry{std::move(name), offset(out)};
        little(out, 0x04034b50, 4);
        commonFields(out);
        sizes(out, entry);
        little(out, static_cast<std::uint32_t>(entry.name.size()), 2);
        little(out, 0, 2);
        out << entry.name;
        while (in.read(buffer.data(), buffer.size()) || in.gcount()) {
            const auto count = static_cast<std::uint32_t>(in.gcount());
            if (entry.size > 128 * 1024 * 1024 - count)
                throw std::runtime_error("A file exceeds the diagnostics ZIP entry limit");
            entry.size += count;
            entry.crc = SDL_crc32(entry.crc, buffer.data(), count);
            out.write(buffer.data(), count);
        }
        if (in.bad()) throw std::runtime_error("Could not read a complete diagnostics file");
        little(out, 0x08074b50, 4);
        sizes(out, entry);
        directory.push_back(std::move(entry));
    };
    for (const auto& path : files) {
        std::ifstream in(path, std::ios::binary);
        if (!in) throw std::runtime_error("Could not read a file for the diagnostics ZIP");
        writeEntry(path.filename().string(), in);
    }
    std::istringstream preferences{std::string(preferencesJson)};
    writeEntry("preferences.json", preferences);
    const auto start = offset(out);
    for (const auto& entry : directory) {
        little(out, 0x02014b50, 4);
        little(out, 20, 2);
        commonFields(out);
        sizes(out, entry);
        little(out, static_cast<std::uint32_t>(entry.name.size()), 2);
        little(out, 0, 4); // Extra field and comment lengths.
        little(out, 0, 4); // Starting disk and internal attributes.
        little(out, 0, 4); // External attributes.
        little(out, entry.offset, 4);
        out << entry.name;
    }
    const auto size = offset(out) - start;
    little(out, 0x06054b50, 4);
    little(out, 0, 4); // Single disk.
    little(out, static_cast<std::uint32_t>(directory.size()), 2);
    little(out, static_cast<std::uint32_t>(directory.size()), 2);
    little(out, size, 4);
    little(out, start, 4);
    little(out, 0, 2);
    out.close();
}

}
