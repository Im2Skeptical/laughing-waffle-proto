#pragma once

#include "connected_art.hpp"

#include <SDL3/SDL_stdinc.h>
#include <filesystem>
#include <future>
#include <set>

namespace waffle::connected {

class View;
struct MapArtwork;

class DevelopmentUi {
public:
    DevelopmentUi(View& view, std::string markup, std::string atlasCss);
    ~DevelopmentUi();
    void poll();
    void beginFrame();
    void layout();
    void searched() { ++searches_; }
    void beginRender();
    void endRender();
    void presented(Uint64 start);

    bool reloadRequested{}, overlay{};

private:
    friend class View;
    struct Layout;
    void useDirectory(const std::filesystem::path& directory);
    void reloadLayout(const std::string& css);
    void reloadText();
    void report(std::string message, bool error = false);
    bool changed(const std::filesystem::path& path, bool newIsChange = false);

    View& view_;
    std::unique_ptr<Layout> layout_;
    std::string markup_, atlasCss_;
    std::filesystem::path directory_;
    std::map<std::filesystem::path, std::filesystem::file_time_type> times_;
    struct ReloadedArt {
        Artwork ui;
        std::shared_ptr<const MapArtwork> map;
    };
    std::future<ReloadedArt> artJob_;
    std::set<std::string> textures_;
    bool atlasDirty_{}, watched_{};
    Uint64 nextPoll_{}, frameStart_{}, renderStart_{}, messageUntil_{};
    Uint64 updateNs_{}, layoutNs_{}, renderNs_{}, presentNs_{};
    unsigned searches_{}, layouts_{};
    std::string message_, runContentMessage_;
    std::uint64_t contentRun_{};
    bool messageError_{};
};

}
