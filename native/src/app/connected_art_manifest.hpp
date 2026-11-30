#pragma once

#include "core/json.hpp"

#include <stdexcept>

namespace waffle::connected {

inline const core::json::Value& artField(const core::json::Value& object, std::string_view name)
{
    if (const auto* value = object.find(name)) return *value;
    throw std::runtime_error("Art manifest is missing " + std::string(name));
}

}
