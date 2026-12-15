#pragma once

#include "connected_save.hpp"
#include "timegraph/forecast.hpp"
#include "ui/connected_model.hpp"
#include "ui/card_model.hpp"
#include "ui/card_rules.hpp"
#include "ui/forecast_chart.hpp"
#include "ui/life_map.hpp"
#include "ui/settlement_model.hpp"
#include "ui/time_inspection.hpp"

#include <chrono>
#include <filesystem>
#include <functional>

namespace waffle::connected {

#if WAFFLE_DEV_CASES
struct CaseFile;
#endif

struct Launch {
    std::uint32_t seed = 42;
    std::filesystem::path save;
    Second horizon = 32000;
    bool nativeSave{};
    bool longBenchmark{};
    bool regionalStages{};
#if WAFFLE_DEV_CASES
    std::shared_ptr<const CaseFile> caseFile;
    bool fromCaseLink{}, caseSandbox{};
#endif
};

class Session {
public:
    void open(const Launch& launch);
    void close();
    void suspend();
    void resume();
    bool save(const SaveSlots& slots, Slot slot) const;
    std::function<SaveMetadata()> saveTask(SaveSlots slots, Slot slot) const;
    bool exportSave(std::string_view location) const;
    void update();
    void updatePreview();
    bool choose(const Choice& choice);
    bool submit(const LifeCommand& command);
    ShopDraft shopDraft() const;
    bool currentDraft(const ShopDraft& draft) const { return run_ && draft.belongsTo(run_->live); }
    std::string checkout(const ShopDraft&, const LifeCommand& command);
    std::string commitLife(const ShopDraft&, const LifeCommand& command);
    bool lifePending() const;
    bool resumeLoadedLife() const { return run_ && run_->resumeLife; }
    const LifeResolution* lifeResolution() const { return run_ && run_->recap ? &*run_->recap : nullptr; }
    LifeReading lifeMap(bool detail) const;
    SettlementReading settlement(const Region& region, SettlementTab tab,
        std::optional<std::size_t> slot, std::string_view stockDetail = {}) const;
    sim::vassal::ResearchProgression research() const;
    std::string viewedVassalRegion() const;
    ResearchLibrary researchLibrary() const;
    std::optional<CardReading> card(std::string_view id, std::string_view tier = {}) const;
    std::optional<PieceFace> pieceFace(std::string_view id, std::string_view tier = {}) const;
    std::optional<CardRules> cardRules(std::string_view id, double qualityBonus = 0) const;
    // A Structure printed or placed above its minimum quality scales its bonuses.
    std::optional<CardRules> cardRulesAt(std::string_view id, std::string_view tier) const;
    std::vector<CardSymbol> cardSymbols(const PieceFace&, const CardRules&, double output = 1, double capacity = 1) const;
    std::vector<std::string> gamepieceIds() const;
    ChaosReading chaos() const;
    std::string_view lastActionKind() const;
    std::string calendarCost(double seconds) const;
    bool reorder(std::string_view region, std::size_t from, std::size_t to);
    std::optional<Second> advanceTarget() const;
    bool advanceLive(Second confirmed);
    bool scrub(Second second);
    void noteScrubInput();
    void updateTransferRecovery(bool dragging);
    std::span<const TransferReading> recoveredTransfers() const { return recoveredTransfers_; }
    void live();
    bool followForecast();
    // The Hold lever's control position, -4..4. |control| <= 1 plays at
    // that many seconds per second; the outer travel crosses the visible
    // graph span in eight seconds at full throw (browser parity).
    static constexpr double maxPlaybackControl = 4;
    bool setPlayback(double control);
    void setPlaybackSpan(Second span) { playbackSpan_ = span; }
    void updatePlayback(double elapsed);
    bool followingForecast() const { return followingForecast_; }
    double playbackControl() const { return playbackControl_; }
    double playbackRate() const;
    double playbackTime() const;
    std::optional<RunOutcome> projectedOutcome() const { return projectedOutcome_; }
    Second bestSurvivalYear() const { return bestSurvivalYear_; }

    const Snapshot* displayed() const { return preview_ ? &*preview_ : liveSnapshot(); }
    const Snapshot* liveSnapshot() const { return run_ ? &run_->snapshot : nullptr; }
    const std::vector<RegionShape>& shapes() const { return run_->geography->shapes; }
    std::shared_ptr<const MapGeography> mapGeography() const { return run_ ? run_->geography : nullptr; }
    const Chart& chart() const { return chart_; }
    const Chart& previousChart() const { return previousChart_; }
    std::optional<Second> divergence() const;
    std::optional<Second> browseThrough() const;
    void clearComparison();
    bool previousPreview() const { return requested_ && requestedGeneration_ != generation(); }
    std::size_t readPlot(timegraph::GenerationId generation, std::size_t scope, Second first,
                         std::span<PlotSample> values);
    std::array<Second, 4> calendarSteps() const;
    PhaseTotals moonPhase(std::size_t phase) const;
    const std::vector<Tenure>& tenures() const { return run_->tenures; }
    std::optional<Second> requested() const { return requested_; }
    bool opening() const { return opening_; }
    bool busy() const { return job_.valid(); }
    bool previewing() const { return requested_.has_value(); }
    bool previewReady() const { return preview_ && preview_->second == requested_ && previewGeneration_ == requestedGeneration_; }
    bool previewReconstructionReady() const;
    void finishScrubForPresent();
    const std::string& error() const { return error_; }
    timegraph::GenerationId generation() const { return run_ ? run_->generation : 0; }
    auto coverage() const { return forecast_.coverage(generation()); }
    auto storage() const { return forecast_.storage(); }
    std::uint64_t viewRevision() const { return viewRevision_; }
    double summaryMs() const { return summaryMs_; }
    std::vector<double> benchmarkReconstruction(std::span<const Second> targets);
    // Test-only reads. The preview digest is from the same state that fed the view.
    std::uint64_t displayedDigest() const;
    std::uint64_t liveDigest() const;
    std::string journalDigest() const;
    std::uint64_t replayDigest(Second second) const;
    sim::RuntimeState replayStateForTest(Second second) const;
    std::size_t actionCount() const { return run_->journal.entries().size(); }
    core::json::Value journalForTest() const { return run_->journal.to_json(); }
    bool suspended() const { return suspended_; }
#if WAFFLE_DEV_CASES
    core::json::Value caseSnapshot() const;
#endif
#if WAFFLE_DEVELOPMENT
    double restoreMs() const { return restoreMs_; }
#endif

private:
    friend struct InteractionProbe;
    struct Run {
        std::shared_ptr<const sim::RuntimeState> base, live;
        std::shared_ptr<const timegraph::StockCatalog> stock;
        std::shared_ptr<const MapGeography> geography;
        sim::ActionJournal journal;
        timegraph::GenerationId generation{};
        Snapshot snapshot;
        std::vector<Tenure> tenures;
        Second horizon{};
        std::optional<Second> divergence;
        std::optional<LifeResolution> recap;
        bool resumeLife{};
    };

    void transact(std::vector<sim::Action> actions, bool resolve = false, std::optional<Second> target = {});
    void readChart(const timegraph::Coverage& coverage);
    bool requestPreview(Second second, bool allowComparison);
    void clearTransferRecovery();

    timegraph::Forecast forecast_;
    std::future<std::shared_ptr<const Run>> job_;
    std::shared_ptr<const Run> run_;
    std::future<timegraph::Restore> restore_;
    std::future<timegraph::Restore> transferRestore_;
    std::chrono::steady_clock::time_point transferInputAt_{};
    std::vector<TransferReading> recoveredTransfers_;
    bool transferPreviewPrepared_{}, attemptedTransferRecovery_{};
    timegraph::GenerationId requestedGeneration_{}, previewGeneration_{};
    std::optional<Second> requested_;
    std::optional<sim::RuntimeState> previewState_;
    std::optional<Snapshot> preview_;
    Chart chart_, previousChart_;
    std::optional<RunOutcome> projectedOutcome_;
    Second bestSurvivalYear_{};
    double playbackSecond_{};
    double playbackControl_{};
    Second playbackSpan_{32};
    bool followingForecast_{};
    bool scrubPending_{};
    timegraph::SummaryChanges changes_;
    std::vector<timegraph::SiteSummary> sites_;
    std::string error_;
    std::uint64_t viewRevision_{};
    double summaryMs_{};
    bool opening_{true};
    bool suspended_{};
    std::optional<Second> suspendedView_;
#if WAFFLE_DEVELOPMENT
    std::chrono::steady_clock::time_point restoreRequestedAt_;
    double restoreMs_{};
#endif
};

}
