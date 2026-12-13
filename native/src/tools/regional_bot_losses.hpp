#pragma once

#include "sim/settlement/population.hpp"

namespace waffle::tools {

class HoldingLosses {
public:
    explicit HoldingLosses(const sim::RuntimeState& state);
    void sample();
    static void population_changed(void* context, sim::runtime::SiteId site,
                                   sim::settlement::PopulationCause cause);
    core::json::Value::Array records;

private:
    struct Population {
        double loyal{}, total{};
        double share() const { return total ? loyal / total : 0; }
    };
    struct Change {
        double loyal{}, population{}, sharePoints{};
        unsigned events{};
    };
    struct Holding {
        sim::runtime::SiteId site;
        Population last, peak;
        double peakSecond{};
        std::array<Change, 10> changes{};
        bool active{};
    };
    Population population(sim::runtime::SiteId id) const;
    void update(Holding& holding, sim::settlement::PopulationCause cause);
    void lost(const Holding& holding, const sim::runtime::Site& site, std::string_view reason);
    const sim::RuntimeState& state;
    std::vector<Holding> holdings;
};

}
