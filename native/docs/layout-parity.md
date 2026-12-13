# Browser layout parity specification

N07a used browser build 1.1.94 at `ba97ca82`. N07i uses the frozen browser
at 1.1.100 from `bc5284ae`. Use the browser's placement, relative scale,
screen transitions and decision flow as the native target. Native owns
hover, press, disabled and focus feedback, animation and rendering of
code-drawn elements. Reuse the illustrated artwork. This audit concerns
presentation only. It makes no changes to actions, simulation, RNG, saves,
schemas or authoritative replay.

## Phone landscape and geometry

Phone landscape is the primary layout. Start with a complete, readable
screen there, then take the same composition to compact and desktop windows.
Keep scrolling inside long collections and detailed readings.

Coordinates below are `(left, top, width, height)` as fractions of the
playfield, rounded to three decimals. Bounds marked approximate describe the
visible region and may vary with copy or content. Read the source link for the
exact anchor and keep the bounds responsive.

The browser fits a 2424×1080 design space within the viewport. For a canvas
region `(x,y,w,h)`, its actual viewport fraction is
`((canvasLeft+x*canvasWidth)/width, (canvasTop+y*canvasHeight)/height,
w*canvasWidth/width, h*canvasHeight/height)`. The captured canvas bounds were
`(0,70,1120,499)`, `(0,37,639,285)` and `(0,2,915,407)` at
1120×640, 640×360 and 915×412. Use this transform to compare screen regions
at all three sizes. In native, use the available safe area and preserve the
relative placement and unobscured map space. Keep focus targets and touch
hit areas usable at compact size. DOM menu and touch-player orientation are
documented separately below. [Browser design space](../../src/views/layout-pixi.js)

Native fits the same rectangle in the SDL safe area. One RmlUi layout dp
equals two browser design units, so text, art, and controls scale together.
The display scale reported by SDL is diagnostic. Android contributes its
display cutout through the safe-area API. The Windows Pixel preset applies
the same left landscape cutout.

The old Android path laid out controls at 3.5 px/dp inside the fitted game
rectangle, so the Pixel fit provided about 850 × 379 layout dp after the
cutout. The old 915 × 412 Windows check supplied about 1173 × 522 layout dp
at 0.78 px/dp. The Windows check therefore left substantially more room
for the same controls.

| Native launch | Output pixels | Display scale | Fitted rectangle | Output pixels per layout dp |
| --- | --- | ---: | --- | ---: |
| `--device pixel6pro` | 3120 × 1440 | 3.5 | (145, 57, 2975, 1325) | 2.455 |
| `--device phone20x9` | 2400 × 1080 | 2.625 | (0, 5, 2400, 1069) | 1.980 |
| `--size 1120 640` | 1120 × 640 | Host | (0, 70, 1120, 499) | 0.924 |
| `--size 640 360` | 640 × 360 | Host | (0, 37, 640, 285) | 0.528 |

### Atlas and shared transport

| Region | Placement | Controls and readings in visual order |
| --- | --- | --- |
| Atlas viewport | `(.007,.072,.987,.693)` | Painted regions, roads, towns and crests across the width. Drag to pan, scroll or pinch to zoom. A crest or region selects its region. Selection and zoom disclose the local board/readouts with a visible return to the wider atlas. Double activation enters an inspectable settlement. Neutral and Monster sites show the relevant site facts. |
| Top HUD | First .07 of the canvas | Settlements and Souls summaries at left, then Research with its value and outbound mark. Year and season, projected survival or end details, then tenures and best seen. Save & menu, hourglass and sound at the right. Research opens Library. Outcome and tenure entries open their corresponding detail or graph context. |
| Coming Dark | `(.007,.085,.173,.126)` expanded | Floating at the map's top left, with title and collapse control, Chaos, Resistance and the Creep progress bar. The collapsed bar is itself a control and keeps the current progress. Expand and collapse in place, keeping map and time dock. |
| Disclosed region | Up to `(.396,.072,.597,.693)` | A region or crest selects the site, frames it with directly connected allied settlements, and opens its illustrated board or site-specific reading. The selected crest continues to show workers, Prestige, allegiance and control. Close restores the previous camera and Civilization graph scope. A quick second tap at a detailed crest's original position opens Settlement even if the camera has moved. |
| Navigation dock | `(.012,.765,.127,.217)`, lower left | Two broad rounded pads with people/house/folded-map/branch symbols. At atlas start, Choose Vassal then Settlement. After selection the Vassal path opens Life Map. On other screens substitute the available destinations with the same pads. The smaller clock above the right pad returns to Present; the active portrait provides locate/settlement entry where available. |
| Timegraph | Approximately `(.149,.753,.701,.239)`, lower centre | Parchment assembly. Top controls Chaos, Resources, Population, individual series, scope, previous and next tenure, focus, then max/reset. Key cabinet in the left recess, four rows and up to eight entries per page, with entry help and page arrows when needed. Plot and time labels in the middle. Read-only scrub moves the viewed time. Focus limits the visible span, and Present restores the committed view. |
| Lever and compass | Lever `(.843,.780,.026,.185)`. Wheel centre `(.943,.872)` with nominal diameter .131 of canvas width. | Vertical Hold lever, dragged like the browser's: up plays, down rewinds. Its control runs -4..4 on a 1.5 power curve with detents at -1, 0 and +1. Within ±1 the control is the rate in seconds per second; full throw crosses the visible graph span in eight seconds. Releasing under 0.5 holds. The label reads HOLD, AUTO or the signed rate. Arrow keys step -4/-2/-1/0/1/2/4. Sun and Moon compass with draggable time and current phase. Phase reference opens above it; phase clicks cycle or choose a reading and Close dismisses it in place. Zoom −/+, Reset sit above the wheel on the atlas. |

At all landscape sizes, retain the full-width unselected map, the two thumb
zones and central parchment. Use the graph legend as a cabinet with anchored
detail above the chart. Treat paused time, graph focus, previous forecast,
scope and view selection as separate UI concerns. Browsing does not commit.

At the N07a baseline, native gave the map almost the full *middle* band unselected.
Selection and Settlement reduce it to the left pane, with a separate detail
panel at right. The header/navigation becomes two bands of small controls at
compact widths. The full-width chart is an independent dark strip, its key is
on the right and the Sun/Moon controls are on the left. Coming Dark opens
against the right edge. Replace the structure with three bottom anchors and
the slim HUD, a left floating Coming Dark reader, and map-local selection
disclosure. Keep keyboard, touch and mouse camera and restore semantics.
[Map geometry](../../src/views/world-map/constants.js),
[navigation](../../src/views/settlement-navigation-pixi.js),
[graph frame and controls](../../src/views/timegraph-scroll-pixi.js),
[lever](../../src/views/time-controls-pixi.js),
[native layout](../assets/ui/connected-layout.rcss)

### Settlement, card inspection and Reform

| Region | Placement | Controls and flow |
| --- | --- | --- |
| Site header | First .065 high, site identity within left .24, survival `(.243,.008,.281,.050)` | Previous settlement chevron, site name, next settlement chevron, survival and common utilities. Overview `(.532,.013,.062,.041)`, then Demographics `(.598,.013,.091,.041)`. These are the two browser tabs. |
| Overview body | `(.020,.072,.960,.676)` | Population and cohort readings, Regional Stock and its storage/reservation/source drill-downs, board of five ordered Practice slots, then construction strip with capacity and Elder Order/labour reading. Inspect a card or quantity from the visible board. Neutral storefront replaces the board when appropriate. |
| Demographics body | Same header, dock and body | Dedicated visual census with class, age and allegiance breakdowns. Hit a cohort/legend or measurement for detail and linked terms. Switch back with Overview. |
| Card inspection | Anchored near the originating card or quantity, width and height depend on reading | Quick rules on hover or touch, then a pinned/expanded reading with card name, timing, inputs, outputs, keyword and modifier links and source details. Close or Escape pops the current layer, preserving the board and its active tab. |
| Practice Reform | Node overlay, same canvas and dock as Life Map decisions | Enter the Reform node, inspect or reorder the practice tableau, stage a discard or recovery, then confirm. The quote and changed board are visible together. Leaving/returning follows the node decision. The ordinary settlement browser tabs do not expose a separate Reform transaction. |

Keep the Atlas/Settlement/Life Map navigation pads and the graph below the
body. Native currently shows a retained atlas and a five-tab right pane
with Overview, Moon, Structures, Practices and Census, plus a quick Reform
path. Compose the browser's Overview and Demographics as full-width
destinations and place those detailed native readings within their relevant
board, cohort and Moon inspection contexts. Preserve existing native
interaction affordances where they support the browser flow.
[Settlement screen](../../src/views/settlement-prototype-view.js),
[Overview](../../src/views/settlement-overview-pixi.js),
[card surfaces](../../src/views/settlement-piece-pixi.js),
[native settlement](../src/app/connected_settlement_view.cpp)

### Vassal, Life Map and consequential choices

| Surface | Regions and controls in order | Transition and native delta |
| --- | --- | --- |
| Choose Vassal | Centred drawer across the lower atlas body, directly above the dock. Candidate art and class or mystery frame with name and stats, selection reading, reroll when legal, close and confirmation according to the candidate flow. | Open from left dock over Atlas. Select or inspect within the rail. Close returns to the Atlas with camera and graph still present. Native shows boxed candidate choices and a separate right brief. Keep the drawer in the Atlas layer with three wide portrait cards, left-aligned artwork and candidate detail. The selected footer identifies the active candidate. |
| Founder introduction and dossier | Modal `(.018,.124,.964,.656)` with four illustrated leadership cards, class unlocks and playstyle, including locked silhouettes. Selecting a class opens its dossier with banner portrait, attributes and abilities, candidate tabs, Back and a separate confirm control. | The introduction is the first step of Choose Vassal for a founder. Back returns from dossier to the introduction, and dismissing the chooser returns to the Atlas. Confirmation commits the Vassal. The Founding node comes later. Native exposes the introduction and dossier in the shared split view. Give the choices the full overlay width. |
| Life Map | Chronicle crest hanging under the HUD (native: ported in N07j-3): class medallion portrait, Age/Level plaque over the EXP groove, Prestige bank and income pendants, four stat plaques, three Heirloom sockets and the bag, and Commission or Retinue plus location tabs. Graph across the body between header and dock, with illustrated nodes, directed connections, pan/zoom controls and state-aware highlights. Shared destinations below. | Enter from Vassal dock. Back or Atlas returns to map and Settlement goes to the Vassal's site. Node selection previews the candidate and arms Enter in the lower-right dock. Planning pins and read-only inspection do not enter. Native leaves a separate right detail pane alongside its graph. Give the route drawing the browser's width and use anchored inspection. |
| Node entry | Compact centred confirmation over Life Map, node name/commitment copy, cancel and Enter/confirm. Scales independently for touch while keeping the graph behind. | Cancel returns to armed preview. Enter prepares choices, then opens the decision. Show preparation recovery here if required. Native sends a shared confirmation from the split Life Map. Use the node's dock trigger and keep its location clear. |
| General decision | Art-framed reading/tableau at `(.018,.124,.964,.656)`. Title plaque overlaps the top edge. Illustrated options fill the board with consequences and costs below. Close/minimize and confirm are separate. Confirm is anchored to the lower right. | Inspect before staging. Close/minimize returns to the Life Map with an active node to reopen. Confirm retains the accepted decision through time passage and recap. Native (N07j-4) draws illustrated options as the browser's action cards: art, title plate, Inspect face and the coin cost footer that chooses. Personal outcomes list their effects in gain/loss colours. Commission, Training targets and other non-illustrated decisions still use text cards. |
| Campaign and Crossroads | World-map decision surface in the decision body, with map targets, selected target reading, option/stance or move choice, quote and Confirm. Keep controls and effects together. | Campaign retains its encounter on continued stages. Accepted Crossroads minimizes during time passage. Cancel/back keeps the correct draft or active node. Native has target and option panels tied to the atlas. Since N07j-4, Crossroads shows Move, Build a route and Tour as illustrated cards with summaries and the selected or cheapest quote. Targets are picked on the map, Tour picks its single option, and there is no Clear choice. Its card column is narrower than the browser's, so the cards are 270 units wide. Reuse atlas rendering in a bounded decision layer and retain the node's close/reopen path. |
| Resolution recap | Base `(.252,.120,.495,.750)`, fit to content and viewport. Calendar with elapsed time, age, Prestige and EXP changes, result and Continue. | Dismiss to Life Map or next pending development, inheritance, succession or outcome. Preserve which node caused it. Native presents text-led result rows. Give the calendar and changing readings the browser's central position and visual order. |
| Level-up | Centre an approximately .644-wide carved panel between the Chronicle band and dock. Three stat tablets, current and improved reading, and separate Level up control. | Open for pending development. Compare and select an attribute, then confirm and return to the flow. Native (N07j-4): three carved tablets with socketed icons, stat colours, before/after numerals and the effect after the point. The chosen tablet lifts and the others dim. The Level up plaque confirms. |
| Commission | `(.136,.241,.728,.528)` over a dimmed stage. Heading and short explanation, then Commission cards with title, description, difficulty, Prestige and Accept. | Opens for eligible pending offers. Activating a card accepts it and returns to the Life Map. Use the browser's explicit card-level Accept position. |
| Heirlooms | `(.062,.146,.876,.622)` with carried, equipped and vault tabs as applicable, illustrated items and inspection, paging, close, or confirm for required loadout/overflow. | Browse from identity. Required retention/loadout and succession summary appear when pending. Dismiss optional readers to the Life Map. Native uses pane-like lists and common dialog controls. Match the illustrated selection board and clear loadout/overflow flow. |

The Life Map and decision family use the same landscape design space as the
Atlas, with their primary content generally between .07 and .77 of canvas
height. Centre decision panels on the playfield rather than on a secondary
column. Keep the graph visible where the browser minimizes a decision.
Scale cards and artwork together at compact width and put long readings
inside their own scroll areas. Every Practice and Structure surface uses the
one native card face (`connected_piece_face.cpp`), fitted to its slot at the
browser's 170×238 or 120×160-per-cell proportions with the browser's docks.
[Life Map](../../src/views/vassal-life-map-pixi.js),
[decision components](../../src/views/vassal-node-decision/README.md),
[candidate rail](../../src/views/world-map-vassal-drawer-pixi.js),
[native Life Map](../src/app/connected_life_view.cpp)

### Shop, Research and glossary

| Surface | Regions and controls in order | Flow and native delta |
| --- | --- | --- |
| Shop or Public Works | Decision body, heading and Prestige quote, installed tableau or construction strip in composer, illustrated offer rail, offer paging and any eligible Delve, discard/recover and undo, then checkout. Inspect the offer beside its origin. Uncover replacement and placement pickers as required. | Opening a Shop node stays in the Life Map flow. Stage order or location explicitly, show quote and revision controls alongside the draft, confirm once. Close or minimize can return to the node. Native splits board and offers into denser lists/panels with narrower art. Recreate the browser's reading order and space for visible boards and offers. |
| Research Library | Broad sheet over the Atlas from `y=.072` down, with inner scrolling card viewport `(.021,.435,.947,.496)`. Heading and Close, search, Pool, Kind, Availability, Trait and clear filters, grouped tier sections with unlock/availability readings and illustrated Practice/Structure cards. Scroll the card body without moving controls. | Open from Research in the top HUD. Filter or scroll before selecting an illustrated card. Close the inspector to return to the same scroll and filter. Close Library to return to the same Atlas and graph. Native uses a separate catalogue/list driven by native tabs and rows. Make the tier cards the primary browsable content. |
| Shared card inspector and glossary | Anchored quick read and expanded reading, with linked rules/effects and source ledgers. Nested reading uses its own close/back and scroll. Title, identity and active card art retain context. | Browser glossary access is contextual to a reading. Native also has a pause-menu Effect glossary. Keep the contextual entry and preserve the originating inspector when closing a linked definition. |

The offer and Library bodies occupy most of the landscape playfield. Downscale
the outer chrome at compact widths. Keep horizontal rail paging and the
vertical content scrollbar legible inside the owning panel. Selection,
inspection, placement and checkout retain distinct controls.
[Shop tableau](../../src/views/vassal-node-decision/tableau.js),
[Research Library](../../src/views/research-library-pixi.js),
[native shop](../src/app/connected_shop_view.cpp)

### Title, saves, pause, opening and outcome

| Surface | Placement and order | Flow and native delta |
| --- | --- | --- |
| Title | Full-viewport Chronicle Gate backdrop under a left text/action stack, approximately first .43 width. Eyebrow, Civilization Survivor, short setup, Continue when a slot exists, New game, Load game and expandable Developer tools. | New game or Load replaces the action stack in the shell. Native uses an inset two-column title with its own right illustration and smaller action row. Make the gate fill its scene and keep the browser's title hierarchy and action stack. |
| New game and load/save | Shell left stack and a row of three numbered slot cards, each with status and its action. A full-width Back sits below the cards. New offers Start here/Replace. Load offers Continue and places Import save file at the top right. Browser saves to the current slot from Save & menu. | Overwrite and import require explicit choice, and Back goes to shell home. Native's Save to slot uses the same book and retains overwrite confirmation. Load also exposes any saved Autosave below the numbered slots. |
| Save & menu / pause | Utility at upper right of play. Save status stays near its entry. Shell menu offers Continue, New game and Load game. Continue returns to the preserved view. | Browser fills the viewport with its illustrated shell and holds the active opening or run while the menu is open. Native uses a smaller centred Paused dialog over visibly dimmed gameplay. Restore the larger browsing surface and title/menu continuity. |
| Guided opening | Loading progress and Back in shell. First prepared forecast reveals over atlas, with moving viewed time and graph emphasis. World fills the same body as normal Atlas. | New slot starts loading, then introduction. Menu holds the reveal. Returning can continue it. The reveal reaches foreseen extinction, with Return to Present and Choose Vassal sequence. Native opening tour adds a central status strip over its inset atlas and full-width graph. Use the same dock and HUD geometry as ordinary play. |
| Foreseen extinction | Centred outcome over time and world, above the central graph, base width .545 scaled to available space. Heading, clock, cause, guidance and Minimise · Browse history. Emphasize the graph endpoint and the dock's Present clock. | Minimise keeps the viewed forecast and leaves a details entry in the survival HUD. Returning to Present enables Choose Vassal. Native uses a separate opening guide and chart footer. Connect the dialog, graph and Present placements. |
| Run end | Centred Game Over or Dynasty Complete, reason, time, Minimise · Browse history and New game. Minimized details stay in the survival HUD during history inspection. | Browse retains the ended run and its archive graph. New game returns to slot selection and requires confirmation where applicable. Native uses a simpler text dialog over its own shell. Move the anchors together with landing, graph and menu. |

The title/saves shell uses real DOM dimensions. At shorter landscape heights
it keeps the left text stack beside the three-across book. When slot content
overflows, it scrolls independently above the fixed Back control. Portrait touch retains
menu/slots and requests landscape for live play. Native Android already
locks the gameplay orientation. A narrow desktop window is useful for
measuring layout failure, with no claim of Android portrait play.
[Browser shell](../../src/views/game-menu-dom.js),
[display mode](../../src/views/game-display-mode.js),
[outcome](../../src/views/run-complete-pixi.js),
[native shell](../src/app/connected_shell_view.cpp)

## Artwork to reuse

Paths below are relative to the repository. Pack status refers to
[`native/assets/browser-art.txt`](../assets/browser-art.txt).

| Surface | Browser source | Native package and disposition |
| --- | --- | --- |
| Atlas and illustrated settlements | `images/dark-fantasy/map-generation-prototype/assets/runtime/` terrain kit, relief, monster ground, settlement buildings, Crown modular, landmarks and bank profiles; cloud banks/cumulus in parent | Listed. Reuse map and crest presentation and relocate the viewport and controls around it. |
| Gate on title and menus | `images/sprite-sheets/chronicle-gate.png` | Listed by N07f. The title, slot book, loading and pause share the Gate backdrop. |
| Chronicle identity | `images/dark-fantasy/chronicle-hud-frames-v1/` contains `lintel-cap-left.png`, `lintel-mid.png`, `lintel-cap-right.png`, `medallion*.png`, `pendant.png`, `stat-plaque.png`, `exp-groove-*.png` and `tab.png` | Eight multiplier seal/twin images listed. The frame, plaque and experience chrome are absent. Add the assets required by the identity band. |
| Time and graph | `images/sprite-sheets/resource-language.png` / `.json` hold solar-wheel, moon-wheel, lunar-bezel and time/resource symbols. `images/dark-fantasy/timegraph-chronicle-v1/timegraph-chronicle-assembly.png` is the scroll cabinet/plot surround. | The clock atlas and scroll assembly are listed. The right anchor uses the wheel art and the lever and plot ink are drawn in code. |
| Round dock, Coming Dark, zoom, scopes | Drawn with Pixi geometry in navigation, world panel and graph code. Case-specific clock/class/crest symbols augment them. | Draw in native with the browser's size, silhouette, anchors and visual ordering. |
| Vassal, choices and heirlooms | `images/dark-fantasy/vassal-portraits-v1/`, `vassal-class-v1/`, `class-picker-frames-v1/` and `heirlooms-v1/`, under the same dark-fantasy directory. | Selected portraits, founder art, mystery and heirloom items listed. Class picker frame artwork absent. Add the used frame assets. |
| Practice/Structures, offers and Library | `images/sprite-sheets/` contains the three settlement-pieces sheets, `full-map-content-prototype.png`, `full-map-chaos-dictator.png` and `piece-frames.png` | Illustrations listed. Piece-frame sheet absent from the connected manifest. Check shared demo staging before adding a duplicate. |

## Browser issues and Cam's decisions

Cam decided these on 30 November 2026.

- **Letterbox: match the browser.** At 1120×640 and 640×360 the fixed aspect
  produces empty bands of about 70 and 37 pixels above and below the game.
  Keep the browser's relative anchors. Propose reclaiming the space to Cam
  separately.
- **Graph controls: replace with three fixed tabs.** At 640×360 the browser's
  24-unit graph tab targets render at roughly 6 CSS px high, and its 39-unit
  series button is about 10 CSS px wide. Native does not port the
  individual-series picker or combinable groups. It implements the exclusive
  Chaos, Resources and Population tabs instead. Each tab has a fixed basket of
  series and its own regional map overlay. The key shows one large icon and
  label for the line under the pointer or the last tapped line. Tab targets
  must be comfortable touch targets at compact size. The design is Cam's
  16 November iteration, which never reached `main`. It is preserved as local
  branch `wip/graph-tabs-map-overlays-20261116`. Read its
  two design docs (`population-timegraph-tabs.md` and
  `resources-overlay-iteration.md`) and its new view and metric files
  (`line-selection.js`, `selected-series-key.js`, `regional-population.js`,
  `regional-stock.js` and `economic-readout.js`) with `git show`. These are
  reading selectors only and add no rules.
- **Save-slot page: fix.** Keep the browser's three-across cards and full-width
  Back. Let the slot content scroll when it exceeds the available height.
  Keep Back visible and show the overflow cue only when there is more to scroll
  by touch, mouse or keyboard.

## Rebuild plan

Reserve shared shell anchors and overlay mounting points in the first item.
The four overlays can then work in isolation against the same layout contract
and supply their own stylesheet and scoped markup. Integrate registrations
and asset-manifest additions once at the end.

| Item | Primary ownership | Dependencies | Completion evidence |
| --- | --- | --- | --- |
| Atlas, HUD, dock and transport | `native/assets/ui/connected.rml`, base layout in `connected-layout.rcss`, `native/src/app/connected_map*`, `connected_controls.cpp`, `connected_calendar.cpp`, `connected_graph*`, `connected_tenure.cpp` | Define safe-area, map and dock bounds and shared modal/overlay mount. Package scroll art and reuse wheel/terrain. | Paired unselected, selected, pressed, Coming Dark, wheel, series, key, tenure and Present captures. Run crest, chaos and time-inspection smokes at both sizes. |
| Settlement | `connected_settlement_view.cpp`, `native/src/ui/settlement_model.cpp`, settlement-specific markup and stylesheet | Atlas route and common card inspection anchor. | Overview, Demographics and card inspection paired. Settlement and territory smokes, previous/next site and card return smoke. |
| Vassal and Life Map | `connected_life_view.cpp`, `connected_vassal_view.cpp`, `native/src/ui/life_map.cpp`, Life Map-specific markup and stylesheet | Atlas navigation and overlay mounts. Agree Shop open/close and state ownership with the Shop item. | Candidate, founder, Life Map, node entry, general plus world decisions, recap, level-up, Commission and heirlooms paired. Life and Vassal smokes. |
| Shop, Library and card inspector | `connected_shop_view.cpp`, Research and help portions of `connected_view.cpp` and scoped Shop/Library/inspection markup and stylesheet | Shared overlay mount, active node interface and settlement card reading interface. | Reform, Public Works checkout, Library/inspector and nested glossary paired. Life shop and Research smokes, staged undo and return-position checks. |
| Shell and run outcome | `connected_shell.cpp`, `connected_shell_view.cpp`, `connected_run_view.cpp` and shell/outcome styles | Shared HUD graph and Present geometry, and founder handoff. Reuse saved state and add Gate art. | Title, new/load/save, pause, opening, both outcomes and Browse history paired. Shell, save and run smokes. Compact save-slot page keeps Back visible and shows overflow. |
| Graph tabs and regional overlays | Series baskets and key in `native/src/ui/` chart and graph-model code, tab and key markup, regional readouts in the map overlay layer | The Atlas item's parchment frame and tab sockets. The preserved 16 November design. | Each tab and its overlay at Civilization and selected-region scope. Hover, tap and overlap cycling on the key. Scrub and Hold unchanged. Paired summary/live reads and one-frame scrub. |

The Atlas item lands first. The other five then run in parallel.

### Layout contract

`View::syncWindow()` in [connected_view.cpp](../src/app/connected_view.cpp)
fits the `layout::designWidth` × `layout::designHeight` game frame inside the
SDL safe area. `#safe-content` is the device safe area and `#layout-frame` is
the fitted game rectangle. The front door and slot book use the safe area.
Use layout dp for fixed dimensions in connected RCSS. Percentages place
elements within the frame or owning panel.
Inside the frame, `.layout-hud` marks the top rail, `.layout-map-body` sets the
shared body band from 7.2% to 76.5%, and `#layout-dock` anchors navigation,
timegraph and transport. Use `View::bounds(id)` for rendered hit rectangles in
SDL output coordinates. Keep rail slots and the body band's top and bottom
in [connected-frame.rcss](../assets/ui/connected-frame.rcss).

`#layout-overlay` covers the fitted rectangle. Its own surface passes pointer
input through, and its visible children receive input. Give a modal a full-size
interactive scrim and keep a floating reader to its own bounds. Hide closed
surfaces with `display: none`, scope their rules to their root IDs, and restore
focus to the opener when they close. `View::documentMarkup()` inserts the
registered fragments and loads their styles from [connected_layout.hpp](../src/app/connected_layout.hpp)
at startup and on Development reload. Each item has its own registered files.
Add markup to the supplied fragment and styles to the corresponding stylesheet.

Use the shared `#dock-action` for the primary action that replaces a dock
control group. `View::setDockAction(slot, label, icon, op, enabled)` places it
at `DockActionSlot::lowerLeft` over the navigation pads or
`DockActionSlot::lowerRight` over the lever and compass. Pass a
`DockActionIcon::check`, `enter` or `person` and the normal `activate()` op.
The owning flow calls `clearDockAction()` when it releases the slot and
restores its own focus. Shop and Public Works use the right slot.
Life Map Enter and decision Confirm use the right slot. The successor drawer's
Confirm and the tenure recap's Choose Vassal use the left slot. A selected
successor card also confirms on a double-tap. Other recaps keep Continue inside
the panel, above the dock.

| Item | Markup and style entry points |
| --- | --- |
| Settlement | [connected-settlement.rml](../assets/ui/connected-settlement.rml) owns the body and [connected-settlement-overlay.rml](../assets/ui/connected-settlement-overlay.rml) owns its child of the common overlay. Use [connected-settlement.rcss](../assets/ui/connected-settlement.rcss). |
| Vassal and Life Map | [connected-life.rml](../assets/ui/connected-life.rml) owns the body, and [connected-life-overlay.rml](../assets/ui/connected-life-overlay.rml) supplies the overlay child for decisions. Use [connected-vassal.rcss](../assets/ui/connected-vassal.rcss). |
| Shop, Library and card inspector | [connected-cards.rml](../assets/ui/connected-cards.rml) owns the Shop decision, Library and inspector in the overlay. `View::refreshLife()` shows `#shop-layer` over the Life Map route. Use [connected-shop.rcss](../assets/ui/connected-shop.rcss) and [connected-cards.rcss](../assets/ui/connected-cards.rcss). |
| Shell and outcome | [connected-shell.rml](../assets/ui/connected-shell.rml) owns the safe-area shell. [connected-opening.rml](../assets/ui/connected-opening.rml) mounts opening feedback over play and [connected-outcome.rml](../assets/ui/connected-outcome.rml) mounts outcomes in the common overlay. Use [connected-shell.rcss](../assets/ui/connected-shell.rcss). |
| Graph tabs and overlays | [connected-graph-tabs.rml](../assets/ui/connected-graph-tabs.rml) mounts in the header row and [connected-graph-key.rml](../assets/ui/connected-graph-key.rml) mounts in the left cabinet. Use [connected-graph.rcss](../assets/ui/connected-graph.rcss). `View::seriesChoices()` and `View::refreshSeries()` in [connected_graph_series.cpp](../src/app/connected_graph_series.cpp) supply the temporary baskets and key. Use `#map` and its camera transform for regional readings. |

For a regional graph overlay, create an owned child with
`document_->CreateElement("div")` and append it to `element("map")` from the
graph code. Use a scoped ID in `connected-graph.rcss` and the map camera
transform to place the readings. The map's `#markers` has its own render lifecycle.

Each item preserves action boundaries and uses view/layout state only. Check
mouse, keyboard and touch at 1120×640, 640×360 and phone landscape, then run
the connected desktop smokes and compare Android safe-area and landscape
behavior during the integration pass.

## Capture recipe

Run at the pinned source revision with Node, Playwright Chromium, Python
with Pillow, and the configured native toolchain. Capture to a fresh output
directory so previous images cannot satisfy a missing check.

1. Start the browser with `npm ci` and `npm start`. Use the checkout-local
   address printed by the command. Run a clean Playwright context with
   the repo's SwiftShader probe options. Use device scale factor 1 at
   1120×640 and 640×360 use the game's design-space to CSS transform.
   For the Pixel 6 Pro use a 892×412 CSS px context at DPR 3.5. For the 20:9
   phone use 914×412 CSS px at DPR 2.625. Both contexts set `isMobile` and
   `hasTouch` and use touch taps for regional selection. At 412×915 record
   the title and slot menus and the rotation gate when attempting to enter.
   Keep the preview in full graphics where available and identify any
   performance-graphics images.
2. Start seed 1867 through New game → Slot 1 to capture the loading/reveal
   transition and the forecast outcome. Use Return to Present to unlock
   the ordinary atlas, then Save & menu for pause. Use seed 42 for the
   ordinary atlas fixtures. Capture idle, selected
   and pressed states using the map probe's hit targets. Expand the Creep
   readout with its bar. Open Settlement, capture the Overview and
   Demographics tabs and pin a Practice reading. Use Research in the HUD
   and choose an illustrated card before opening its nested rule.
3. For later states, use the setup from
   [the integrated browser test-link probe](../../scripts/agent-test-link-browser-probe.mjs).
   Its packet recipes cover node entry and decisions, staged Shops, Campaign,
   Crossroads, recap, level-up, Commission, heirlooms and terminal outcome.
   Validate the restored view, second and open panel in a fresh tab. For
   Reform use the first available node on the prepared life. For the general
   decision use Training. Public Works stages an eligible offer and records
   the quote before confirmation. To get the founder introduction and
   dossier, open Choose Vassal before selecting a leader, then open a
   candidate's details. For Moon click the compass hub. For graph-key help
   click a key entry, and for tenure focus use a save with a recorded tenure
   and the Focus control. [Navigation probe](../../scripts/navigation-browser-probe.mjs),
   [new-game opening probe](../../scripts/new-game-opening-browser-probe.mjs),
   [run-end probe](../../scripts/game-over-browser-probe.mjs)
4. From the repo root, link the shared `native/.tools` or provision it
   using the native setup. Build with `cmake --preset optimized` and
   `cmake --build --preset optimized` from `native/` after dot-sourcing
   `native/tools/env.ps1` in the build shell.
5. Follow the fixture generator calls in
   [the native verification matrix](../tools/verify-native.ps1). Run
   `native/build/optimized/waffle_native_game.exe --seed 42 --size W H --capture DIR`
   once for the standard flow. Then run it into separate directories with
   `--shell-smoke`, `--chaos-smoke`, `--crest-smoke`,
   `--settlement-smoke --load SETTLEMENT_JSON`, `--life-smoke LIFE_DIR`,
   `--vassal-smoke VASSAL_DIR`, `--research-smoke --load GOLD_JSON`,
   `--time-inspection-smoke --load TIME_JSON` and `--run-smoke`.
   Substitute `--device pixel6pro` or `--device phone20x9` for `--size W H`
   at the two phone presets. `--fit-smoke` audits named checkpoints in
   the scripted run. The verifier runs the fit matrix at both presets
   and 640×360.
   Use `SDL_VIDEODRIVER=dummy` for repeatable Windows readback. The default
   Windows renderer is useful for renderer-specific retries. Both runs
   produce desktop evidence.
   For reproducible terminal cases pass one of the verifier's run-outcome
   fixtures with `--load`. Report dimensions independently from smoke status.
6. Pair matching screens without cropping or resizing, with the browser on
   the left. Put every screen/size in its own PNG with source labels. Label
   an unavailable state with the reason in its pane. Record panel capture
   paths and gaps in the index.

The audit drivers and generated evidence are in `artifacts/n07a/`. From the
repository root, run `native-fixtures.ps1` and `native-captures.ps1` under
that directory, passing the latter a size such as `640x360`. Run
`browser-normal.mjs` and `browser-fixtures.mjs` with Node and the local
preview URL. The fixture driver accepts an optional regular expression to
select cases. `N07A_FULL=1` selects full artwork and `N07A_EXTRAS=1` adds
pointer captures. Run `python artifacts/n07a/make-sheets.py` to generate
`artifacts/n07a/sheets/<width>x<height>/<screen>.png` and the source-path and
gap manifest `artifacts/n07a/sheet-index.json`.

### Evidence limits

The index records the PNG actually used for each runtime and size. The
images compare layout, with fixture details such as region, year and card
varying between runtimes. The 915×412 gameplay images measure the landscape
viewport on Windows and Chromium. Only the phone shell used a mobile,
coarse-pointer Chromium context. There is no physical-device capture.

Browser fixture restores cover later scenes without a full playthrough.
Several full-graphics restores stalled before the panel was ready, so the
index includes performance-graphics captures where those succeeded and
marks the graphics mode in the sheet. The early-loss setup from the existing
browser run-end probe did not produce its expected terminal second on
v1.1.94. The ordinary seed 1867 opening exercises the foreseen dialog, and
the restored run-complete fixture exercises terminal layout. The
native Vassal smoke asserts both level-up and Commission confirmation but
does not take a named frame at either gate. Browser manual Save-to-slot
and native New Game slot selection differ by product flow as described
above. Any remaining single-sided images identify the missing capture.

## N07i overflow audit

Use the phone presets above. The rows below describe ordinary representative
states and the owning scroll surface when content runs beyond one page.
The browser's three exclusive graph tabs were specified for N07g. Its frozen
build still has combinable groups, so compare the corresponding graph group
and regional scope.

| Screen | Browser phone scrolling | Native phone fit |
| --- | --- | --- |
| Atlas and selected-region board | None. Map pans and zooms. A tap opens the local Economy directly. | Atlas, five Practice slots, Structure strip and return control fit. Region labels avoid the reader. The header keeps its time and exit controls separate. |
| Settlement Overview and Demographics | None in the ordinary boards and census. | Board, construction, compact population readings and census fit. Detailed Stock and Moon disclosures use their own reader. |
| Choose Vassal, founder introduction and dossier | None in the candidate trays and standard dossier. | The candidate trays and modal controls fit. |
| Life Map, node entry, choices and recap | Map pans and zooms. Long option details can scroll inside the reading. | Route, entry confirmation, standard choices and recaps fit. The focused option reading, world reading and route inspector can scroll. |
| Shop and Public Works | Offers page independently of the tableau. Long offer and inspection lists are bounded. | The installed board, placement and checkout stay in view. Longer offer and support details scroll within the offer rail. |
| Research Library | Card list scrolls below the fixed filters. | Card list scrolls below the fixed filters. |
| Title, load, save slots, pause and loading | The ordinary title and empty slot book fit. Extra occupied slots and expanded developer or recovery content can exceed the browser menu height. | Title, loading, pause controls and the first slot row fit. The slot list scrolls when it exceeds its page. Back stays fixed. |
| Foreseen extinction and terminal outcome | None in the outcome panel. | Both outcome dialogs fit above the graph in the checked cases. |
| Chaos, Resources and Population graphs | None. The graph opens contextual readings. | Tabs and key fit. Long graph scope names use an ellipsis. |
| The Coming Dark | None in the opening panel. | Summary and the checked reckoning breakdown fit in the atlas. |
| Card inspector and glossary | Long card text, ledgers and definitions scroll where needed. | Contextual reading bodies can scroll. The panel and close control fit. |
| Developer tools | Expanded developer content can exceed the browser menu height. | The starter launcher fits. Linked cases are a variable-length collection. |

The fit smoke checks the fitted bounds of primary panels, text in clipped
containers and fixed captions. It permits scrolling within the slot book,
Research Library card list, Shop offer and recovery rails, card and Settlement readings,
glossary, the focused Life Map option, world and route readers, and long
Relic destination lists during comparison.

At the Pixel preset's 2.455 output pixels per layout dp and 512 PPI,
12–15 dp text has a 1.46–1.83 mm nominal em. The main dock pads are about
9.3 × 11 mm, the HUD rail is about 3.8 mm high, and the Phases target is
about 2.4 mm high. At the generic preset, a 6.5-inch physical display would
give about 1.49–1.86 mm for the same text and 9.4 × 11.3 mm for a dock pad.
The generic preset specifies pixel resolution and OS display scale, so its
physical dimensions depend on the actual panel. [Google Pixel 6 Pro specifications](https://support.google.com/pixelphone/answer/7158570?hl=en-GB)

### Pixel browser text comparison

The seed 42 Central Plains capture at 892 × 412 CSS px and DPR 3.5 had a
892 × 397 CSS px game canvas. Convert the browser's vertical design units
using `397 / 1080 × 3.5`, and native layout dp using the fitted 2.455
px/dp. Both columns use the Pixel's 512 PPI. These are nominal em heights.

| Element | Browser design units after face scaling | Browser mm | Native dp | Native mm |
| --- | ---: | ---: | ---: | ---: |
| Regional food and housing amounts | 24 | 1.532 | 13 | 1.583 |
| Atlas Settlements and Souls numbers | 22 | 1.404 | 15 | 1.827 |
| Regional Practice title | 22.857 | 1.459 | 13 | 1.583 |
| Split Choose Vassal and Settlement captions | up to 26 | 1.659 | 14 | 1.705 |

The browser Practice sample uses the performance-graphics text face. Its
16-unit label is scaled with the 340-unit regional Practice face. The dock
and resource amounts can shrink to fit their specific text, so the table
uses their unshrunk size as a comparison bound. The measured browser
canvas bounds and conversion are recorded in `artifacts/n07i-review/type-metrics.json`.
