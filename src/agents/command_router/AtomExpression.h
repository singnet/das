#pragma once

#include <string>

#include "AtomDB.h"
#include "Properties.h"

namespace command_router {

/**
 * Insert the atoms of a MeTTa expression. Returns the root atom handle.
 * is_toplevel is applied to that root. Nested atoms keep the flags the parser assigned.
 */
std::string add_metta_expression(atomdb::AtomDB& db,
                                 const std::string& expression,
                                 const commons::Properties& custom_attributes = {},
                                 bool is_toplevel = true);

/** Handle of the top-level atom a MeTTa expression names. Does not write to AtomDB. */
std::string metta_expression_root_handle(const std::string& expression);

}  // namespace command_router
