#include "Helper.h"

#include <filesystem>
#include <nlohmann/json.hpp>
#include <sstream>

#include "JsonConfig.h"
#include "JsonConfigParser.h"

using namespace std;
using namespace mains;
using namespace commons;

bool Helper::is_running = true;
// Args names
string Helper::CONFIG = "config";
string Helper::SERVICE = "service";
string Helper::SEED = "seed";
string Helper::CLIENT = "client";
string Helper::ENDPOINT = "endpoint";
string Helper::BUS_ENDPOINT = "bus-endpoint";
string Helper::PORTS_RANGE = "ports-range";
string Helper::ATTENTION_BROKER_ENDPOINT = "attention-broker-endpoint";
string Helper::USE_MORK = "use-mork";
string Helper::ACTION = "action";
string Helper::TOKENS = "tokens";
string Helper::REQUEST = "request";
string Helper::TIMEOUT = "timeout";
string Helper::MAX_ANSWERS = "max-answers";
string Helper::ATTENTION_UPDATE = "attention-update";
string Helper::ATTENTION_CORRELATION = "attention-correlation";
string Helper::REPEAT_COUNT = "repeat-count";
string Helper::CONTEXT = "context";
string Helper::CORRELATION_QUERIES = "correlation-queries";
string Helper::CORRELATION_REPLACEMENTS = "correlation-replacements";
string Helper::CORRELATION_MAPPINGS = "correlation-mappings";
string Helper::FITNESS_FUNCTION_TAG = "fitness-function-tag";
string Helper::POPULATION_SIZE = "population-size";
string Helper::MAX_GENERATIONS = "max-generations";
string Helper::ELITISM_RATE = "elitism-rate";
string Helper::SELECTION_RATE = "selection-rate";
string Helper::TOTAL_ATTENTION_TOKENS = "total-attention-tokens";
string Helper::USE_CONTEXT_CACHE = "use-context-cache";
string Helper::ENFORCE_CACHE_RECREATION = "enforce-cache-recreation";
string Helper::INITIAL_RENT_RATE = "initial-rent-rate";
string Helper::INITIAL_SPREADING_RATE_LOWERBOUND = "initial-spreading-rate-lowerbound";
string Helper::INITIAL_SPREADING_RATE_UPPERBOUND = "initial-spreading-rate-upperbound";
string Helper::DETERMINER_SCHEMA = "determiner-schema";
string Helper::STIMULUS_SCHEMA = "stimulus-schema";
string Helper::POSITIVE_IMPORTANCE_FLAG = "positive-importance-flag";
string Helper::USE_METTA_AS_QUERY_TOKENS = "use-metta-as-query-tokens";
string Helper::UNIQUE_ASSIGNMENT_FLAG = "unique-assignment-flag";
string Helper::POPULATE_METTA_MAPPING = "populate-metta-mapping";
string Helper::QUERY = "query";
string Helper::CMD = "cmd";
string Helper::ARG = "arg";

map<string, string> Helper::arg_to_json_config_key = {
    {"query-engine", "agents.query"},
    {"command-router", "agents.command_router"},
    {"evolution-agent", "agents.evolution"},
    {"link-creation-agent", "agents.link_creation"},
    {"atomdb-broker", "agents.atomdb"},
    {"context-broker", "agents.context"},
    {"attention-broker", "agents.attention"},
    {Helper::ATTENTION_BROKER_ENDPOINT, "agents.attention.endpoint"},
};

string param_key_to_cmd_arg(const string& key) {
    string cmd_key = key;
    replace(cmd_key.begin(), cmd_key.end(), '_', '-');
    return cmd_key;
}

void merge_params(map<string, string>& cmd_args, JsonConfig& params) {
    for (const auto& entry : params.items()) {
        const nlohmann::json& v = entry.value();
        if (v.is_object() || v.is_array()) {
            continue;
        }
        string cmd_key = param_key_to_cmd_arg(entry.key());
        if (cmd_args.find(cmd_key) == cmd_args.end()) {
            if (v.is_string()) {
                cmd_args[cmd_key] = v.get<string>();
            } else if (v.is_boolean()) {
                cmd_args[cmd_key] = v.get<bool>() ? "true" : "false";
            } else {
                cmd_args[cmd_key] = v.dump();
            }
        }
    }
}

void Helper::merge_params_from_config(map<string, string>& cmd_args, JsonConfig& json_config) {
    auto base_query_params = json_config.at_path("agents.base_query.params").get<JsonConfig>();
    merge_params(cmd_args, base_query_params);
    auto query_params = json_config.at_path("agents.query.params").get<JsonConfig>();
    merge_params(cmd_args, query_params);
    auto link_creation_params = json_config.at_path("agents.link_creation.params").get<JsonConfig>();
    merge_params(cmd_args, link_creation_params);
    auto evolution_params = json_config.at_path("agents.evolution.params").get<JsonConfig>();
    merge_params(cmd_args, evolution_params);
    auto context_params = json_config.at_path("agents.context.params").get<JsonConfig>();
    merge_params(cmd_args, context_params);
}

static map<ProcessorType, string> node_service_help = {{ProcessorType::LINK_CREATION_AGENT, string(R"(
Link Creation Agent:
This processor manages link creation requests from the service bus.
Optional arguments:
    - request-interval: Interval between processing requests (default: 5 seconds)
    - thread-count: Number of threads to use for processing (default: 1)
    - default-timeout: Default timeout for link creation requests in seconds (default: 180)
    - buffer-file: Path to the file used for buffering requests (default: "requests_buffer.bin")
    - metta-file-path: Path to the MeTTa file for storing created links (default: "/tmp/metta_links")
    - save-links-to-metta: Whether to save created links to the MeTTa file (default: false)
    - save-links-to-db: Whether to save created links to the database (default: true)
)")},
                                                       {ProcessorType::CONTEXT_BROKER, string(R"(
Context Broker:
This processor handles context management requests from the service bus.
Required arguments:
    - attention-broker-endpoint: The address of the Attention Broker to connect to, in the form "host:port"
)")},
                                                       {ProcessorType::EVOLUTION_AGENT, string(R"(
Evolution Agent:
This processor manages query evolution requests from the service bus.
Required arguments:
    - attention-broker-endpoint: The address of the Attention Broker to connect to, in the form "host:port"
)")},
                                                       {ProcessorType::QUERY_ENGINE, string(R"(
Query Engine:
This processor handles pattern matching query requests from the service bus.
Required arguments:
    - attention-broker-endpoint: The address of the Attention Broker to connect to, in the form "host:port"
)")},
                                                       {ProcessorType::ATOMDB_BROKER, string(R"(
AtomDB Broker:
This processor manages AtomDB broker requests from the service bus.
)")},
                                                       {ProcessorType::COMMAND_ROUTER, string(R"(
Bus Command Router:
Gateway peer that accepts text commands as {COMMAND, ARG} over bus_command_router.
Routes query, evolution, and link creation to other bus agents; add_atom and delete_atom edit the local AtomDB; get/set manage local default parameters.
)")},
                                                       {ProcessorType::UNKNOWN, string(R"(
Usage:
busnode --service=<service> --endpoint=<host:port> --ports-range=<start_port:end_port> [--config=<das.json>] [--bus-endpoint=<bus_host:bus_port>] [--use-mork=true|false]
With --config=das.json, non-query-engine services default --bus-endpoint to agents.query.endpoint (query-engine mesh hub).
)")}};

static map<ProcessorType, string> client_service_help = {{ProcessorType::LINK_CREATION_AGENT, string(R"(
Link Creation Agent Client:
This client sends link creation requests to the Link Creation Agent via the service bus.
It requires the following arguments:
    - request: The link creation request tokens.
 Optional arguments:
    - max-answers: Maximum number of answers to return
    - repeat-count: Number of times to repeat the request (0 for infinite)
    - context: Context for the link creation request
    - attention-update: Whether/how to update STI values through stimuli spreading in the attention broker (0 means no update. See BaseQueryProxy::QUERY_ELEMENTS to see all possible values)
    - attention-correlation: Whether/how to correlate handles in the attention broker (0 means no update. See BaseQueryProxy::QUERY_ELEMENTS to see all possible values)
    - positive-importance-flag: Whether to set positive importance flag (true/false)
    - use-metta-as-query-tokens: Whether to use MeTTa expressions as query tokens (true/false)
)")},
                                                         {ProcessorType::CONTEXT_BROKER, string(R"(
Context Broker Client:
This client sends context management requests to the Context Broker via the service bus.
It requires the following arguments:
    - context: The context in which the query should be evaluated.
    - query: The query to be processed.
    - determiner-schema: The determiner schema for the query, ex: "C1:C2,C3:C4".
    - stimulus-schema: The stimulus schema for the query, ex: "S1,S2,S3".
 Optional arguments:
    - use-context-cache: Whether to use the context cache (true/false)
    - enforce-cache-recreation: Whether to enforce cache recreation (true/false)
    - initial-rent-rate: The initial rent rate for the context
    - initial-spreading-rate-lowerbound: The initial spreading rate lower bound
    - initial-spreading-rate-upperbound: The initial spreading rate upper bound
)")},
                                                         {ProcessorType::EVOLUTION_AGENT, string(R"(
Evolution Agent Client:
This client sends query evolution requests to the Evolution Agent via the service bus.
It requires the following arguments:
    - query: The query to be processed.
    - correlation-queries: The correlation queries associated with the evolution request.
        Example format: "query1,query2,query3"
    - correlation-replacements: The correlation replacements for the evolution request.
        Example format: "C1:S1,C2:S2;C3:S3,C4:S4"
    - correlation-mappings: The correlation mappings for the evolution request.
        Example format: "C1:S1,C2:S2"
    - context: The context in which the evolution should be evaluated.
    - fitness-function-tag: The fitness function tag to be used.
)")},
                                                         {ProcessorType::QUERY_ENGINE, string(R"(
Query Engine Client:
This client sends pattern matching query requests to the Query Engine via the service bus.
It requires the following arguments:
    - query: The query to be processed.
    - context: The context in which the query should be evaluated.
 Optional arguments:
    - unique-assignment-flag: Whether to enforce unique assignments (true/false)
    - attention-update: Whether/how to update STI values through stimuli spreading in the attention broker (0 means no update. See BaseQueryProxy::QUERY_ELEMENTS to see all possible values)
    - attention-correlation: Whether/how to correlate handles in the attention broker (0 means no update. See BaseQueryProxy::QUERY_ELEMENTS to see all possible values)
    - max-answers: Maximum number of answers to return
    - use-link-template-cache: Whether to use link template cache (true/false)
    - populate-metta-mapping: Whether to populate MeTTa mapping (true/false)
    - use-metta-as-query-tokens: Whether to use MeTTa expressions as query tokens (true/false)
    - positive-importance-flag: Whether to set positive importance flag (true/false)
)")},
                                                         {ProcessorType::ATOMDB_BROKER, string(R"(
AtomDB Broker Client:
This client interacts with the AtomDB Broker via the service bus.
 It requires the following arguments:
    - action: The action to be performed, supported actions: (add_atoms).
    - tokens: The tokens associated with the action.
 Optional arguments:
    - use-mork: Whether to use MorkDB as the backend (true/false)
)")},
                                                         {ProcessorType::COMMAND_ROUTER, string(R"help(
Bus Command Router Client:
Sends {COMMAND, ARG} to the Bus Command Router peer via command_router.

Required arguments:
    - cmd: Router command (get, set, query, evolution, link_creation, add_atom, delete_atom)
    - arg: Router argument; format depends on cmd:

        get  ARG: 'params'
            Returns the per-peer router parameters as 'key: value' lines.

        set  ARG: 'param <key> <value>'
            Updates an existing router parameter; raises an error if the key
            is unknown or the value does not match the current type.

        query  ARG: a MeTTa query S-expression (use % for variables).
            Example: '(Contains (Sentence "ede ebe ...") (Word %W))'

        evolution  ARG: a labeled MeTTa list with these clauses:
            (q | query)                  required: MeTTa query S-expression
            (ff | fitness-function-tag)  required: fitness function tag
            (cq | correlation-queries)   list of MeTTa query S-expressions
            (cr | correlation-replacements) strict 3-level form
            (cm | correlation-mappings)     strict 3-level form

            cr/cm bodies must be (((X Y) ...) ...): a list of groups,
            each group a list of (X Y) pairs (one pair per group needs
            triple-wrapping, e.g. (cr (((p1 s1))))).

            Example:
            ((q (Contains %sentence1 (Word "bbb")))
             (ff count_letter)
             (cq ((Contains %placeholder1 %word1)))
             (cr (((placeholder1 sentence1))))
             (cm (((sentence1 word1)))))

        link_creation  ARG: a labeled MeTTa list with these clauses:
            (q | query)                 required: MeTTa query or quoted LINK_TEMPLATE tokens
            (lc | link-creator-tag)     required: link creator tag (e.g. and_two_predicates)

            A MeTTa query is one expression. Set this before the command:
            --cmd=set --arg='param use_metta_as_query_tokens true'
            A quoted LINK_TEMPLATE query keeps the flag false.

            Example:
            ((q (and (Concept %C1) (Concept %C2)))
             (lc and_two_predicates))

        add_atom  ARG: a JSON object.
            node: {"atom_type":"Symbol","name":"\"human\""}
            link: {"atom_type":"Expression","targets":["<handle>",{"atom_type":"Symbol","name":"\"human\""}]}
            metta: {"metta":"(Similarity \"human\" \"monkey\")"}
            Use name for a node or targets for a link, not both.
            Each target is a handle or a nested node/link object (same shape, any depth).
            metta cannot be combined with name, targets or atom_type.
            Optional is_toplevel must be a bool and is stored on the atom
            (default true for a root link or MeTTa expression, false for a node
            or a nested target).
            Any other field is stored as a custom attribute of that atom
            (the expression atom, for MeTTa).
            Callers cannot set metta_expression. The MeTTa path fills it in.
            A MeTTa expression is inserted with the Symbol nodes it mentions.
            The reply is the new atom handle (the expression, for MeTTa).

        delete_atom  ARG: {"handle":"<handle>","delete_link_targets":false}
            or {"metta":"(Similarity \"human\" \"monkey\")"}
            MeTTa deletes that expression, not the Symbol nodes inside it,
            unless delete_link_targets is true.
            The reply is "deleted" or "not_found".

        Context for query/evolution/link_creation is taken from router params
        (set it once via: --cmd=set --arg='param context <name>').

 Optional arguments:
    - bus-endpoint: Overrides agents.router.endpoint from das.json (router listen address)
)help")},
                                                         {ProcessorType::UNKNOWN, string(R"(
Usage:
busclient --client=<name> [--config=<das.json>] [--endpoint=<this_client_host:port>] [--bus-endpoint=<remote_agent_host:port>] [--ports-range=<start_port:end_port>] [--use-mork=true|false]
Defaults load config/das.json (schema 1.0): client.endpoint and client.ports_range for this client; agents.<name>.endpoint for --bus-endpoint when --client is set; optional attention-broker-endpoint from agents.attention.endpoint; scalar params.* merged into CLI args. Command-line arguments always win.
        )")}};

static map<string, ProcessorType> string_to_processor_type = {
    {"link-creation-agent", ProcessorType::LINK_CREATION_AGENT},
    {"context-broker", ProcessorType::CONTEXT_BROKER},
    {"evolution-agent", ProcessorType::EVOLUTION_AGENT},
    {"query-engine", ProcessorType::QUERY_ENGINE},
    {"atomdb-broker", ProcessorType::ATOMDB_BROKER},
    {"command-router", ProcessorType::COMMAND_ROUTER}};

string Helper::help(const ProcessorType& processor_type, ServiceCallerType caller_type) {
    string usage;
    if (caller_type == ServiceCallerType::CLIENT) {
        usage = client_service_help[ProcessorType::UNKNOWN];
    } else {
        usage = node_service_help[ProcessorType::UNKNOWN];
    }
    switch (processor_type) {
        case ProcessorType::LINK_CREATION_AGENT:
            if (caller_type == ServiceCallerType::CLIENT) {
                return usage + client_service_help[ProcessorType::LINK_CREATION_AGENT];
            } else {
                return usage + node_service_help[ProcessorType::LINK_CREATION_AGENT];
            }
        case ProcessorType::CONTEXT_BROKER:
            if (caller_type == ServiceCallerType::CLIENT) {
                return usage + client_service_help[ProcessorType::CONTEXT_BROKER];
            } else {
                return usage + node_service_help[ProcessorType::CONTEXT_BROKER];
            }
        case ProcessorType::EVOLUTION_AGENT:
            if (caller_type == ServiceCallerType::CLIENT) {
                return usage + client_service_help[ProcessorType::EVOLUTION_AGENT];
            } else {
                return usage + node_service_help[ProcessorType::EVOLUTION_AGENT];
            }
        case ProcessorType::QUERY_ENGINE:
            if (caller_type == ServiceCallerType::CLIENT) {
                return usage + client_service_help[ProcessorType::QUERY_ENGINE];
            } else {
                return usage + node_service_help[ProcessorType::QUERY_ENGINE];
            }
        case ProcessorType::ATOMDB_BROKER:
            if (caller_type == ServiceCallerType::CLIENT) {
                return usage + client_service_help[ProcessorType::ATOMDB_BROKER];
            } else {
                return usage + node_service_help[ProcessorType::ATOMDB_BROKER];
            }
        case ProcessorType::COMMAND_ROUTER:
            if (caller_type == ServiceCallerType::CLIENT) {
                return usage + client_service_help[ProcessorType::COMMAND_ROUTER];
            } else {
                return usage + node_service_help[ProcessorType::COMMAND_ROUTER];
            }
        default:
            vector<string> avaiable_services;
            for (const auto& service : string_to_processor_type) {
                avaiable_services.push_back(" - " + service.first);
            }
            return string(usage) + string("\nAvaiable services:\n") +
                   Utils::join(avaiable_services, '\n');
    }
}

vector<string> Helper::get_required_arguments(const string& processor_type,
                                              ServiceCallerType caller_type) {
    ProcessorType p_type = processor_type_from_string(processor_type);
    switch (p_type) {
        case ProcessorType::LINK_CREATION_AGENT:
            if (caller_type == ServiceCallerType::CLIENT) {
                return {REQUEST};
            } else {
                return {};
            }
        case ProcessorType::CONTEXT_BROKER:
            if (caller_type == ServiceCallerType::CLIENT) {
                return {CONTEXT, QUERY, DETERMINER_SCHEMA, STIMULUS_SCHEMA};
            } else {
                return {ATTENTION_BROKER_ENDPOINT};
            }
        case ProcessorType::EVOLUTION_AGENT:
            if (caller_type == ServiceCallerType::CLIENT) {
                return {QUERY,
                        CORRELATION_QUERIES,
                        CORRELATION_REPLACEMENTS,
                        CORRELATION_MAPPINGS,
                        CONTEXT,
                        FITNESS_FUNCTION_TAG};
            } else {
                return {ATTENTION_BROKER_ENDPOINT};
            }
        case ProcessorType::QUERY_ENGINE:
            if (caller_type == ServiceCallerType::CLIENT) {
                return {QUERY, CONTEXT};
            } else {
                return {ATTENTION_BROKER_ENDPOINT};
            }
        case ProcessorType::ATOMDB_BROKER:
            if (caller_type == ServiceCallerType::CLIENT) {
                return {ACTION, TOKENS};
            } else {
                return {};
            }
        case ProcessorType::COMMAND_ROUTER:
            if (caller_type == ServiceCallerType::CLIENT) {
                return {CMD, ARG};
            } else {
                return {};
            }
        default:
            return {};
    }
}

ProcessorType Helper::processor_type_from_string(const string& type_str) {
    if (string_to_processor_type.find(type_str) != string_to_processor_type.end()) {
        return string_to_processor_type[type_str];
    } else {
        return ProcessorType::UNKNOWN;
    }
}
