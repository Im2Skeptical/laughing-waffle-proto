#include "connected_shell.hpp"
#include "diagnostics.hpp"
#include "sim/world/generate.hpp"
#include "sim/world/topology.hpp"

#if WAFFLE_DEV_CASES
#include "connected_cases.hpp"
#endif

#include <SDL3/SDL.h>

#include <charconv>
#include <random>

namespace waffle::connected {
namespace {
using Clock = std::chrono::steady_clock;
constexpr auto autosaveInterval = std::chrono::seconds(20);

template<class T>
bool ready(const std::future<T>& future)
{
    return future.valid() && future.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
}

void reportSaveError(Diagnostics* diagnostics, const char* operation, const std::exception& error)
{
    if (!diagnostics) return;
    if (const auto* failure = dynamic_cast<const std::system_error*>(&error)) {
        char text[144];
        std::snprintf(text, sizeof(text), "%s (%s code=%d)", operation,
            failure->code().category().name(), failure->code().value());
        diagnostics->error(text);
    } else {
        diagnostics->error(operation);
    }
}
}

Shell::Shell(Session& session, Selection& selection, SaveSlots slots, bool guideNewGames, Diagnostics* diagnostics,
    NewGameRuleset ruleset)
    : session_(session), selection_(selection), slots_(std::move(slots)),
      diagnostics_(diagnostics), preferences_(DevicePreferences::read(slots_.preferencesPath(), diagnostics)),
      guideNewGames_(guideNewGames), newGameRuleset_(ruleset)
{
    refreshSlots();
}

void Shell::refreshSlots()
{
    latest_.reset();
    double newest = 0;
    for (std::size_t i = 0; i < slots.size(); ++i) {
        auto info = slots_.inspect(slots[i]);
        if (diagnostics_ && !info.error.empty() && info.error != list_[i].error)
            diagnostics_->warning(slots[i] == Slot::autosave ? "Could not read <autosave>" : "Could not read <manual slot>");
        list_[i] = std::move(info);
        if (const auto& meta = list_[i].metadata; meta && (!latest_ || meta->savedAtMs > newest)) {
            newest = meta->savedAtMs;
            latest_ = slots[i];
        }
    }
}

void Shell::message(std::string text, bool error)
{
    message_ = std::move(text);
    messageError_ = error;
    ++revision_;
}

void Shell::show(Screen screen)
{
#if WAFFLE_DEV_CASES
    if (screen == Screen::save && disposableCase()) {
        message("Case sessions do not write to save slots.", true);
        return;
    }
#endif
    screen_ = screen;
    overwrite_.reset();
    if (screen == Screen::title || slotBook(screen))
        refreshSlots();
    message({});
}

void Shell::open(const Launch& launch)
{
    if (session_.busy() || session_.suspended()) return;
    finishAutosave(true);
    selection_.select({});
    launch_ = launch;
    session_.open(launch);
    activeSlot_.reset();
    initialSlot_.reset();
    openingBack_ = Screen::title;
    savedFrontier_.reset();
    exportedFrontier_.reset();
    lastSave_.reset();
    failedSlot_.reset();
    saveFailure_.clear();
    pauseReason_.clear();
    nextAutosave_ = Clock::now() + autosaveInterval;
    cancellingOpening_ = openingFailed_ = false;
    openingPending_ = true;
    guidedOpening_ = false;
    loadingNativeSave_ = launch.nativeSave;
    ++runRevision_;
    show(Screen::game);
}

void Shell::update()
{
    session_.update();
    finishAutosave(false);
    if (cancellingOpening_ && !session_.busy()) {
        session_.close();
        initialSlot_.reset();
        show(openingBack_);
        cancellingOpening_ = false;
    }
    if (loadingNativeSave_ && session_.liveSnapshot()) {
        savedFrontier_ = std::pair{session_.liveSnapshot()->second, session_.actionCount()};
        loadingNativeSave_ = false;
    }
    const auto coverage = session_.coverage();
    if (screen_ == Screen::game && !session_.error().empty() &&
        (!session_.liveSnapshot() || (coverage && coverage->completion == timegraph::Completion::failed &&
            openingPending_))) {
        if (!openingFailed_ && diagnostics_) diagnostics_->error("Could not open the run or finish its opening forecast");
        openingFailed_ = true;
    }
    if (!session_.opening()) openingPending_ = false;
    if (screen_ == Screen::game && initialSlot_ && !session_.opening() &&
        !session_.busy() && !session_.suspended() && !openingFailed_ && session_.liveSnapshot()) {
        const auto slot = *initialSlot_;
        initialSlot_.reset();
        save(slot);
    }
    if (ready(fileChoice_)) {
        const auto choice = fileChoice_.get();
#if WAFFLE_DEV_CASES
        if (std::exchange(pickingCase_, false)) {
            if (!choice.error.empty()) message(choice.error, true);
            else if (choice.path.empty()) message({});
            else loadDeveloperCase([path = choice.path] { return readCase(path); });
        } else
#endif
        if (!choice.error.empty()) message(choice.error, true);
        else if (!choice.path.empty()) {
            if (exporting_) exportFile(choice.path);
            else importFile(choice.path);
        }
    }
    if (ready(importing_)) {
        try {
            imported_ = importing_.get();
            show(Screen::import);
            message("Validated · Year " + std::to_string(static_cast<long long>(imported_->live.hot.year)) +
                " · " + std::to_string(static_cast<Second>(imported_->live.hot.tSec)) + " s");
        } catch (const std::exception& error) {
            message("Could not import. " + std::string(error.what()), true);
            if (diagnostics_) diagnostics_->warning("Could not read or replay an imported save");
        }
    }
    if (ready(diagnosticsZip_)) {
        try {
            diagnosticsZip_.get();
            message("Diagnostics ZIP created.");
        } catch (const std::exception&) {
            message("Could not create the diagnostics ZIP.", true);
        }
    }
#if WAFFLE_DEV_CASES
    pollCaseTools();
#endif
    updateAutosave(Clock::now());
}

std::optional<Launch> Shell::newLaunch(std::string_view text)
{
    seedInput_ = text;
    Launch launch;
    if (text.empty()) {
        // Entropy only chooses the initial run ID. Simulation uses its seeded RNG.
        launch.seed = std::random_device{}();
    } else {
        const auto result = std::from_chars(text.data(), text.data() + text.size(), launch.seed);
        if (result.ec != std::errc{} || result.ptr != text.data() + text.size()) {
            message("Enter a seed from 0 to 4294967295, or leave it empty.", true);
            return std::nullopt;
        }
    }
    return launch;
}

void Shell::start(std::string_view seed)
{
    if (const auto launch = newLaunch(seed)) {
        open(*launch);
        guidedOpening_ = guideNewGames_;
    }
}

void Shell::chooseNewGame(std::string_view seed)
{
    chooseNewGame(seed, newGameRuleset_);
}

void Shell::chooseNewGame(std::string_view seed, NewGameRuleset ruleset)
{
    if (session_.busy()) return;
    newLaunch_ = newLaunch(seed);
    if (!newLaunch_) return;
    newLaunch_->regionalStages = ruleset == NewGameRuleset::regionalStages;
    newBack_ = screen_;
    show(Screen::newGame);
}

void Shell::chooseLoad()
{
    if (session_.busy()) return;
    loadBack_ = screen_;
    show(Screen::load);
}

void Shell::startInSlot(Slot slot)
{
    if (!newLaunch_ || session_.busy() || session_.suspended()) return;
    if (!session_.opening() && !preserveRun()) return;
    open(*newLaunch_);
    newBack_ = Screen::title;
    openingBack_ = Screen::newGame;
    activeSlot_ = initialSlot_ = slot;
    guidedOpening_ = guideNewGames_;
}

void Shell::selectSlot(Slot slot)
{
    if (fileChoice_.valid() || importing_.valid()) return;
    const auto& row = list_.at(static_cast<std::size_t>(slot));
    if (screen_ == Screen::load && row.metadata) {
        if (session_.busy() || session_.suspended()) return;
        if (loadBack_ == Screen::pause && !session_.opening() && !preserveRun()) return;
        Launch launch;
        launch.save = slots_.path(slot);
        launch.nativeSave = true;
        open(launch);
        openingBack_ = Screen::load;
        loadBack_ = Screen::title;
        activeSlot_ = slot;
        lastSave_ = row.metadata;
        guidedOpening_ = false;
    } else if ((screen_ == Screen::newGame || screen_ == Screen::save || screen_ == Screen::import) && slot != Slot::autosave) {
        if (row.metadata || !row.error.empty()) {
            overwrite_ = slot;
        } else if (screen_ == Screen::import) installImport(slot);
        else if (screen_ == Screen::newGame) startInSlot(slot);
        else saveManual(slot);
    }
}

void Shell::confirmOverwrite()
{
    if (!overwrite_) return;
    const auto slot = *overwrite_;
    overwrite_.reset();
    if (screen_ == Screen::save) saveManual(slot);
    else if (screen_ == Screen::import) installImport(slot);
    else if (screen_ == Screen::newGame) startInSlot(slot);
}

void Shell::saveManual(Slot slot)
{
    if (!save(slot)) return;
    activeSlot_ = slot;
    show(Screen::game);
    message("Saved to slot " + std::to_string(static_cast<int>(slot)) + ".");
}

void Shell::continueGame()
{
    if (!latest_) return;
    chooseLoad();
    if (latest_) selectSlot(*latest_);
    else message("The latest save is no longer available.", true);
}

void Shell::pause(std::string reason)
{
    if (screen_ != Screen::game && screen_ != Screen::pause) return;
    if (!reason.empty()) pauseReason_ = std::move(reason);
    else if (activeSlot_ && screen_ == Screen::game && !session_.opening() && !openingFailed_) {
        nextAutosave_ = Clock::now();
        updateAutosave(nextAutosave_);
    }
    show(Screen::pause);
}

void Shell::resume()
{
    if (screen_ != Screen::pause || fileChoice_.valid()) return;
    pauseReason_.clear();
    show(Screen::game);
}

void Shell::backFromSlots()
{
    if (fileChoice_.valid() || importing_.valid()) return;
    imported_.reset();
    switch (screen_) {
    case Screen::save: show(Screen::pause); break;
    case Screen::import: show(Screen::load); break;
    case Screen::load: show(loadBack_); break;
    case Screen::newGame: show(newBack_); break;
    default: break;
    }
}

void Shell::cancelOpening()
{
    // Both callers require a visible opening screen. The forecast may
    // already have completed while a saved world's terrain is being painted.
    if (screen_ == Screen::game) cancellingOpening_ = true;
}

void Shell::retryOpening()
{
    if (openingFailed_ && !session_.busy()) {
        const auto retry = launch_;
        const auto lastSave = lastSave_;
        const auto activeSlot = activeSlot_;
        const auto initialSlot = initialSlot_;
        const auto back = openingBack_;
        const bool guide = guidedOpening_;
        open(retry);
        lastSave_ = lastSave;
        activeSlot_ = activeSlot;
        initialSlot_ = initialSlot;
        openingBack_ = back;
        guidedOpening_ = guide;
    }
}

bool Shell::hasUnsavedProgress() const
{
#if WAFFLE_DEV_CASES
    if (disposableCase()) return false;
#endif
    const auto* live = session_.liveSnapshot();
    return live && savedFrontier_ != std::pair{live->second, session_.actionCount()};
}

bool Shell::save(Slot slot)
{
#if WAFFLE_DEV_CASES
    if (disposableCase()) {
        message("Case sessions do not write to save slots.", true);
        return false;
    }
#endif
    finishAutosave(true);
    auto task = session_.saveTask(slots_, slot);
    if (!task) return false;
    try {
        saved(slot, task(), {session_.liveSnapshot()->second, session_.actionCount()});
        return true;
    } catch (const std::exception& error) {
        saveFailed(slot, error);
        return false;
    }
}

void Shell::saved(Slot slot, SaveMetadata metadata, Frontier frontier)
{
    if (diagnostics_) diagnostics_->event(slot == Slot::autosave ? "Autosave written" : "Manual slot saved");
    savedFrontier_ = frontier;
    lastSave_ = std::move(metadata);
    if (!failedSlot_ || failedSlot_ == slot) {
        failedSlot_.reset();
        saveFailure_.clear();
    }
    ++revision_;
}

void Shell::saveFailed(Slot slot, const std::exception& error)
{
    failedSlot_ = slot;
    saveFailure_ = "Could not save. " + std::string(error.what());
    message(saveFailure_, true);
    reportSaveError(diagnostics_, slot == Slot::autosave ? "Could not write <autosave>" : "Could not write <manual slot>", error);
}

void Shell::finishAutosave(bool wait)
{
    if (!autosaving_.valid() || (!wait && !ready(autosaving_))) return;
    try {
        saved(autosavingSlot_, autosaving_.get(), autosaveFrontier_);
    } catch (const std::exception& error) { saveFailed(autosavingSlot_, error); }
}

void Shell::updateAutosave(Clock::time_point now)
{
    if (now < nextAutosave_ || autosaving_.valid() || failedSlot_ || session_.opening() ||
        session_.suspended() || openingFailed_ || !hasUnsavedProgress()) return;
    const auto slot = activeSlot_.value_or(Slot::autosave);
    auto task = session_.saveTask(slots_, slot);
    if (!task) return;
    autosavingSlot_ = slot;
    nextAutosave_ = now + autosaveInterval;
    autosaveFrontier_ = {session_.liveSnapshot()->second, session_.actionCount()};
    autosaving_ = std::async(std::launch::async, std::move(task));
}

bool Shell::autosave()
{
    finishAutosave(true);
    if (!session_.liveSnapshot() || session_.opening() || openingFailed_) return false;
    if (!hasUnsavedProgress()) return true;
    const auto slot = activeSlot_.value_or(Slot::autosave);
    if (failedSlot_ == slot) return false;
    return save(slot);
}

void Shell::retrySave()
{
    if (!failedSlot_) return;
    const auto slot = *failedSlot_;
    if (save(slot)) {
        if (screen_ == Screen::save) show(Screen::game);
        message("Save recovered.");
    }
}

void Shell::pickFile(SDL_Window* window, bool exporting)
{
    if (fileChoice_.valid() || importing_.valid() || (exporting && (!session_.liveSnapshot() || session_.busy())))
        return;
    auto response = std::make_unique<std::promise<FileChoice>>();
    fileChoice_ = response->get_future();
    exporting_ = exporting;
    const auto callback = +[](void* user, const char* const* files, int) {
        const std::unique_ptr<std::promise<FileChoice>> answer(static_cast<std::promise<FileChoice>*>(user));
        if (!files) answer->set_value({{}, SDL_GetError()});
        else answer->set_value({*files ? *files : "", {}});
    };
    static constexpr SDL_DialogFileFilter backup[]{{"Native backup", "save"}};
    if (exporting) SDL_ShowSaveFileDialog(callback, response.release(), window, backup, 1, "waffle-backup.save");
    else {
#if defined(__ANDROID__)
        // SDL drops extensions with unknown MIME types. SAF reports .save as
        // application/octet-stream, so include all types and validate on import.
        SDL_ShowOpenFileDialog(callback, response.release(), window, nullptr, 0, nullptr, false);
#else
        static constexpr SDL_DialogFileFilter supported[]{{"Compatible saves", "save;json"}};
#if WAFFLE_DEV_CASES
        static constexpr SDL_DialogFileFilter cases[]{{"Waffle cases", "json"}};
        if (pickingCase_) SDL_ShowOpenFileDialog(callback, response.release(), window, cases, 1, nullptr, false);
        else
#endif
        SDL_ShowOpenFileDialog(callback, response.release(), window, supported, 1, nullptr, false);
#endif
#if WAFFLE_DEV_CASES
        if (pickingCase_) message("Choose a Waffle case file.");
        else
#endif
        message("Choose a Native backup or a compatible browser save.");
    }
}

void Shell::importFile(std::string path)
{
    if (screen_ != Screen::load || importing_.valid()) return;
    message("Validating save and replaying its journal…");
    importing_ = std::async(std::launch::async, [path = std::move(path)] {
        auto data = readPortableSave(path);
        if (!sim::generated_regional_seed(data.live.topology->definition_id()))
            throw std::invalid_argument("The connected game requires a generated regional world.");
        return data;
    });
}

void Shell::installImport(Slot slot)
{
    if (!imported_) return;
    try {
        slots_.write(slot, imported_->base, imported_->journal, imported_->live);
        if (diagnostics_) diagnostics_->event("Imported save written to a manual slot");
        imported_.reset();
        show(Screen::load);
        message("Imported to slot " + std::to_string(static_cast<int>(slot)) + ".");
    } catch (const std::exception& error) {
        message("Could not write the imported save. " + std::string(error.what()), true);
        reportSaveError(diagnostics_, "Could not write the imported save to <manual slot>", error);
    }
}

void Shell::exportFile(std::string_view path)
{
    finishAutosave(true);
    try {
        if (session_.exportSave(path)) {
            exportedFrontier_ = Frontier{session_.liveSnapshot()->second, session_.actionCount()};
            message("Backup exported.");
            if (diagnostics_) diagnostics_->event("Save backup exported");
        }
    } catch (const std::exception& error) {
        message("Could not export. " + std::string(error.what()), true);
        reportSaveError(diagnostics_, "Could not write <export destination>", error);
    }
}

void Shell::savePreferences(const DevicePreferences& prefs)
{
    preferences_ = prefs;
#if WAFFLE_DEV_CASES
    if (disposableCase()) return;
#endif
    try { prefs.write(slots_.preferencesPath()); }
    catch (const std::exception& error) {
        message("Could not store preferences. " + std::string(error.what()), true);
        if (diagnostics_) diagnostics_->warning("Could not write preferences.json");
    }
}

bool Shell::diagnosticsAvailable() const
{
    return diagnostics_ && diagnostics_->available();
}

void Shell::copyDiagnostics()
{
    if (!diagnosticsAvailable() || copyingDiagnostics()) return;
    try {
        diagnosticsZip_ = std::async(std::launch::async, [diagnostics = diagnostics_, preferences = preferences_] {
            diagnostics->bundle(preferences.json());
        });
        message("Creating the diagnostics ZIP…");
    } catch (const std::exception&) {
        message("Could not start creating the diagnostics ZIP.", true);
        diagnostics_->warning("Could not start the diagnostics worker");
    }
}

void Shell::openDiagnosticsFolder()
{
    if (diagnosticsAvailable() && !diagnostics_->openFolder()) {
        message("Could not open the diagnostics folder.", true);
        diagnostics_->warning("Could not open the diagnostics folder");
    }
}

bool Shell::preserveRun()
{
    const auto* live = session_.liveSnapshot();
    if (!live || autosave() || exportedFrontier_ == Frontier{live->second, session_.actionCount()}) return true;
    if (!saveFailure_.empty() && message_ != saveFailure_) message(saveFailure_, true);
    return false;
}

bool Shell::returnToTitle()
{
    if (session_.busy() || fileChoice_.valid() || !preserveRun()) return false;
    session_.close();
    show(Screen::title);
    return true;
}

}
