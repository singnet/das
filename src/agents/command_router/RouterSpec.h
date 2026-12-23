#pragma once

#include <string>

#include "nlohmann/json.hpp"

namespace command_router {

/**
 * JSON checks for router commands.
 * On failure, error_message describes the first problem.
 */
bool validate_add_atom_spec(const nlohmann::json& spec,
                            const std::string& path,
                            std::string& error_message);

}  // namespace command_router
