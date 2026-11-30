#include "connected_dev.hpp"
#include "connected_layout.hpp"
#include "connected_smoke.hpp"
#include "connected_view.hpp"
#include "sdl_asset_file.hpp"
#include "sdl_rml_renderer.hpp"

#include <RmlUi/Core/ElementText.h>
#include <RmlUi/Core/Factory.h>
#include <RmlUi/Core/Property.h>
#include <RmlUi/Core/StyleSheetContainer.h>

#include <algorithm>
#include <fstream>
#include <iterator>
#include <sstream>
#include <unordered_set>
#include <utility>

namespace waffle::connected {
namespace {

namespace fs = std::filesystem;
std::string utf8(const fs::path& path)
{
    const auto text = path.generic_u8string();
    return {text.begin(), text.end()};
}

void require(bool result, const char* message)
{
    if (!result) throw std::runtime_error(message);
}

std::set<std::string> classes(const Rml::Element& node)
{
    std::istringstream words(node.GetClassNames());
    return {std::istream_iterator<std::string>(words), std::istream_iterator<std::string>()};
}

std::string key(const Rml::Element& node)
{
    if (!node.GetId().empty()) return '#' + node.GetId();
    return node.GetTagName() + ':' + node.GetAttribute<Rml::String>("data-op", "") + ':' +
        node.GetAttribute<Rml::String>("data-id", "");
}

struct Scrolls {
    struct Position { Rml::ObserverPtr<Rml::Element> node; float left, top; };
    std::vector<Position> positions;
    void read(Rml::Element& node)
    {
        if (node.GetScrollLeft() || node.GetScrollTop())
            positions.push_back({node.GetObserverPtr(), node.GetScrollLeft(), node.GetScrollTop()});
        for (int i = 0; i < node.GetNumChildren(); ++i) read(*node.GetChild(i));
    }
    void restore() const
    {
        for (const auto& saved : positions) if (auto* node = saved.node.get()) {
            node->SetScrollLeft(saved.left);
            node->SetScrollTop(saved.top);
        }
    }
};

// The authored tree can be parsed without attaching the game's data model.
// The live document keeps its event listeners, mounted panels and bindings.
struct StagedDocument {
    Rml::ElementDocument* node;
    StagedDocument(Rml::Context& context, std::string markup)
    {
        constexpr std::string_view model = "data-model=\"connected\"";
        const auto at = markup.find(model);
        require(at != std::string::npos, "Keep the connected model on the RML body");
        markup.erase(at, model.size());
        Rml::Factory::ClearStyleSheetCache();
        node = context.LoadDocumentFromMemory(markup, "connected.rml");
        require(node != nullptr, "Could not parse the edited RML");
    }
    ~StagedDocument() { node->Close(); }
};

}

struct DevelopmentUi::Layout {
    struct Node {
        Rml::ObserverPtr<Rml::Element> live;
        Rml::Element* source{};
        const Node* prior{};
        std::vector<Node> children;
    };
    Node root;
    std::map<std::string, std::string, std::less<>> hooks;

    static Node capture(Rml::Element& source, Rml::Element* live = nullptr)
    {
        Node node{live ? live->GetObserverPtr() : Rml::ObserverPtr<Rml::Element>{}, &source};
        for (int i = 0; i < source.GetNumChildren(); ++i) {
            auto* child = source.GetChild(i);
            auto* matching = live ? live->GetChild(i) : nullptr;
            node.children.push_back(capture(*child, matching && key(*child) == key(*matching) ? matching : nullptr));
        }
        return node;
    }

    using Ids = std::map<std::string, const Node*, std::less<>>;
    static void index(Ids& ids, const Node& node)
    {
        const auto& id = node.source->GetId();
        if (!id.empty() && !ids.emplace(id, &node).second)
            throw std::runtime_error("Duplicate RML id: " + id);
        for (const auto& child : node.children) index(ids, child);
    }

    void initialize(Rml::Element& source, Rml::Element& live)
    {
        root = capture(source, &live);
        Ids ids;
        index(ids, root);
        for (const auto& [id, node] : ids) hooks.emplace(id, node->source->GetTagName());
    }

    static void match(Node& node, const Ids& ids, std::unordered_set<const Node*>& used)
    {
        for (auto& child : node.children) {
            const auto& id = child.source->GetId();
            if (!id.empty()) {
                if (const auto found = ids.find(id); found != ids.end() &&
                    found->second->source->GetTagName() == child.source->GetTagName()) child.prior = found->second;
            } else if (node.prior) {
                const auto identity = key(*child.source);
                const auto found = std::ranges::find_if(node.prior->children, [&](const Node& old) {
                    return !used.contains(&old) && key(*old.source) == identity;
                });
                if (found != node.prior->children.end()) child.prior = &*found;
            }
            if (child.prior) used.insert(child.prior);
            match(child, ids, used);
        }
    }

    static void updateNode(Rml::Element& live, Rml::Element& before, Rml::Element& after)
    {
        if (const auto* text = rmlui_dynamic_cast<const Rml::ElementText*>(&after)) {
            const auto* old = rmlui_static_cast<const Rml::ElementText*>(&before);
            if (old->GetText() != text->GetText()) static_cast<Rml::ElementText&>(live).SetText(text->GetText());
            return;
        }
        const auto oldClasses = classes(before), newClasses = classes(after);
        for (const auto& name : oldClasses) if (!newClasses.contains(name)) live.SetClass(name, false);
        for (const auto& name : newClasses) if (!oldClasses.contains(name)) live.SetClass(name, true);
        for (const auto& [name, value] : before.GetAttributes())
            if (name != "class" && name != "style" && !after.HasAttribute(name)) live.RemoveAttribute(name);
        for (const auto& [name, value] : after.GetAttributes()) {
            const auto* old = before.GetAttribute(name);
            if (name != "class" && name != "style" && (!old || *old != value)) live.SetAttribute(name, value);
        }
        // Runtime inline properties, such as dialog visibility, belong to the view.
        for (const auto& [id, property] : before.GetLocalStyleProperties()) {
            const auto* current = live.GetLocalProperty(id);
            if (!after.GetLocalProperty(id) && current && current->ToString() == property.ToString())
                live.RemoveProperty(id);
        }
        for (const auto& [id, property] : after.GetLocalStyleProperties()) {
            const auto* old = before.GetLocalProperty(id);
            const auto* current = live.GetLocalProperty(id);
            if ((!old || old->ToString() != property.ToString()) &&
                (!current || (old && old->ToString() == current->ToString())))
                live.SetProperty(id, property);
        }
    }

    static void apply(Rml::ElementDocument& document, Rml::Element& parent, Node& node)
    {
        Rml::Element* adjacent = nullptr;
        for (auto it = node.children.rbegin(); it != node.children.rend(); ++it) {
            auto& child = *it;
            auto* live = child.prior ? child.prior->live.get() : nullptr;
            if (live) {
                updateNode(*live, *child.prior->source, *child.source);
                if (live->GetParentNode() != &parent || (adjacent && live->GetNextSibling() != adjacent))
                    live = parent.InsertBefore(live->GetParentNode()->RemoveChild(live), adjacent);
            } else if (!child.prior) {
                const auto* text = rmlui_dynamic_cast<Rml::ElementText*>(child.source);
                auto created = text ? document.CreateTextNode(text->GetText()) :
                    document.CreateElement(child.source->GetTagName());
                if (!text) created->SetAttributes(child.source->GetAttributes());
                live = parent.InsertBefore(std::move(created), adjacent);
            }
            if (live) {
                child.live = live->GetObserverPtr();
                adjacent = live;
                apply(document, *live, child);
            }
        }
    }

    static void prune(const Node& node, const std::unordered_set<const Node*>& used)
    {
        for (const auto& child : node.children) {
            if (auto* live = child.live.get(); live && !used.contains(&child))
                live->GetParentNode()->RemoveChild(live);
            else prune(child, used);
        }
    }

    void edit(Rml::ElementDocument& document, Rml::Element& oldSource, Rml::Element& newSource)
    {
        // Reconnect the previous source tree to its stored live observers.
        const auto reconnect = [](auto&& self, Node& node, Rml::Element& source) -> void {
            node.source = &source;
            for (std::size_t i = 0; i < node.children.size(); ++i)
                self(self, node.children[i], *source.GetChild(static_cast<int>(i)));
        };
        reconnect(reconnect, root, oldSource);
        Ids ids, nextIds;
        index(ids, root);
        auto next = capture(newSource, &document);
        index(nextIds, next);
        for (const auto& [id, tag] : hooks) {
            const auto found = nextIds.find(id);
            if (found == nextIds.end() || found->second->source->GetTagName() != tag)
                throw std::runtime_error("Keep the RML control #" + id + " (" + tag + ")");
        }
        next.prior = &root;
        std::unordered_set<const Node*> used;
        match(next, ids, used);
        updateNode(document, oldSource, newSource);
        apply(document, document, next);
        prune(root, used);
        root = std::move(next);
    }
};

DevelopmentUi::DevelopmentUi(View& view, std::string markup, std::string atlasCss)
    : view_(view), layout_(std::make_unique<Layout>()), markup_(std::move(markup)), atlasCss_(std::move(atlasCss))
{
    StagedDocument authored(view_.context_, markup_);
    layout_->initialize(*authored.node, *view_.document_);
    useDirectory(fs::u8path(gameAssetPath("ui/connected.rml")).parent_path());
}

DevelopmentUi::~DevelopmentUi() = default;

void DevelopmentUi::useDirectory(const fs::path& directory)
{
    directory_ = directory;
    times_.clear();
    watched_ = false;
    nextPoll_ = 0;
}

bool DevelopmentUi::changed(const fs::path& path, bool newIsChange)
{
    std::error_code error;
    const auto modified = fs::last_write_time(path, error);
    const auto [entry, inserted] = times_.try_emplace(path, modified);
    return inserted ? newIsChange : std::exchange(entry->second, modified) != modified;
}

void DevelopmentUi::report(std::string message, bool error)
{
    SDL_Log("Development: %s", message.c_str());
    message_ = std::move(message);
    messageError_ = error;
    messageUntil_ = SDL_GetTicks() + (error ? 10000 : 3000);
}

void DevelopmentUi::reloadLayout(const std::string& css)
{
    auto next = View::documentMarkup(utf8(directory_ / "connected.rml"), css);
    Scrolls scroll;
    scroll.read(*view_.document_);
    auto* focus = view_.context_.GetFocusElement();
    const auto keepFocus = focus ? focus->GetObserverPtr() : Rml::ObserverPtr<Rml::Element>{};
    const auto keyboard = focus && focus->IsPseudoClassSet("focus-visible");
    {
        StagedDocument candidate(view_.context_, next);
        const auto* sheet = candidate.node->GetStyleSheetContainer();
        require(sheet != nullptr, "The edited RML has no stylesheet");
        const auto body = [](const std::string& rml) { return std::string_view(rml).substr(rml.find("<body")); };
        if (body(next) != body(markup_)) {
            StagedDocument old(view_.context_, markup_);
            layout_->edit(*view_.document_, *old.node, *candidate.node);
        }
        auto copy = Rml::MakeShared<Rml::StyleSheetContainer>();
        copy->MergeStyleSheetContainer(*sheet);
        view_.document_->SetStyleSheetContainer(std::move(copy));
    }
    markup_ = std::move(next);
    view_.bindings_.DirtyAllVariables();
    view_.markersDirty_ = view_.markerSizesDirty_ = true;
    if (view_.helpPage_ == View::HelpPage::topic && !view_.inspectedCard_ && view_.helpOpener_) {
        const auto copy = view_.helpOpener_->GetAttribute<Rml::String>("data-help", view_.helpBody_);
        if (copy != view_.helpBody_) {
            view_.helpBody_ = copy;
            view_.renderHelpPage();
        }
    }
    view_.updateLayout();
    if (auto* node = keepFocus.get(); node && node != view_.context_.GetFocusElement()) node->Focus(keyboard);
    scroll.restore();
}

void DevelopmentUi::reloadText()
{
    view_.loadPresentationText(utf8(directory_ / "presentation.json"));
    Scrolls scroll;
    scroll.read(*view_.document_);
    if (view_.helpPage_ != View::HelpPage::closed) view_.renderHelpPage();
    if (view_.inspectedCard_) {
        auto& inspector = view_.element("card-window-scroll");
        if (auto* glossary = inspector.QuerySelector(".card-glossary")) {
            auto* parent = glossary->GetParentNode();
            auto replacement = view_.document_->CreateElement("div");
            replacement->SetInnerRML(view_.cardGlossary());
            auto box = replacement->RemoveChild(replacement->GetChild(0));
            parent->ReplaceChild(std::move(box), glossary);
        }
    }
    view_.updateLayout();
    scroll.restore();
}

void DevelopmentUi::poll()
{
    const auto now = SDL_GetTicks();
    const bool forced = std::exchange(reloadRequested, false);
    if (forced || now >= nextPoll_) {
        nextPoll_ = now + 500;
        bool layoutChanged = changed(directory_ / "connected.rml");
        for (const auto file : layout::styles) layoutChanged |= changed(directory_ / file);
        for (const auto& fragment : layout::fragments) layoutChanged |= changed(directory_ / fragment.file);
        const bool text = changed(directory_ / "presentation.json");
        if (changed(fs::u8path(gameAssetPath("game/opening.json")))) {
            runContentMessage_ = "Opening content edited. Changes apply to New Game.";
            contentRun_ = view_.shell_.runRevision();
            report(runContentMessage_);
        }
        for (const auto& subdir : {"images/sprite-sheets", "images/dark-fantasy/map-generation-prototype",
                "images/dark-fantasy/map-generation-prototype/assets/runtime"}) {
            const auto folder = fs::u8path(gameAssetPath(subdir));
            atlasDirty_ |= changed(folder);
            std::error_code error;
            for (fs::directory_iterator it(folder, error), end; it != end && !error; it.increment(error)) {
                const auto ext = it->path().extension();
                if (ext == ".png" || ext == ".json" || ext == ".webp") atlasDirty_ |= changed(it->path(), watched_);
            }
        }
        for (const auto& source : Rml::GetTextureSourceList())
            if (source.starts_with("/images/") && (changed(fs::u8path(gameAssetPath(source.substr(1)))) || forced))
                textures_.insert(source);
        watched_ = true;
        atlasDirty_ |= forced;
        try {
            if (layoutChanged || forced || !textures_.empty()) {
                reloadLayout(atlasCss_);
                for (const auto& source : textures_) Rml::ReleaseTexture(source, &view_.bridge_);
                textures_.clear();
                report("UI layout and styles reloaded.");
            }
        } catch (const std::exception& error) { report(error.what(), true); }
        if (text || forced) {
            try {
                reloadText();
                report("Glossary and help text reloaded.");
            } catch (const std::exception& error) { report(error.what(), true); }
        }
    }
    if (artJob_.valid() && artJob_.wait_for(std::chrono::seconds(0)) == std::future_status::ready &&
        view_.map_.canReplaceArtwork()) {
        try {
            auto [art, map] = artJob_.get();
            if (const auto* currentMap = view_.map_.artwork()) {
                for (const auto atlas : {&MapArtwork::ground, &MapArtwork::banks, &MapArtwork::monster,
                        &MapArtwork::relief, &MapArtwork::towns}) {
                    for (const auto& [name, frame] : (currentMap->*atlas).frames)
                        if (!(map.get()->*atlas).frames.contains(name))
                            throw std::runtime_error("Map atlas removed the active frame " + name);
                }
            }
            reloadLayout(art.css);
            for (const std::string name : {"connected-cards", "connected-title", "connected-calendar"}) {
                Rml::ReleaseTexture('/' + name, &view_.bridge_);
                Rml::ReleaseTexture(name, &view_.bridge_);
            }
            installArtworkTextures(view_.bridge_, art);
            view_.map_.replaceArtwork(std::move(map));
            view_.crests_.replaceArtwork(std::move(art.crests));
            view_.sprites_ = std::move(art.sprites);
            for (std::size_t i = 0; i < moonPhases.size(); ++i)
                view_.calendarSprites_[i + 2] = art.calendarFrames.at(moonPhases[i].id);
            view_.calendarSprites_[0] = art.calendarFrames.at("solar-wheel");
            view_.calendarSprites_[1] = art.calendarFrames.at("moon-wheel");
            atlasCss_ = std::move(art.css);
            report("Sprite sheets and atlas artwork reloaded.");
        } catch (const std::exception& error) { report(error.what(), true); }
    }
    if (atlasDirty_ && !artJob_.valid()) {
        atlasDirty_ = false;
        artJob_ = std::async(std::launch::async, [sprites = view_.sprites_] {
            return ReloadedArt{prepareReloadedArtwork(sprites), prepareMapArtwork()};
        });
    }
    if (contentRun_ != view_.shell_.runRevision() && view_.shell_.freshLaunch() &&
        view_.session_.liveSnapshot() && !view_.session_.opening())
        runContentMessage_.clear();
}

void DevelopmentUi::beginFrame()
{
    searches_ = layouts_ = 0;
    layoutNs_ = 0;
    if (overlay) frameStart_ = SDL_GetTicksNS();
}

void DevelopmentUi::layout()
{
    const auto start = overlay ? SDL_GetTicksNS() : 0;
    view_.context_.Update();
    if (start) layoutNs_ += SDL_GetTicksNS() - start;
    ++layouts_;
}

void DevelopmentUi::beginRender()
{
    if (!overlay) return;
    renderStart_ = SDL_GetTicksNS();
    updateNs_ = frameStart_ ? renderStart_ - frameStart_ - layoutNs_ : 0;
}

void DevelopmentUi::endRender()
{
    auto* renderer = view_.renderer_;
    const auto ms = [](Uint64 ns) { return static_cast<double>(ns) / 1e6; };
    if (overlay) {
        renderNs_ = SDL_GetTicksNS() - renderStart_;
        const auto info = view_.session_.coverage();
        const auto bytes = view_.bridge_.texture_bytes() + view_.mapTextureBytes() + view_.crests_.textureBytes();
        SDL_SetRenderDrawColor(renderer, 20, 19, 17, 235);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        const SDL_FRect box{8, 8, 620, 51};
        SDL_RenderFillRect(renderer, &box);
        SDL_SetRenderDrawColor(renderer, 246, 222, 173, 255);
        SDL_RenderDebugTextFormat(renderer, 16, 15, "F8 | Update %.2f  Layout %.2f  Render %.2f  Present %.2f ms",
            ms(updateNs_), ms(layoutNs_), ms(renderNs_), ms(presentNs_));
        SDL_RenderDebugTextFormat(renderer, 16, 29, "Restore %.2f ms | Forecast %llu / %llu s | %.1f MiB textures",
            view_.session_.restoreMs(), static_cast<unsigned long long>(info ? info->publishedThrough.value_or(info->start) : 0),
            static_cast<unsigned long long>(info ? info->target : 0), static_cast<double>(bytes) / (1024 * 1024));
        SDL_RenderDebugTextFormat(renderer, 16, 43, "%u Rml updates | %u element cache misses | F5 reload", layouts_, searches_);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    }
    const auto& message = SDL_GetTicks() < messageUntil_ ? message_ : runContentMessage_;
    if (!message.empty()) {
        int width{}, height{};
        SDL_GetRenderOutputSize(renderer, &width, &height);
        const float top = static_cast<float>(height - 26);
        SDL_SetRenderDrawColor(renderer, 20, 19, 17, 255);
        const SDL_FRect box{8, top, static_cast<float>(std::min(width - 16, 16 + 8 * static_cast<int>(message.size()))), 20};
        SDL_RenderFillRect(renderer, &box);
        SDL_SetRenderDrawColor(renderer, 246, messageError_ && &message == &message_ ? 130 : 222, 173, 255);
        SDL_RenderDebugText(renderer, 16, top + 6, message.c_str());
    }
}

void DevelopmentUi::presented(Uint64 start)
{
    if (start) presentNs_ = SDL_GetTicksNS() - start;
}

void View::pollDevelopment() { development_->poll(); }
void View::beginDevelopmentFrame() { development_->beginFrame(); }
void View::developmentPresent(Uint64 start) { development_->presented(start); }

void View::developmentSmoke(const fs::path& temporary)
{
    const auto fixture = temporary / "ui";
    struct Cleanup {
        fs::path path;
        ~Cleanup() {
            std::error_code ignored;
            for (const auto file : layout::styles) fs::remove(path / file, ignored);
            for (const auto& fragment : layout::fragments) fs::remove(path / fragment.file, ignored);
            for (const auto file : {"connected.rml", "presentation.json"}) fs::remove(path / file, ignored);
            fs::remove(path, ignored);
        }
    } cleanup{fixture};
    fs::create_directory(fixture);
    for (const auto file : layout::styles) fs::copy_file(development_->directory_ / file, fixture / file);
    for (const auto& fragment : layout::fragments)
        fs::copy_file(development_->directory_ / fragment.file, fixture / fragment.file);
    for (const auto file : {"connected.rml", "presentation.json"})
        fs::copy_file(development_->directory_ / file, fixture / file);
    development_->useDirectory(fixture);
    const auto frame = [&](const char*) { prepareFrame(); };
    waitFor(session_, [&] { return !session_.opening() && session_.browseThrough() >= 16; }, frame);
    require(session_.scrub(8), "Could not scrub before the reload test");
    waitFor(session_, [&] { return session_.previewReady(); }, frame);
    const auto& regions = session_.displayed()->regions;
    const auto site = std::ranges::find_if(regions, [](const auto& region) {
        return region.holder == Holder::player && !region.cards.empty() && !region.cards.front().id.empty();
    });
    require(site != regions.end(), "Reload test could not find a player Practice");
    selection_.select(site->id);
    require(selection_.inspect(session_.displayed(), 0), "Could not inspect a Practice before the reload test");
    prepareFrame();
    const auto snapshot = session_.liveDigest();
    const auto preview = session_.displayedDigest();
    const auto journal = session_.journalDigest();
    const auto second = session_.displayed()->second;
    const auto screen = shell_.screen();
    const auto region = selection_.region;
    const auto card = selection_.card;
    activateHelp("help-pin", element("settlement-time"));
    activateHelp("help-glossary", element("settlement-time"));
    auto& scroll = element("help-pin-scroll");
    scroll.SetProperty("height", "50px");
    context_.Update();
    scroll.SetScrollTop(30);
    const auto scrollTop = scroll.GetScrollTop();
    require(scrollTop > 0, "Reload test did not establish a scroll position");

    const auto awaitReload = [&](const auto& condition, const char* message, Uint64 timeout = 8000) {
        const auto start = SDL_GetTicks();
        const auto deadline = start + timeout;
        while (!condition() && SDL_GetTicks() < deadline) {
            pollDevelopment();
            if (!condition()) SDL_Delay(15);
        }
        const auto appliedAfter = SDL_GetTicks() - start;
        require(condition(), message);
        require(session_.liveDigest() == snapshot && session_.displayedDigest() == preview &&
            session_.journalDigest() == journal && session_.displayed()->second == second && session_.requested() == second,
            "Reload changed the authoritative digest, journal or viewed second");
        require(shell_.screen() == screen && selection_.region == region && selection_.card == card &&
            scroll.GetScrollTop() == scrollTop && helpPage_ == HelpPage::glossary,
            "Reload changed the active screen, selection or scroll position");
        return appliedAfter;
    };
    pollDevelopment(); // Baseline timestamps before writing to the temporary copy.
    const auto css = fixture / "connected-layout.rcss";
    const Rml::Colourb expected(12, 34, 56, 255);
    const auto applied = [&] {
        return element("header").GetProperty("background-color")->Get<Rml::Colourb>() == expected;
    };
    require(!applied(), "Reload test stylesheet was already active");
    std::ofstream(css, std::ios::app) << "\n#header { background-color: #0c2238; }\n";
    const auto cssMs = awaitReload(applied, "Edited RCSS never reached the live document");

    const auto rml = fixture / "connected.rml";
    auto document = std::ifstream(rml, std::ios::binary);
    std::string edited{std::istreambuf_iterator<char>(document), std::istreambuf_iterator<char>()};
    document.close();
    const auto location = edited.find("<div id=\"header\">");
    require(location != std::string::npos, "Reload test could not find the layout insertion point");
    edited.insert(location, "<div id=\"dev-smoke-layout\">Edited RML</div>");
    std::ofstream(rml, std::ios::binary) << edited;
    const auto rmlMs = awaitReload([&] { return document_->GetElementById("dev-smoke-layout") != nullptr; },
        "Edited RML never reached the live document");

    const auto presentation = fixture / "presentation.json";
    auto textFile = std::ifstream(presentation, std::ios::binary);
    std::string prose{std::istreambuf_iterator<char>(textFile), std::istreambuf_iterator<char>()};
    textFile.close();
    const auto word = prose.find("When the Practice");
    require(word != std::string::npos, "Reload test could not find the glossary entry");
    prose.replace(word, 17, "Edited glossary text. When the Practice");
    std::ofstream(presentation, std::ios::binary) << prose;
    const auto textMs = awaitReload([&] { return scroll.GetInnerRML().find("Edited glossary text.") != std::string::npos; },
        "Edited glossary never reached the open help panel");
    auto hotkey = SDL_Event{};
    hotkey.type = SDL_EVENT_KEY_DOWN;
    hotkey.key.key = SDLK_F5;
    require(input(hotkey), "Reload hotkey was not handled");
    const auto artMs = awaitReload([&] { return development_->message_.starts_with("Sprite sheets"); },
        "F5 did not reload the packed artwork", 20000);
    hotkey.key.key = SDLK_F8;
    require(input(hotkey) && development_->overlay, "F8 did not open the development overlay");
    beginDevelopmentFrame();
    prepareFrame();
    drawFrame();
    require(SDL_RenderPresent(renderer_) && bridge_.error().empty(), "Development overlay did not present");
    require(input(hotkey) && !development_->overlay, "F8 did not close the development overlay");
    SDL_Log("Development reload smoke passed at second %llu. RCSS %llu ms, RML %llu ms, presentation JSON %llu ms, F5 art %llu ms.",
        static_cast<unsigned long long>(second), static_cast<unsigned long long>(cssMs),
        static_cast<unsigned long long>(rmlMs), static_cast<unsigned long long>(textMs), static_cast<unsigned long long>(artMs));
}

}
