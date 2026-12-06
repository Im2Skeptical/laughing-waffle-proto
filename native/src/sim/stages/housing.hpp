#pragma once

namespace waffle::sim {

struct RuntimeState;
namespace runtime { struct Site; }

namespace stages {

void prepare_housing(RuntimeState& state);
double housing_capacity(const RuntimeState& state, const runtime::Site& site);

}
}
