#pragma once

#include <array>
#include <string_view>

namespace waffle::connected::layout {

inline constexpr float designWidth = 2424.f;
inline constexpr float designHeight = 1080.f;
// Connected RCSS uses one layout unit for every two browser design units.
inline constexpr float designUnitsPerDp = 2.f;

struct PhonePreset {
    std::string_view name;
    int width, height;
    float displayScale;
    int leftInset{};
};

inline constexpr std::array phonePresets{
    PhonePreset{"pixel6pro", 3120, 1440, 3.5f, 145},
    PhonePreset{"phone20x9", 2400, 1080, 2.625f},
};

inline constexpr float regionalReadingOffset = .29f;

inline constexpr std::array styles{
    "interaction.rcss", "connected-layout.rcss", "connected-stone.rcss", "connected-frame.rcss",
    "connected-settlement.rcss", "connected-vassal.rcss", "connected-cards.rcss",
    "connected-shop.rcss", "connected-shell.rcss", "connected-graph.rcss", "connected-folio.rcss",
};

struct Fragment {
    std::string_view slot, file;
};

inline constexpr std::array fragments{
    Fragment{"settlement", "connected-settlement.rml"},
    Fragment{"life", "connected-life.rml"},
    Fragment{"cards", "connected-cards.rml"},
    Fragment{"shell", "connected-shell.rml"},
    Fragment{"outcome", "connected-outcome.rml"},
    Fragment{"opening", "connected-opening.rml"},
    Fragment{"settlement-overlay", "connected-settlement-overlay.rml"},
    Fragment{"life-overlay", "connected-life-overlay.rml"},
    Fragment{"graph-tabs", "connected-graph-tabs.rml"},
    Fragment{"graph-key", "connected-graph-key.rml"},
};

}
