#include "app/connected_save.hpp"
#include "core/sha256.hpp"

#include <fstream>
#include <iostream>

namespace {
using namespace waffle;
using namespace waffle::connected;

SavedRun readBrowser(const std::filesystem::path& path)
{
    std::ifstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("Could not read the browser fixture");
    const std::string bytes(std::istreambuf_iterator<char>{file}, {});
    const auto data = core::json::parse(bytes);
#if defined(WAFFLE_TEST_PORTABLE_IMPORT)
    const auto location = path.u8string();
    auto run = readPortableSave({reinterpret_cast<const char*>(location.data()), location.size()});
    if (const auto* state = data.find("state")) {
        const auto snapshot = readBrowserSave(*state);
        if (sim::state_digest(run.live) != sim::state_digest(snapshot.live))
            throw std::runtime_error("Imported replay differs from the browser's exported live state");
    }
    return run;
#else
    return readBrowserSave(data);
#endif
}

void report(const SavedRun& run, double continueTo)
{
    const auto digest = sim::state_digest(run.live);
    const auto id = run.live.indexes.currentVassal;
    const auto pending = id && run.live.tables.at(id).value.lifeMap.pendingResolution.has_value();
    auto next = run.live;
    sim::ReplayCursor cursor(run.journal, next.hot.tSec, true);
    if (!cursor.advance_to(next, continueTo) || next.hot.tSec != continueTo)
        throw std::runtime_error("Could not continue from the saved frontier");
    const auto survivor = next.indexes.currentVassal;
    if (survivor && next.tables.at(survivor).value.lifeMap.pendingResolution)
        throw std::runtime_error("Continued run did not resolve the pending decision");
    std::cout << "second=" << run.live.hot.tSec << " actions=" << run.journal.entries().size()
              << " pending=" << pending << " state=" << digest
              << " journal=" << core::sha256_text(core::json::stringify(run.journal.to_json()))
              << " at " << continueTo << '=' << sim::state_digest(next) << '\n';
}
}

int main(int argc, char** argv)
{
    try {
        if (argc != 5) throw std::invalid_argument("Usage: probe write|read SAVE_DIR BROWSER_FIXTURE CONTINUE_TO");
        const SaveSlots slots(std::filesystem::u8path(argv[2]));
        const auto until = std::stod(argv[4]);
        const std::string_view command(argv[1]);
        if (command == "write") {
            const auto run = readBrowser(std::filesystem::u8path(argv[3]));
            slots.write(Slot::first, run.base, run.journal, run.live);
            report(run, until);
        } else if (command == "read") {
            report(readNativeSave(slots.path(Slot::first)), until);
        } else {
            throw std::invalid_argument("Use write or read");
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
