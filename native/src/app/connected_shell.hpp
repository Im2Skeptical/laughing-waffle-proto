#pragma once

#include "build_identity.hpp"
#include "connected_session.hpp"

struct SDL_Window;

namespace waffle::connected {

enum class Screen { title, newGame, load, game, pause, save, import };

constexpr bool slotBook(Screen screen)
{
    return screen == Screen::newGame || screen == Screen::load || screen == Screen::save || screen == Screen::import;
}

class Shell {
public:
    Shell(Session& session, Selection& selection, SaveSlots slots, bool guideNewGames = true,
        Diagnostics* diagnostics = nullptr, NewGameRuleset ruleset = profileNewGameRuleset());

    void open(const Launch& launch);
    void update();
    void show(Screen screen);
    void start(std::string_view seed);
    void chooseNewGame(std::string_view seed = {});
    void chooseNewGame(std::string_view seed, NewGameRuleset ruleset);
    NewGameRuleset newGameRuleset() const { return newGameRuleset_; }
    bool newGameRegionalStages() const { return newLaunch_ && newLaunch_->regionalStages; }
    void chooseLoad();
    void selectSlot(Slot slot);
    void confirmOverwrite();
    void cancelOverwrite() { overwrite_.reset(); }
    void continueGame();
    void pause(std::string reason = {});
    void resume();
    void cancelOpening();
    void retryOpening();
    bool returnToTitle();
    bool autosave();
    void retrySave();
    void pickFile(SDL_Window* window, bool exporting);
    void importFile(std::string path);
    void exportFile(std::string_view path);
    void savePreferences(const DevicePreferences& prefs);
    void copyDiagnostics();
    void openDiagnosticsFolder();

    Screen screen() const { return screen_; }
    const auto& list() const { return list_; }
    const auto& message() const { return message_; }
    auto latest() const { return latest_; }
    auto overwrite() const { return overwrite_; }
    auto revision() const { return revision_; }
    auto runRevision() const { return runRevision_; }
    bool messageError() const { return messageError_; }
    bool hasUnsavedProgress() const;
    const auto& seedInput() const { return seedInput_; }
    const auto& lastSave() const { return lastSave_; }
    const auto& saveFailure() const { return saveFailure_; }
    const auto& pauseReason() const { return pauseReason_; }
    const auto& preferences() const { return preferences_; }
    bool openingFailed() const { return openingFailed_; }
    bool cancellingOpening() const { return cancellingOpening_; }
    bool guidedOpening() const { return guidedOpening_; }
    bool choosingFile() const { return fileChoice_.valid(); }
    bool saving() const { return autosaving_.valid(); }
    bool diagnosticsAvailable() const;
    bool copyingDiagnostics() const { return diagnosticsZip_.valid(); }
#if WAFFLE_DEVELOPMENT
    bool freshLaunch() const { return launch_.save.empty() && !launch_.nativeSave; }
#endif
#if WAFFLE_DEV_CASES
    const CaseFile* caseFile() const { return launch_.caseFile.get(); }
    bool disposableCase() const { return launch_.caseSandbox || caseFile(); }
    bool caseOperationPending() const { return caseLoading_.valid() || pickingCase_; }
    const auto& linkedCases() const { return linkedCases_; }
    void caseError(std::string error) { message(std::move(error), true); }
    bool openCase(std::shared_ptr<const CaseFile> file, bool fromLink = false);
    void openStarterCase(std::string id);
    void openLinkedCase(std::size_t index);
    void pickCaseFile(SDL_Window* window);
    void startCaseSeed(std::string_view seed);
    void copyCaseDetails();
    void cancelCaseLoad();
#endif
    void updateAutosave(std::chrono::steady_clock::time_point now);
    void backFromSlots();

private:
#if WAFFLE_DEV_CASES
    void loadDeveloperCase(std::function<CaseFile()> read);
    void pollCaseTools();
    std::future<std::shared_ptr<const CaseFile>> caseLoading_;
    std::vector<std::shared_ptr<const CaseFile>> linkedCases_;
    bool pickingCase_{}, ignoreCaseLoad_{};
#endif
    std::optional<Launch> newLaunch(std::string_view seed);
    void startInSlot(Slot slot);
    void refreshSlots();
    bool preserveRun();
    bool save(Slot slot);
    void saved(Slot slot, SaveMetadata metadata, std::pair<Second, std::size_t> frontier);
    void saveFailed(Slot slot, const std::exception& error);
    void saveManual(Slot slot);
    void installImport(Slot slot);
    void message(std::string text, bool error = false);

    Session& session_;
    Selection& selection_;
    SaveSlots slots_;
    Diagnostics* diagnostics_{};
    DevicePreferences preferences_;
    std::array<SlotInfo, slots.size()> list_{};
    std::optional<Slot> latest_, overwrite_, activeSlot_, initialSlot_;
    Slot autosavingSlot_ = Slot::autosave;
    std::string message_, seedInput_, saveFailure_, pauseReason_;
    Screen screen_ = Screen::title;
    Screen newBack_ = Screen::title, loadBack_ = Screen::title, openingBack_ = Screen::title;
    std::optional<Launch> newLaunch_;
    std::uint64_t revision_{}, runRevision_{};
    using Frontier = std::pair<Second, std::size_t>;
    std::optional<Frontier> savedFrontier_;
    std::optional<Frontier> exportedFrontier_;
    std::optional<SaveMetadata> lastSave_;
    std::optional<Slot> failedSlot_;
    std::future<SaveMetadata> autosaving_;
    Frontier autosaveFrontier_{};
    std::chrono::steady_clock::time_point nextAutosave_{};
    void finishAutosave(bool wait);
    struct FileChoice { std::string path, error; };
    std::future<FileChoice> fileChoice_;
    std::future<void> diagnosticsZip_;
    std::future<SavedRun> importing_;
    std::optional<SavedRun> imported_;
    Launch launch_;
    bool exporting_{}, openingFailed_{}, openingPending_{}, cancellingOpening_{}, guidedOpening_{}, guideNewGames_{};
    NewGameRuleset newGameRuleset_;
    bool loadingNativeSave_{}, messageError_{};
};

}
