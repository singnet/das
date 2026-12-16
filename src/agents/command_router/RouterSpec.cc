#include "RouterSpec.h"

#include <cstdint>
#include <limits>

using namespace std;
using namespace command_router;

namespace {

bool is_nonempty_string(const nlohmann::json& value) {
    return value.is_string() && !value.get_ref<const string&>().empty();
}

bool validate_custom_attribute_value(const nlohmann::json& value,
                                     const string& path,
                                     string& error_message) {
    if (value.is_string() || value.is_boolean() || value.is_number_float()) {
        return true;
    }
    if (value.is_number_unsigned()) {
        const uint64_t number = value.get<uint64_t>();
        if (number > static_cast<uint64_t>(numeric_limits<long>::max())) {
            error_message = path + " exceeds the range of a long";
            return false;
        }
        return true;
    }
    if (value.is_number_integer()) {
        return true;
    }
    error_message = path + " must be a string, number or bool";
    return false;
}

}  // namespace

bool command_router::validate_add_atom_spec(const nlohmann::json& spec,
                                            const string& path,
                                            string& error_message) {
    if (!spec.is_object()) {
        error_message = path + " must be an object";
        return false;
    }

    if (spec.contains("metta")) {
        for (const auto& field : spec.items()) {
            const string& key = field.key();
            const nlohmann::json& value = field.value();
            const string field_path = path + "." + key;

            if (key == "metta") {
                if (!is_nonempty_string(value)) {
                    error_message = field_path + " must be a non-empty string";
                    return false;
                }
            } else if (key == "name" || key == "targets" || key == "atom_type") {
                error_message = path + ".metta cannot be combined with name, targets or atom_type";
                return false;
            } else if (key == "is_toplevel") {
                if (!value.is_boolean()) {
                    error_message = field_path + " must be a bool";
                    return false;
                }
            } else if (key == "metta_expression") {
                error_message = field_path + " cannot be set by the caller";
                return false;
            } else if (!validate_custom_attribute_value(value, field_path, error_message)) {
                return false;
            }
        }
        return true;
    }

    bool has_atom_type = false;
    bool has_name = false;
    bool has_targets = false;

    for (const auto& field : spec.items()) {
        const string& key = field.key();
        const nlohmann::json& value = field.value();
        const string field_path = path + "." + key;

        if (key == "atom_type") {
            has_atom_type = true;
            if (!is_nonempty_string(value)) {
                error_message = field_path + " must be a non-empty string";
                return false;
            }
        } else if (key == "is_toplevel") {
            if (!value.is_boolean()) {
                error_message = field_path + " must be a bool";
                return false;
            }
        } else if (key == "name") {
            has_name = true;
            if (!is_nonempty_string(value)) {
                error_message = field_path + " must be a non-empty string";
                return false;
            }
        } else if (key == "targets") {
            has_targets = true;
            if (!value.is_array() || value.empty()) {
                error_message = field_path + " must be a non-empty array of handles or atoms";
                return false;
            }
            for (const auto& target : value) {
                if (target.is_string()) {
                    if (target.get_ref<const string&>().empty()) {
                        error_message =
                            field_path + " entries must be non-empty handles or atom objects";
                        return false;
                    }
                } else if (target.is_object()) {
                    if (!validate_add_atom_spec(target, field_path, error_message)) {
                        return false;
                    }
                } else {
                    error_message = field_path + " entries must be non-empty handles or atom objects";
                    return false;
                }
            }
        } else if (key == "metta_expression") {
            error_message = field_path + " cannot be set by the caller";
            return false;
        } else if (!validate_custom_attribute_value(value, field_path, error_message)) {
            return false;
        }
    }

    if (!has_atom_type) {
        error_message = path + ".atom_type must be a non-empty string";
        return false;
    }
    if (has_name && has_targets) {
        error_message = path + " cannot combine name and targets";
        return false;
    }
    if (!has_name && !has_targets) {
        error_message = path + " requires either name (for node) or targets (for link)";
        return false;
    }
    return true;
}
