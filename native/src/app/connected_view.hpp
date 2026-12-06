#pragma once

#include "connected_shell.hpp"
#include "connected_art.hpp"
#include "connected_audio.hpp"
#include "connected_map.hpp"
#include "connected_crests.hpp"
#include "ui/demo_probe.hpp"

#include <SDL3/SDL.h>
#include <bitset>
#include <map>

namespace Rml { class ElementText; }
class SdlRmlRenderer;

namespace waffle::connected {

namespace layout { struct PhonePreset; }

#if WAFFLE_DEVELOPMENT
class DevelopmentUi;
#endif
#if WAFFLE_DEV_CASES
struct CaseIntent;
#endif

class View final : public Rml::EventListener {
public:
    View(Rml::Context& context, SDL_Renderer* renderer, Session& session, Selection& selection, Shell& shell,
         Artwork art, SdlRmlRenderer& bridge, const layout::PhonePreset* phonePreset = nullptr);
    ~View() override;
    void prepareFrame();
    void drawFrame();
    bool input(SDL_Event event);
    bool scrubAt(float x);
    SDL_FRect plot() const;
    TimeWindow graphWindow() const { return graphWindow_; }
    double graphSampleMs() const { return graphSampleMs_; }
    double mapDrawMs() const { return mapDrawMs_; }
    double terrainBakeMs() const { return map_.bakeMs(); }
    double terrainUploadMs() const { return map_.uploadMs(); }
    std::size_t mapTextureBytes() const { return map_.textureBytes(); }
    std::size_t crestTextureBytes() const { return crests_.textureBytes(); }
    bool terrainReady() const { return map_.terrainReady(); }
    void measureMapDraw() { measureMapDraw_ = true; }
    void setBenchmarkDisplay(MapGraphics graphics, bool reduced = false)
    {
        graphics_ = graphics;
        reduced_ = reduced;
        updatePreferenceControls();
    }
    bool liveMapTransitioning() const { return map_.transitioning(); }
    enum class DockActionSlot { lowerLeft, lowerRight };
    enum class DockActionIcon { check, enter, person };
    void setDockAction(DockActionSlot slot, std::string_view label, DockActionIcon icon, std::string_view op, bool enabled);
    void clearDockAction();
    void cancelInput();
    void silenceTimeline() { audio_.stop(); }
    void releaseTerrain();
    void recoverDisplay(std::string reason);
    void setRenderer(SDL_Renderer* renderer) { renderer_ = renderer; syncWindow(); }
    void syncWindow();
    void ProcessEvent(Rml::Event& event) override;
    double settlementModelMs() const { return settlementModelMs_; }
#if WAFFLE_DEVELOPMENT
    void pollDevelopment();
    void beginDevelopmentFrame();
    void developmentPresent(Uint64 start);
    void developmentSmoke(const std::filesystem::path& temporary);
#endif
#if WAFFLE_DEV_CASES
    void captureCase(const std::filesystem::path& directory);
    bool caseRestored() const { return caseRevision_ == shell_.runRevision(); }
    bool caseVisualReady() const
    {
        return caseRestored() && (settlementScreen_ || (lifeOpen_ && !lifeAtlas_) || terrainReady());
    }
    CaseIntent caseIntent() const;
    void caseToolsSmoke(const std::function<void(const char*)>& frame);
#endif

private:
    friend struct InteractionProbe;

    Rml::Element& element(const char* id) const;
    SDL_FRect bounds(const char* id) const;
    static SDL_FRect bounds(Rml::Element& node);
    bool overMap(SDL_FPoint point) const;
    bool overDockAction(SDL_FPoint point) const;
    std::optional<DockActionSlot> dockActionSlot_;
    std::optional<std::string> hit(SDL_FPoint point) const;
    void hoverMap(SDL_FPoint point);
    void refreshMapCursor();
    void refreshShell();
    void syncShellVisibility();
    void drawShellGate();
    void scrollSlotBook(float delta);
    void refreshUtility(const Snapshot* snapshot);
    void refreshOpening();
    void finishOpeningTour();
    void refreshPreferences();
    void updatePreferenceControls();
    void toggleGraphic(std::string_view op);
    void persistPreferences();
    void activateHelp(std::string_view op, Rml::Element& control);
    void renderHelpPage();
    void closeHelp();
    std::string cardGlossary(std::string_view term = {}) const;
    void refresh();
#if WAFFLE_DEV_CASES
    void restoreCase();
    std::string caseToolsMarkup() const;
    void showCaseTools(bool open);
    bool activateCaseTools(std::string_view op, const std::string& id);
    std::uint64_t caseRevision_{};
    bool caseToolsOpen_{}, caseToolsChanged_{};
#endif
    void refreshPanel(const Snapshot* snapshot);
    void refreshSettlementTime();
    bool backSettlement();
    bool keySettlement(SDL_Keycode key, Rml::Element* focus);
    Rml::Element& settlementScrollTarget(Rml::Element* target) const;
    bool cardOverlayOpen() const { return libraryOpen_ || inspectedCard_.has_value(); }
    bool backCards();
    void activateCards(std::string_view op, const std::string& id, Rml::Element& control);
    void refreshResearch();
    void refreshLibraryCards();
    void renderLibraryFilters();
    void placeCardInspector(Rml::Element& origin);
    void changeLibraryFilter(Rml::Element& control);
    void openCard(CardReading card, std::string detail = {});
    void openSettlementCard(Rml::Element* opener = nullptr);
    void showSettlementReading(std::string title, std::string body, Rml::Element* opener);
    void closeSettlementReading();
    void placeSettlementReading(Rml::Element& reader, Rml::Element* opener) const;
    std::string cardIcon(std::string_view icon) const;
    std::string cardFace(const CardReading&) const;
    std::string cardInspector(const CardReading&) const;
    std::string cardProgress(double current, double limit) const;
    std::string multiplierFittings(double output, double capacity) const;
    std::string multiplierLedger(std::span<const Reading>) const;
    std::string costMarkup(const ShopCost&, bool blocked = false) const;
    std::string supportMarkup(std::span<const SupportChange>) const;
    void refreshShopSupport(bool pointerMoved = false);
    void syncOverview(const Region& region, const SettlementOverview& reading, bool comparable);
    void activateSettlement(std::string_view op, const std::string& id, Rml::Element& control);
    void cycleSettlement(bool next);
    bool chooseGarrison(const std::string& id);
    void confirmGarrison();
    std::string practiceBoard(const Snapshot& snapshot, const Region& site) const;
    std::string structureBoard(const StructureReading* structures);
    void refreshLife(const Snapshot& snapshot);
    void positionLifeReader();
    void syncLifeRouteCamera();
    std::string decisionCard(std::size_t index, const LifeChoice&, bool selected, bool disabled) const;
    std::string decisionPreview(const LifePreview&) const;
    std::string lifeCostMarkup(const LifePreview&, bool blocked) const;
    void refreshDock(const Snapshot* snapshot);
    void refreshLifeFlow();
    void syncLifeAtlas(bool atlas);
    void stageLife(const LifeCommand&);
    bool chooseLifeRegion(const std::string&);
    void refreshLifeTargets(const Snapshot&);
    void drawLifeRoute(const Snapshot&);
    void continueLife();
    void setLifeOpen(bool open);
    void activateLife(std::string_view op, const std::string& id);
    void submitLife(const LifeCommand& command);
    void drawLifePaths();
    void positionVassalLocation(const Snapshot&, SDL_FRect, std::vector<SDL_FRect>&);
    void drawVassalLocation();
    void focusVassalRegion(const std::string&);
    const ShopItem* selectedOffer() const;
    using ShopControl = std::pair<std::string, std::string>;
    struct ShopTarget {
        ShopControl control;
        LifeCommand command;
        std::string consequence, reason;
    };
    std::string shopOffers(bool disabled) const;
    std::string shopDetail(bool disabled) const;
    void refreshShopLayout(bool visible, bool disabled = false);
    std::string shopBoard(std::string_view op, bool disabled) const;
    std::string shopArt(std::string_view id, std::string_view fit = "fill") const;
    std::string shopPieceControl(std::string_view op, std::string id, std::string caption,
        const ShopPiece* piece, bool locked, bool disabled, bool continuation = false) const;
    const ShopTarget* shopTarget(const ShopControl&) const;
    std::optional<ShopControl> shopControlAtPointer() const;
    void selectShopSource(ShopControl);
    void resetShopSelection();
    void stageShop(const LifeCommand&);
    void submitShop(const LifeCommand&);
    bool activateShop(std::string_view op, const std::string& id);
    bool beginShopDrag();
    void updateShopDrag();
    void finishShopDrag(std::optional<ShopControl>);
    void refreshMarkers(const Snapshot* snapshot);
    void positionMarkers();
    void updateLayout();
    void refreshHelp();
    void refreshReadout();
    void refreshGraph(bool loading);
    void refreshRun();
    void refreshComingDark(const Snapshot* snapshot);
    void refreshRealmBoard(const Snapshot* snapshot);
    void showRealmBoard(bool open);
    void showComingDark(bool open);
    void refreshCommittedFeedback();
    void refreshAudio();
    void resetRun();
    void showRunOutcome(const RunOutcome& outcome, bool projected, bool emphasis);
    void drawOutcomeClock();
    void hideRunOutcome(bool browse = false);
    bool activateRun(std::string_view operation, std::string_view id);
    void drawGraph();
    void resetGraph();
    bool activateGraph(std::string_view op, std::string_view id = {});
    bool activateSeries(std::string_view op);
    bool keySeries(SDL_Keycode key, Rml::Element* focus);
    void refreshSeries();
    void refreshCalendar(bool moving);
    void drawCalendar();
    void stepCalendar(bool moon, int direction);
    bool beginCalendar(SDL_FPoint point);
    void dragCalendar(SDL_FPoint point);
    void releaseCalendar();
    bool overGraphInspector(SDL_FPoint point) const;
    void showMoonReference(bool open);
    void showSeriesHelp(std::optional<GraphLine>);
    void refreshSeriesKey();
    void pickSeries(SDL_FPoint point, bool cycle);
    void refreshRegionalOverlay(const Snapshot* snapshot, bool visible);
    void positionRegionalOverlay();
    void mountRegionalOverlay();
    const Tenure* focusedTenure() const;
    TimeWindow focusedBounds() const;
    bool stepTenure(int direction);
    void refreshTenure(bool moving);
    const LifeMarker* lifeEventAt(SDL_FPoint) const;
    float graphEventHitBand(SDL_FRect area) const;
    void graphKey(SDL_Keycode key, SDL_Keymod modifiers);
    void zoomGraph(double factor, Second anchor);
    void panGraph(float x);
    void focusSecond(Second second);
    void jumpEvent(bool next);
    const ChronicleEvent* eventAt(SDL_FPoint point) const;
    void releaseGraph();
    void selectRegion(std::string region);
    void frameSelectedRegion(const Snapshot& snapshot);
    void setSettlementScreen(bool open);
    void openStageAdvance(Rml::Element& control);
    bool stageAdvanceOpen_{}, realmOpen_{};
    bool restoreStageAdvance_{};
    std::string stageAdvanceMarkup_, overviewAdvanceMarkup_, realmMarkup_, prestigeHelp_;
    void navigateMap(SDL_Keycode key);
    enum class Confirmation { overwrite, title, life, shop, advanceRun, newRun, garrison };
    void confirm(Confirmation action, std::string_view title, std::string_view copy,
        std::string_view detail, std::string_view label);
    void closeConfirmation();
    void returnToTitle();
    void activate(Rml::Element& control);
    void showGraphics(bool open);
    void notify(std::string text, bool error = false);
    void returnLive();
    bool back();
    bool key(SDL_Event event);
    Second secondAt(float x) const;
    float xAt(Second second) const;
    void startFromSeed();
    void pointer(const SDL_Event& event);
    void touch(const SDL_TouchFingerEvent& event);

    static std::string documentMarkup(const std::string& path, const std::string& atlasCss);
    void loadPresentationText(const std::string& path);
    std::string helpCopy(std::string_view topic, std::string fallback) const;
#if WAFFLE_DEVELOPMENT
    friend class DevelopmentUi;
    std::unique_ptr<DevelopmentUi> development_;
#endif
    std::vector<std::pair<std::string, std::string>> glossary_;
    std::map<std::string, std::string, std::less<>> helpCopy_;
    Rml::Context& context_;
    Rml::ElementDocument* document_{};
    mutable std::map<std::string, Rml::ObserverPtr<Rml::Element>, std::less<>> elements_;
    Rml::DataModelHandle bindings_;
    SDL_Renderer* renderer_;
    SdlRmlRenderer& bridge_;
    Session& session_;
    Selection& selection_;
    Shell& shell_;
    std::map<std::string, std::string, std::less<>> sprites_;
    std::string currentClock_, currentStatus_, currentAxisStart_, currentAxisEnd_, currentProgress_ = "0%";
    std::array<std::string, 10> runLabels_;
    struct RunHudKey {
        std::uint64_t revision, generation;
        std::optional<Second> through, advance;
        std::optional<RunOutcome> outcome;
        int rate;
        bool preview, previous, follow, working, active, terminal;
        friend bool operator==(const RunHudKey&, const RunHudKey&) = default;
    };
    std::optional<RunHudKey> runHudKey_;
    std::optional<RunOutcome> seenOutcome_, shownOutcome_;
    std::optional<Second> confirmedAdvance_;
    Uint64 runFrameAt_{};
    bool outcomeProjected_{}, runStripVisible_{};
    bool timelineBackdrop_{};
    bool chaosOpen_{};
    std::string chaosBadge_, chaosDetails_, committedFeedback_;
    std::optional<int> chaosFill_;
    std::uint64_t chaosRevision_ = ~std::uint64_t{};
    struct CommittedReading {
        Second second{};
        double prestige{}, gross{};
        std::uint64_t generation{};
    };
    std::optional<CommittedReading> committedReading_;
    std::string panelMarkup_, currentReadout_, currentHelp_;
    Rml::Vector2i helpPosition_{-1,-1};
    bool libraryOpen_{};
    std::uint64_t researchRevision_ = ~std::uint64_t{};
    std::string researchHud_;
    sim::vassal::ResearchProgression research_;
    ResearchLibrary library_;
    ResearchFilters researchFilters_;
    std::optional<CardReading> inspectedCard_;
    Rml::ObserverPtr<Rml::Element> libraryOpener_, cardOpener_;
    std::string notice_, lastError_, pendingAction_, hoveredRegion_;
    std::string settlementHeader_, settlementTime_;
    std::string overviewBoards_, settlementPracticeMarkup_, settlementConstructionMarkup_;
    Rml::ObserverPtr<Rml::Element> settlementReadingOpener_, settlementDragScroll_;
    bool settlementReadingOpen_{}, keyboardHelp_{};
    std::optional<Second> settlementFaceSecond_;
    SettlementTab settlementTab_{SettlementTab::overview};
    SettlementTab renderedSettlementTab_{SettlementTab::overview};
    std::optional<std::size_t> building_;
    std::string garrisonEntry_;
    bool garrisonChoosing_{};
    std::optional<std::string> garrisonTarget_;
    std::vector<std::size_t> garrisonHighlights_;
    SettlementReading settlementReading_;
    struct LedgerRow {
        Rml::Element* node{};
        Rml::Element* meter{};
        std::array<Rml::ElementText*, 5> text{};
        std::array<int, 3> widths{-1, -1, -1};
        bool warning{}, highlighted{};
    };
    std::array<std::map<std::string, LedgerRow, std::less<>>, 5> overviewRows_;
    std::map<std::string, std::string, std::less<>> panelValues_;
    std::optional<Second> settlementReadSecond_;
    std::uint64_t settlementReadGeneration_{};
    std::uint64_t settlementReadRevision_{};
    double settlementModelMs_{};
    bool settlementDirty_{true};
    std::string pressedRegion_, lastMapTapRegion_;
    std::optional<RegionalMap::Camera> atlasCamera_;
    SDL_FPoint lastMapTapPoint_{};
    Uint64 lastMapTapAt_{};
    bool pressedCrest_{};
    std::uint64_t revision_ = ~std::uint64_t{};
    std::uint64_t pendingGeneration_{};
    Uint64 now_{}, noticeUntil_{}, pressedAt_{}, hoveredAt_{}, dialogClosedAt_{};
    std::uint64_t shellRevision_ = ~std::uint64_t{};
    std::uint64_t runRevision_{};
    std::optional<Screen> shownScreen_;
    std::optional<Rml::TextureHandle> shellGate_;
    Rml::ObserverPtr<Rml::Element> pauseFocus_, helpOpener_;
    std::string helpTitle_, helpBody_, helpTerm_, menuLabel_, menuSavedAt_;
    bool menuBusy_{};
    enum class HelpPage { closed, topic, glossary, term };
    HelpPage helpPage_{HelpPage::closed};
    float helpGlossaryScroll_{};
    bool helpFromGlossary_{};
    bool openingTour_{}, toured_{};
    double openingElapsed_{};
    std::optional<Second> openingGoal_;
    std::optional<std::pair<std::size_t, double>> atlasTotals_;
    MapGraphics graphics_;
    bool graphicsOpen_{};
    Confirmation confirmation_ = Confirmation::life;
    Rml::ObserverPtr<Rml::Element> dialogOpener_;
    std::string selectedRegion_;
    std::optional<std::size_t> selectedCard_, staged_;
    std::optional<Second> hoverSecond_;
    int readoutLeft_ = -1;
    struct ExactPlot {
        timegraph::GenerationId generation{};
        std::size_t scope{}, count{};
        Second first{};
        std::array<PlotSample, Chart::exactSeconds + 1> rows;
    };
    ExactPlot exactCurrent_, exactPrevious_;
    TimeWindow graphWindow_, graphBounds_;
    Rml::Element* graphPlot_{};
    timegraph::GenerationId graphGeneration_{};
    Second graphLive_{}, graphOldLive_{};
    Uint64 graphChangedAt_{};
    std::optional<Second> graphPin_;
    std::optional<Second> readoutSecond_;
    enum class GraphTab { chaos, resources, population };
    GraphTab graphTab_{GraphTab::population}, previousGraphTab_{GraphTab::population};
    std::vector<GraphLine> previousGraphSeries_;
    std::size_t previousGraphScope_{};
    std::string previousGraphScopeLabel_;
    static constexpr auto graphLineLimit = std::tuple_size_v<timegraph::StockAmounts>;
    std::vector<GraphLine> activeSeries_;
    std::size_t graphScope_{}, readoutScope_{};
    bool seriesDirty_{true}, moonReport_{}, keyInitialised_{};
    std::optional<GraphLine> seriesHelp_, readingLine_, shownLine_;
    struct GraphTrace {
        GraphLine line;
        std::vector<SDL_FPoint> current, previous;
    };
    std::array<GraphTrace, graphLineLimit> graphTraces_;
    std::size_t graphTraceCount_{};
    SDL_FRect graphTraceArea_{};
    Rml::Element* regionalOverlay_{};
    struct GraphBadge {
        Rml::Element* element{};
        std::string content, compact, detail;
        struct Population {
            double count;
            Holder holder;
            bool operator==(const Population&) const = default;
        };
        std::optional<Population> population;
        int x{-1}, y{-1};
        float width{}, height{}, detailHeight{}, shownWidth{};
        SDL_FRect box{};
        bool expanded{}, visible{};

        void refreshContent();
    };
    std::vector<GraphBadge> graphBadges_;
    GraphTab overlayTab_{GraphTab::population};
    std::uint64_t overlayRevision_{};
    std::string overlayRegion_;
    bool overlayVisible_{}, overlayDirty_{true};
    std::optional<std::string> tenureId_;
    std::string graphTenureLabel_, calendarSeason_;
    std::optional<Second> calendarShown_;
    bool regionalCalendar_{};
    std::optional<bool> calendarEnabled_;
    std::array<Rml::Element*, 2> calendarWheels_;
    std::array<Rml::ElementText*, 2> calendarLabels_;
    std::array<Rml::Element*, 3> tenureButtons_;
    std::array<SDL_FRect, 2 + moonPhases.size()> calendarSprites_;
    SDL_FRect calendarBezel_{};
    std::array<double, 2> calendarAngles_{};
    std::size_t activePhase_{}, selectedPhase_{};
    std::uint64_t moonReportedRevision_{};
    TimelineAudio audio_;
    std::optional<std::size_t> moonReportedPhase_;
    bool moonDrag_{};
    double wheelAngle_{}, wheelTarget_{};
    timegraph::GenerationId readoutGeneration_{};
    PlotSample readoutValues_{};
    bool readoutExact_{}, localGraph_{}, graphZoomed_{}, graphWorking_{}, comparisonVisible_{}, graphPreviousContext_{};
    std::string graphScopeLabel_, graphComparisonLabel_;
    std::array<std::vector<Column>, 2 * graphLineLimit> graphColumns_;
    std::vector<Column> overviewColumns_;
    std::vector<std::size_t> eventPins_;
    std::vector<SDL_Vertex> graphInk_;
    double graphSampleMs_{};
    bool loadingVisible_{}, loadingFailed_{};
    bool opening_{}, busy_{}, previewing_{}, markersDirty_{true};
    bool markerSizesDirty_{};
    std::vector<std::pair<SDL_FPoint, SDL_FPoint>> markerLeaders_;
    std::vector<std::pair<SDL_FRect, std::size_t>> markerTargets_;
    std::vector<Rml::Vector2f> markerPositions_;
    std::vector<SDL_FRect> mapObstacles_;
    std::string markerVassalRegion_;
    std::optional<std::array<SDL_Vertex, 12>> vassalMarker_;
    bool reduced_{}, dialog_{}, noticeError_{}, touch_{}, longPress_{}, pointerDown_{};
    SDL_Keycode keyDown_{};
    Rml::ObserverPtr<Rml::Element> keyControl_;
    bool settlementScreen_{};
    std::string dockPortrait_;
    bool lifeOpen_{}, lifeDirty_{true}, lifeReadOnly_{}, lifeBusy_{};
    std::uint64_t lifeRevision_ = ~std::uint64_t{};
    LifeReading life_;
    std::string lifeRouteMarkup_, lifeInspectorMarkup_, lifeHudMarkup_, lifeCandidateMarkup_;
    std::string lifeModal_, lifeTitle_, lifeModalMarkup_, lifeActionsMarkup_, lifeWorldMarkup_, lifeReadingMarkup_;
    std::optional<std::size_t> lifeReadingChoice_;
    Rml::ObserverPtr<Rml::Element> lifeModalOpener_;
    std::string lifeNode_, lifeFeedback_, shopNode_, shopError_;
    std::string candidateId_, inspectedHeirloom_, lifePinActor_;
    std::optional<Uint64> candidateTap_;
    std::vector<std::string> lifePins_;
    std::vector<std::size_t> lifePlan_;
    bool founderDossier_{}, candidateAtlas_{}, prestigeLedger_{};
    bool heirloomNextPage_{};
    ShopDraft shopDraft_;
    ShopControl shopSource_;
    std::vector<ShopTarget> shopTargets_;
    std::vector<SupportChange> stagedSupport_;
    std::optional<ShopControl> supportHover_;
    std::string shopSupportMarkup_;
    Rml::ObserverPtr<Rml::Element> shopSupportElement_;
    bool shopSupportDirty_{true};
    std::optional<ShopControl> shopPressed_;
    Rml::ObserverPtr<Rml::Element> shopHoveredTarget_;
    bool shopDragStarted_{}, shopConstruction_{}, shopInsert_{}, shopFocusBoard_{};
    bool shopOpen_{};
    std::size_t shopPage_{};
    std::string shopHeadingMarkup_, shopComposerMarkup_, shopCheckoutMarkup_;
    bool lifeRoute_{};
    float lifeRouteZoom_{1.f};
    SDL_FPoint lifeRoutePan_{};
    bool lifeAtlas_{}, lifeChartOverview_{};
    timegraph::GenerationId lifeAdvanceAttempt_{}, lifePendingSeen_{}, dismissedLifeRecap_{};
    ShopDraft lifeDraft_;
    std::optional<std::size_t> lifePick_;
    std::string lifeTarget_;
    std::string lifeWorldFilter_;
    std::vector<std::size_t> lifeTargets_;
    std::vector<std::size_t> heirloomPicks_;
    std::optional<LifeCommand> lifeConfirm_;
    RegionalMap map_;
    struct AtlasView {
        RegionalMap::Camera camera, target;
        float panAllowance{};
    };
    std::optional<AtlasView> lifeAtlasReturn_;
    CrestLayer crests_;
    std::unique_ptr<SDL_Cursor, decltype(&SDL_DestroyCursor)> mapHand_{nullptr, SDL_DestroyCursor};
    std::unique_ptr<SDL_Cursor, decltype(&SDL_DestroyCursor)> mapPan_{nullptr, SDL_DestroyCursor};
    SDL_Cursor* mapCursor_{};
    double mapDrawMs_{};
    bool measureMapDraw_{};
    SDL_FPoint pointer_{}, last_{}, pressed_{};
    enum class Drag { none, map, graph, wheel, overview, panel, shell, help, lifePanel, lifeRoute,
        lifeTableau, lifeOffers, shop, cards, chaos, settlementReading, pinch };
    float density_ = 1;
    const layout::PhonePreset* phonePreset_{};
    Drag drag_ = Drag::none;
    bool moved_{};
    struct Finger { SDL_FingerID id; SDL_FPoint point; };
    std::optional<Finger> primary_, secondary_;
};

}
