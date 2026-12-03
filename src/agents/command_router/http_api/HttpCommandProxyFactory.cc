#include "HttpCommandProxyFactory.h"

#include <vector>

#include "BaseQueryProxy.h"
#include "EvolutionMettaParser.h"
#include "ProxyParametersFromJson.h"
#include "Utils.h"

using namespace command_router;
using namespace commons;

namespace {

string quote_metta_token(const string& value) {
    string escaped;
    escaped.reserve(value.size() + 2);
    for (char c : value) {
        if (c == '\\' || c == '"') {
            escaped.push_back('\\');
        }
        escaped.push_back(c);
    }
    return "\"" + escaped + "\"";
}

// Evolution query objects carry an explicit syntax. "metta" is one S-expression;
// "link_template" is a space-separated LINK_TEMPLATE token stream.
bool read_query_syntax(const json& object, const string& path, bool& use_metta, string& error_message) {
    if (!object.is_object()) {
        error_message = path + " must be an object";
        return false;
    }
    if (!object.contains("syntax") || !object["syntax"].is_string()) {
        error_message = path + ".syntax must be \"metta\" or \"link_template\"";
        return false;
    }
    const string& syntax = object["syntax"].get_ref<const string&>();
    if (syntax == "metta") {
        use_metta = true;
        return true;
    }
    if (syntax == "link_template") {
        use_metta = false;
        return true;
    }
    error_message = path + ".syntax must be \"metta\" or \"link_template\"";
    return false;
}

bool parse_query_tokens_object(
    const json& object, const string& path, bool use_metta, string& expression, string& error_message) {
    if (!object.is_object()) {
        error_message = path + " must be an object";
        return false;
    }
    if (!object.contains("tokens") || !object["tokens"].is_array() || object["tokens"].empty()) {
        error_message = path + ".tokens must be a non-empty array";
        return false;
    }

    vector<string> tokens;
    tokens.reserve(object["tokens"].size());
    for (const auto& token : object["tokens"]) {
        if (!token.is_string() || token.get_ref<const string&>().empty()) {
            error_message = path + ".tokens entries must be non-empty strings";
            return false;
        }
        tokens.push_back(token.get<string>());
    }

    expression = Utils::join(tokens, ' ');
    if (use_metta) {
        expression = normalize_metta_percent_variables(expression);
    }
    return true;
}

bool parse_query_arg(const json& params, bool use_metta, string& query_arg, string& error_message) {
    if (!params.contains("query")) {
        error_message = "params.query must be an object";
        return false;
    }
    return parse_query_tokens_object(
        params["query"], "params.query", use_metta, query_arg, error_message);
}

bool parse_pair_groups(const json& groups_json, const string& path, string& out, string& error_message) {
    if (!groups_json.is_array()) {
        error_message = path + " must be an array of pair-groups";
        return false;
    }

    out = "(";
    for (size_t g = 0; g < groups_json.size(); ++g) {
        const json& group = groups_json[g];
        if (!group.is_array()) {
            error_message = path + "[" + std::to_string(g) + "] must be an array of pairs";
            return false;
        }
        out += "(";
        for (size_t p = 0; p < group.size(); ++p) {
            const json& pair = group[p];
            if (!pair.is_array() || pair.size() != 2 || !pair[0].is_string() || !pair[1].is_string()) {
                error_message = path + "[" + std::to_string(g) + "][" + std::to_string(p) +
                                "] must be a [string, string] pair";
                return false;
            }
            if (pair[0].get_ref<const string&>().empty() || pair[1].get_ref<const string&>().empty()) {
                error_message = path + " pair entries must be non-empty strings";
                return false;
            }
            out += "(" + quote_metta_token(pair[0].get<string>()) + " " +
                   quote_metta_token(pair[1].get<string>()) + ")";
            if (p + 1 < group.size()) {
                out += " ";
            }
        }
        out += ")";
        if (g + 1 < groups_json.size()) {
            out += " ";
        }
    }
    out += ")";
    return true;
}

bool parse_evolution_arg(const json& params,
                         bool& use_metta,
                         string& evolution_arg,
                         string& error_message) {
    if (!params.contains("evolution") || !params["evolution"].is_object()) {
        error_message = "params.evolution must be an object";
        return false;
    }

    const json& evolution = params["evolution"];

    string query_expr;
    if (!evolution.contains("query")) {
        error_message = "params.evolution.query must be an object";
        return false;
    }
    if (!read_query_syntax(evolution["query"], "params.evolution.query", use_metta, error_message)) {
        return false;
    }
    if (!parse_query_tokens_object(
            evolution["query"], "params.evolution.query", use_metta, query_expr, error_message)) {
        return false;
    }

    if (!evolution.contains("fitness_function_tag") || !evolution["fitness_function_tag"].is_string() ||
        evolution["fitness_function_tag"].get_ref<const string&>().empty()) {
        error_message = "params.evolution.fitness_function_tag must be a non-empty string";
        return false;
    }
    const string fitness_tag = evolution["fitness_function_tag"].get<string>();
    // The tag is concatenated raw into the MeTTa ARG as (ff <tag>); delimiters would
    // change the parsed structure or break registry lookup.
    if (fitness_tag.find_first_of(" \t\r\n()\"") != string::npos) {
        error_message =
            "params.evolution.fitness_function_tag must not contain whitespace, parentheses,"
            " or quotes";
        return false;
    }

    const string query_body = use_metta ? query_expr : quote_metta_token(query_expr);
    string arg = "((query " + query_body + ") (ff " + fitness_tag + ")";

    if (evolution.contains("correlation_queries")) {
        if (!evolution["correlation_queries"].is_array()) {
            error_message = "params.evolution.correlation_queries must be an array";
            return false;
        }
        arg += " (cq (";
        const auto& cq = evolution["correlation_queries"];
        for (size_t i = 0; i < cq.size(); ++i) {
            const string cq_path = "params.evolution.correlation_queries[" + std::to_string(i) + "]";
            bool cq_metta = false;
            if (!read_query_syntax(cq[i], cq_path, cq_metta, error_message)) {
                return false;
            }
            if (cq_metta != use_metta) {
                error_message = cq_path + ".syntax must match params.evolution.query.syntax";
                return false;
            }
            string cq_expr;
            if (!parse_query_tokens_object(cq[i], cq_path, use_metta, cq_expr, error_message)) {
                return false;
            }
            arg += use_metta ? cq_expr : quote_metta_token(cq_expr);
            if (i + 1 < cq.size()) {
                arg += " ";
            }
        }
        arg += "))";
    }

    if (evolution.contains("correlation_replacements")) {
        string cr_body;
        if (!parse_pair_groups(evolution["correlation_replacements"],
                               "params.evolution.correlation_replacements",
                               cr_body,
                               error_message)) {
            return false;
        }
        arg += " (cr " + cr_body + ")";
    }

    if (evolution.contains("correlation_mappings")) {
        string cm_body;
        if (!parse_pair_groups(evolution["correlation_mappings"],
                               "params.evolution.correlation_mappings",
                               cm_body,
                               error_message)) {
            return false;
        }
        arg += " (cm " + cm_body + ")";
    }

    arg += ")";
    evolution_arg = arg;
    return true;
}

bool parse_link_creation_arg(const json& params,
                             bool& use_metta,
                             string& link_creation_arg,
                             string& error_message) {
    if (!params.contains("link_creation") || !params["link_creation"].is_object()) {
        error_message = "params.link_creation must be an object";
        return false;
    }

    const json& link_creation = params["link_creation"];
    if (!link_creation.contains("query")) {
        error_message = "params.link_creation.query must be an object";
        return false;
    }
    if (!read_query_syntax(
            link_creation["query"], "params.link_creation.query", use_metta, error_message)) {
        return false;
    }

    string query_expr;
    if (!parse_query_tokens_object(link_creation["query"],
                                   "params.link_creation.query",
                                   use_metta,
                                   query_expr,
                                   error_message)) {
        return false;
    }

    if (!link_creation.contains("link_creator_tag") || !link_creation["link_creator_tag"].is_string() ||
        link_creation["link_creator_tag"].get_ref<const string&>().empty()) {
        error_message = "params.link_creation.link_creator_tag must be a non-empty string";
        return false;
    }
    const string tag = link_creation["link_creator_tag"].get<string>();
    // The tag is concatenated raw into the MeTTa ARG as (lc <tag>).
    if (tag.find_first_of(" \t\r\n()\"") != string::npos) {
        error_message =
            "params.link_creation.link_creator_tag must not contain whitespace, parentheses,"
            " or quotes";
        return false;
    }

    const string query_body = use_metta ? query_expr : quote_metta_token(query_expr);
    link_creation_arg = "((query " + query_body + ") (lc " + tag + "))";
    LinkCreationMettaArgs parsed;
    if (!try_parse_link_creation_metta_arg(link_creation_arg, parsed)) {
        error_message = "params.link_creation.query must be a single expression";
        return false;
    }
    return true;
}

bool require_nonempty_string(
    const json& object, const string& key, const string& path, string& out, string& error_message) {
    if (!object.contains(key) || !object[key].is_string() ||
        object[key].get_ref<const string&>().empty()) {
        error_message = path + " must be a non-empty string";
        return false;
    }
    out = object[key].get<string>();
    return true;
}

bool validate_add_atom_spec(const json& spec, const string& path, string& error_message) {
    if (!spec.is_object()) {
        error_message = path + " must be an object";
        return false;
    }

    const bool has_name = spec.contains("name");
    const bool has_targets = spec.contains("targets");

    if (spec.contains("metta")) {
        if (has_name || has_targets) {
            error_message = path + ".metta cannot be combined with name or targets";
            return false;
        }
        if (!spec["metta"].is_string() || spec["metta"].get_ref<const string&>().empty()) {
            error_message = path + ".metta must be a non-empty string";
            return false;
        }
    } else {
        if (!spec.contains("atom_type") || !spec["atom_type"].is_string() ||
            spec["atom_type"].get_ref<const string&>().empty()) {
            error_message = path + ".atom_type must be a non-empty string";
            return false;
        }
        if (spec.contains("is_toplevel") && !spec["is_toplevel"].is_boolean()) {
            error_message = path + ".is_toplevel must be a bool";
            return false;
        }
        if (has_name && has_targets) {
            error_message = path + " cannot combine name and targets";
            return false;
        }
        if (has_name) {
            if (!spec["name"].is_string() || spec["name"].get_ref<const string&>().empty()) {
                error_message = path + ".name must be a non-empty string";
                return false;
            }
        } else {
            if (!has_targets || !spec["targets"].is_array() || spec["targets"].empty()) {
                error_message = has_targets
                                    ? path + ".targets must be a non-empty array of handles or atoms"
                                    : path + " requires either name (for node) or targets (for link)";
                return false;
            }
            for (const auto& target : spec["targets"]) {
                if (target.is_string()) {
                    if (target.get_ref<const string&>().empty()) {
                        error_message =
                            path + ".targets entries must be non-empty handles or atom objects";
                        return false;
                    }
                } else if (target.is_object()) {
                    if (!validate_add_atom_spec(target, path + ".targets", error_message)) {
                        return false;
                    }
                } else {
                    error_message = path + ".targets entries must be non-empty handles or atom objects";
                    return false;
                }
            }
        }
    }

    return true;
}

bool parse_add_atom_arg(const json& params, string& add_atom_arg, string& error_message) {
    if (!params.contains("add_atom") || !params["add_atom"].is_object()) {
        error_message = "params.add_atom must be an object";
        return false;
    }
    if (!validate_add_atom_spec(params["add_atom"], "params.add_atom", error_message)) {
        return false;
    }
    add_atom_arg = params["add_atom"].dump();
    return true;
}

bool parse_delete_atom_arg(const json& params, string& delete_atom_arg, string& error_message) {
    if (!params.contains("delete_atom") || !params["delete_atom"].is_object()) {
        error_message = "params.delete_atom must be an object";
        return false;
    }
    const json& spec_in = params["delete_atom"];
    if (spec_in.contains("metta") && spec_in.contains("handle")) {
        error_message = "params.delete_atom.metta cannot be combined with handle";
        return false;
    }
    json spec = json::object();
    if (spec_in.contains("metta")) {
        string metta;
        if (!require_nonempty_string(
                spec_in, "metta", "params.delete_atom.metta", metta, error_message)) {
            return false;
        }
        spec["metta"] = metta;
    } else {
        string handle;
        if (!require_nonempty_string(
                spec_in, "handle", "params.delete_atom.handle", handle, error_message)) {
            return false;
        }
        spec["handle"] = handle;
    }
    if (spec_in.contains("delete_link_targets") && !spec_in["delete_link_targets"].is_boolean()) {
        error_message = "params.delete_atom.delete_link_targets must be a bool";
        return false;
    }
    if (spec_in.contains("delete_link_targets")) {
        spec["delete_link_targets"] = spec_in["delete_link_targets"].get<bool>();
    }
    delete_atom_arg = spec.dump();
    return true;
}

}  // namespace

shared_ptr<BusCommandRouterProxy> HttpCommandProxyFactory::create(const string& command,
                                                                  const json& params,
                                                                  string& error_message) {
    if (!params.is_object()) {
        error_message = "params must be an object";
        return nullptr;
    }

    auto proxy = make_shared<BusCommandRouterProxy>(command, "");
    if (!ProxyParametersFromJson::set(proxy->parameters, params, command, error_message)) {
        return nullptr;
    }
    const bool use_metta = proxy->parameters.get<bool>(BaseQueryProxy::USE_METTA_AS_QUERY_TOKENS);

    string arg;
    if (command == QUERY) {
        if (!parse_query_arg(params, use_metta, arg, error_message)) {
            return nullptr;
        }
    } else if (command == EVOLUTION) {
        bool evolution_metta = false;
        if (!parse_evolution_arg(params, evolution_metta, arg, error_message)) {
            return nullptr;
        }
        if (params.contains(BaseQueryProxy::USE_METTA_AS_QUERY_TOKENS) && use_metta != evolution_metta) {
            error_message = "use_metta_as_query_tokens does not match params.evolution.query.syntax";
            return nullptr;
        }
        proxy->parameters[BaseQueryProxy::USE_METTA_AS_QUERY_TOKENS] = evolution_metta;
    } else if (command == LINK_CREATION) {
        bool link_creation_metta = false;
        if (!parse_link_creation_arg(params, link_creation_metta, arg, error_message)) {
            return nullptr;
        }
        if (params.contains(BaseQueryProxy::USE_METTA_AS_QUERY_TOKENS) &&
            use_metta != link_creation_metta) {
            error_message = "use_metta_as_query_tokens does not match params.link_creation.query.syntax";
            return nullptr;
        }
        proxy->parameters[BaseQueryProxy::USE_METTA_AS_QUERY_TOKENS] = link_creation_metta;
    } else if (command == ADD_ATOM) {
        if (!parse_add_atom_arg(params, arg, error_message)) {
            return nullptr;
        }
    } else if (command == DELETE_ATOM) {
        if (!parse_delete_atom_arg(params, arg, error_message)) {
            return nullptr;
        }
    } else {
        error_message = "Unsupported command: " + command;
        return nullptr;
    }

    proxy->args = {command, arg};
    return proxy;
}
