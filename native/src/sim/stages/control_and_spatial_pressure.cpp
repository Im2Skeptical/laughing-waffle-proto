#include "sim/stages/entries.hpp"
#include "sim/territory/territory.hpp"
#include "sim/territory/detail.hpp"
#include "sim/practice/practice.hpp"
#include "sim/settlement/prelude.hpp"

namespace waffle::sim::stages {

bool regional_influence(RuntimeState& state, StageContext& context)
{
    settlement::set_moon_turn_phase(state, context.lunar);
    practice::activate(state, content::Activation::influence);
    territory::resolve_control(state);
    return true;
}

bool regional_reckoning(RuntimeState& state, StageContext& context)
{
    settlement::set_moon_turn_phase(state, context.lunar);
    practice::activate(state, content::Activation::reckoning);
    if (territory::first_player_site(state)) territory::step_pressure(state);
    else territory::end_run(state, browser::RunEndReason::territorialLoss);
    territory::synchronize_sites(state);
    return true;
}

bool control_and_spatial_pressure(RuntimeState& state, StageContext&)
{
    territory::resolve_control(state);
    territory::step_pressure(state);
    territory::synchronize_sites(state);
    return true;
}

}
