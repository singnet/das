load("@rules_cc//cc:cc_library.bzl", "cc_library")

package(default_visibility = ["//visibility:public"])

cc_library(
    name = "command_router_lib",
    srcs = [],
    hdrs = [],
    includes = ["."],
    deps = [
        ":bus_command_router_processor",
        ":bus_command_router_proxy",
        ":evolution_metta_parser",
    ],
)

cc_library(
    name = "bus_command_router_proxy",
    srcs = ["BusCommandRouterProxy.cc"],
    hdrs = ["BusCommandRouterProxy.h"],
    includes = ["."],
    deps = [
        "//agents:base_query_proxy",
        "//agents/evolution:query_evolution_proxy",
        "//agents/link_creation_agent:link_creation_proxy",
        "//agents/query_engine:pattern_matching_query_proxy",
        "//service_bus:service_bus_lib",
    ],
)

cc_library(
    name = "evolution_metta_parser",
    srcs = ["EvolutionMettaParser.cc"],
    hdrs = ["EvolutionMettaParser.h"],
    includes = ["."],
    deps = [
        "//agents/query_engine:query_answer",
        "//commons:commons_lib",
        "//commons/atoms:atoms_lib",
        "//metta:metta_parser",
    ],
)

cc_library(
    name = "router_spec",
    srcs = ["RouterSpec.cc"],
    hdrs = ["RouterSpec.h"],
    includes = ["."],
    deps = [
        "@nlohmann_json//:json",
    ],
)

cc_library(
    name = "atom_expression",
    srcs = ["AtomExpression.cc"],
    hdrs = ["AtomExpression.h"],
    includes = ["."],
    deps = [
        "//atomdb",
        "//commons/atoms:atoms_lib",
        "//metta:metta_parser",
    ],
)

cc_library(
    name = "bus_command_router_processor",
    srcs = ["BusCommandRouterProcessor.cc"],
    hdrs = ["BusCommandRouterProcessor.h"],
    includes = ["."],
    deps = [
        ":atom_expression",
        ":bus_command_router_proxy",
        ":evolution_metta_parser",
        ":router_spec",
        "//agents/evolution:query_evolution_proxy",
        "//agents/link_creation_agent:link_creation_proxy",
        "//agents/query_engine:pattern_matching_query_proxy",
        "//agents/query_engine:query_answer",
        "//atomdb:atomdb_singleton",
        "//commons/atoms:atoms_lib",
        "//service_bus:bus_command_processor",
        "//service_bus:service_bus_lib",
        "//service_bus:service_bus_singleton",
        "@nlohmann_json//:json",
    ],
)
