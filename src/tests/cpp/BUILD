load("@rules_cc//cc:cc_library.bzl", "cc_library")
load("@rules_cc//cc:cc_test.bzl", "cc_test")
load("@rules_cc//cc:defs.bzl", "cc_binary", "cc_shared_library")

package(default_visibility = ["//visibility:public"])

# Test environment library
cc_library(
    name = "test_environment_lib",
    srcs = [
        "test_environment.cc",
        "test_environment.h",
    ],
    hdrs = ["test_environment.h"],
    deps = [
        "//atomdb:atomdb_singleton",
        "//commons:commons_lib",
        "//commons/atoms:atoms_lib",
        "//service_bus:service_bus_lib",
        "@com_github_google_googletest//:gtest",
    ],
)

cc_test(
    name = "shared_queue_test",
    size = "small",
    srcs = ["shared_queue_test.cc"],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkstatic = 1,
    deps = [
        "//attention_broker:attention_broker_lib",
        "@com_github_google_googletest//:gtest_main",
        "@com_github_singnet_das_proto//:attention_broker_cc_grpc",
        "@grpc//:grpc++",
        "@grpc//:grpc++_reflection",
        "@mbedtls",
    ],
)

cc_test(
    name = "request_selector_test",
    size = "small",
    srcs = ["request_selector_test.cc"],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkstatic = 1,
    deps = [
        "//attention_broker:attention_broker_lib",
        "@com_github_google_googletest//:gtest",
        "@com_github_singnet_das_proto//:attention_broker_cc_grpc",
        "@grpc//:grpc++",
        "@grpc//:grpc++_reflection",
        "@mbedtls",
    ],
)

cc_test(
    name = "attention_broker_test",
    size = "small",
    srcs = [
        "attention_broker_test.cc",
        "test_utils.cc",
        "test_utils.h",
    ],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkstatic = 1,
    deps = [
        "//attention_broker:attention_broker_lib",
        "//commons:commons_lib",
        "@com_github_google_googletest//:gtest_main",
        "@com_github_singnet_das_proto//:attention_broker_cc_grpc",
        "@grpc//:grpc++",
        "@grpc//:grpc++_reflection",
        "@mbedtls",
    ],
)

cc_test(
    name = "worker_threads_test",
    size = "small",
    srcs = [
        "test_utils.cc",
        "test_utils.h",
        "worker_threads_test.cc",
    ],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkstatic = 1,
    deps = [
        "//attention_broker:attention_broker_lib",
        "@com_github_google_googletest//:gtest_main",
        "@com_github_singnet_das_proto//:attention_broker_cc_grpc",
        "@grpc//:grpc++",
        "@grpc//:grpc++_reflection",
        "@mbedtls",
    ],
)

cc_test(
    name = "handle_trie_test",
    size = "medium",
    srcs = [
        "handle_trie_test.cc",
        "test_utils.cc",
        "test_utils.h",
    ],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkstatic = 1,
    deps = [
        "//attention_broker:attention_broker_lib",
        "@com_github_google_googletest//:gtest_main",
        "@com_github_singnet_das_proto//:attention_broker_cc_grpc",
        "@grpc//:grpc++",
        "@grpc//:grpc++_reflection",
        "@mbedtls",
    ],
)

cc_test(
    name = "hebbian_network_test",
    size = "medium",
    srcs = [
        "hebbian_network_test.cc",
        "test_utils.cc",
        "test_utils.h",
    ],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkstatic = 1,
    deps = [
        "//attention_broker:attention_broker_lib",
        "//commons:commons_lib",
        "@com_github_google_googletest//:gtest_main",
        "@com_github_singnet_das_proto//:attention_broker_cc_grpc",
        "@grpc//:grpc++",
        "@grpc//:grpc++_reflection",
        "@mbedtls",
    ],
)

cc_test(
    name = "hebbian_network_updater_test",
    size = "small",
    srcs = [
        "hebbian_network_updater_test.cc",
        "test_utils.cc",
        "test_utils.h",
    ],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkstatic = 1,
    deps = [
        "//attention_broker:attention_broker_lib",
        "@com_github_google_googletest//:gtest_main",
        "@com_github_singnet_das_proto//:attention_broker_cc_grpc",
        "@grpc//:grpc++",
        "@grpc//:grpc++_reflection",
        "@mbedtls",
    ],
)

cc_test(
    name = "stimulus_spreader_test",
    size = "small",
    srcs = [
        "stimulus_spreader_test.cc",
        "test_utils.cc",
        "test_utils.h",
    ],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkstatic = 1,
    deps = [
        "//attention_broker:attention_broker_lib",
        "@com_github_google_googletest//:gtest_main",
        "@com_github_singnet_das_proto//:attention_broker_cc_grpc",
        "@grpc//:grpc++",
        "@grpc//:grpc++_reflection",
        "@mbedtls",
    ],
)

cc_test(
    name = "link_template_test",
    size = "small",
    srcs = [
        "link_template_test.cc",
        "test_utils.cc",
        "test_utils.h",
    ],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkopts = [
        "-L/usr/local/lib",
        "-lhiredis_cluster",
        "-lhiredis",
        "-lmongocxx",
        "-lbsoncxx",
    ],
    linkstatic = 1,
    deps = [
        "//agents/query_engine:query_engine_lib",
        "//atomdb:atomdb_initializer",
        "//tests/cpp/test_commons:test_atomdb_json_config",
        "@com_github_google_googletest//:gtest_main",
        "@mbedtls",
    ],
)

cc_test(
    name = "link_template_unique_value_test",
    size = "small",
    srcs = [
        "link_template_unique_value_test.cc",
        "test_utils.cc",
        "test_utils.h",
    ],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkopts = [
        "-L/usr/local/lib",
        "-lhiredis_cluster",
        "-lhiredis",
        "-lmongocxx",
        "-lbsoncxx",
    ],
    linkstatic = 1,
    deps = [
        "//agents/query_engine:query_engine_lib",
        "//atomdb:atomdb_singleton",
        "//atomdb/inmemorydb:inmemorydb_lib",
        "@com_github_google_googletest//:gtest_main",
        "@mbedtls",
    ],
)

cc_test(
    name = "nested_link_template_test",
    size = "small",
    srcs = [
        "nested_link_template_test.cc",
        "test_utils.cc",
        "test_utils.h",
    ],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkopts = [
        "-L/usr/local/lib",
        "-lhiredis_cluster",
        "-lhiredis",
        "-lmongocxx",
        "-lbsoncxx",
    ],
    linkstatic = 1,
    deps = [
        "//agents/query_engine:query_engine_lib",
        "//atomdb:atomdb_initializer",
        "//atomdb:atomdb_singleton",
        "//tests/cpp/test_commons:test_atomdb_json_config",
        "@com_github_google_googletest//:gtest_main",
        "@mbedtls",
    ],
)

cc_test(
    name = "query_answer_test",
    size = "medium",
    srcs = [
        "query_answer_test.cc",
        "test_utils.cc",
        "test_utils.h",
    ],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkopts = [
    ],
    linkstatic = 1,
    deps = [
        "//agents/query_engine:query_engine_lib",
        "//atomdb/inmemorydb:inmemorydb_lib",
        "@com_github_google_googletest//:gtest_main",
    ],
)

cc_test(
    name = "and_operator_test",
    size = "large",
    srcs = [
        "and_operator_test.cc",
        "test_utils.cc",
        "test_utils.h",
    ],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkopts = [
        "-L/usr/local/lib",
        "-lhiredis_cluster",
        "-lhiredis",
        "-lmongocxx",
        "-lbsoncxx",
    ],
    linkstatic = 1,
    deps = [
        "//agents/query_engine:query_engine_lib",
        "@com_github_google_googletest//:gtest_main",
        "@mbedtls",
    ],
)

cc_test(
    name = "chain_operator_test",
    size = "small",
    srcs = [
        "chain_operator_test.cc",
        "test_utils.cc",
        "test_utils.h",
    ],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkopts = [
        "-L/usr/local/lib",
        "-lhiredis_cluster",
        "-lhiredis",
        "-lmongocxx",
        "-lbsoncxx",
    ],
    linkstatic = 1,
    deps = [
        "//agents/query_engine:query_engine_lib",
        "//atomdb:atomdb_initializer",
        "//atomdb:atomdb_singleton",
        "//atomdb/inmemorydb:inmemorydb_lib",
        "//commons:commons_lib",
        "//hasher:hasher_lib",
        "//tests/cpp/test_commons:test_atomdb_json_config",
        "//tests/cpp/test_commons:test_system_params",
        "@com_github_google_googletest//:gtest_main",
        "@mbedtls",
    ],
)

cc_test(
    name = "unique_assignment_filter_test",
    size = "small",
    srcs = [
        "test_utils.cc",
        "test_utils.h",
        "unique_assignment_filter_test.cc",
    ],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkopts = [
        "-L/usr/local/lib",
        "-lhiredis_cluster",
        "-lhiredis",
        "-lmongocxx",
        "-lbsoncxx",
    ],
    linkstatic = 1,
    deps = [
        "//agents/query_engine:query_engine_lib",
        "@com_github_google_googletest//:gtest_main",
        "@mbedtls",
    ],
)

cc_test(
    name = "iterator_test",
    size = "small",
    srcs = [
        "iterator_test.cc",
        "test_utils.cc",
        "test_utils.h",
    ],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkopts = [
        "-L/usr/local/lib",
        "-lhiredis_cluster",
        "-lhiredis",
        "-lmongocxx",
        "-lbsoncxx",
    ],
    linkstatic = 1,
    deps = [
        "//agents/query_engine:query_engine_lib",
        "//atomdb:atomdb_initializer",
        "//tests/cpp/test_commons:test_atomdb_json_config",
        "@com_github_google_googletest//:gtest_main",
        "@mbedtls",
    ],
)

cc_test(
    name = "query_node_test",
    size = "small",
    srcs = ["query_node_test.cc"],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkstatic = 1,
    deps = [
        "//agents/query_engine:query_engine_lib",
        "@com_github_google_googletest//:gtest_main",
    ],
)

cc_test(
    name = "leadership_broker_test",
    size = "small",
    srcs = ["leadership_broker_test.cc"],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkstatic = 1,
    deps = [
        "//distributed_algorithm_node:distributed_algorithm_node_lib",
        "@com_github_google_googletest//:gtest_main",
    ],
)

cc_test(
    name = "message_broker_test",
    size = "small",
    srcs = ["message_broker_test.cc"],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkstatic = 1,
    deps = [
        "//distributed_algorithm_node:distributed_algorithm_node_lib",
        "@com_github_google_googletest//:gtest_main",
    ],
)

cc_test(
    name = "distributed_algorithm_node_test",
    size = "medium",
    srcs = ["distributed_algorithm_node_test.cc"],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkstatic = 1,
    deps = [
        "//distributed_algorithm_node:distributed_algorithm_node_lib",
        "@com_github_google_googletest//:gtest_main",
    ],
)

cc_test(
    name = "bus_node_test",
    size = "small",
    srcs = ["bus_node_test.cc"],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkstatic = 1,
    deps = [
        "//distributed_algorithm_node:bus_node",
        "@com_github_google_googletest//:gtest_main",
    ],
)

cc_test(
    name = "service_bus_test",
    size = "medium",
    srcs = ["service_bus_test.cc"],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkstatic = 1,
    deps = [
        "//service_bus:service_bus_lib",
        "@com_github_google_googletest//:gtest_main",
    ],
)

cc_test(
    name = "bus_command_router_test",
    size = "medium",
    srcs = ["bus_command_router_test.cc"],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkopts = [
        "-L/usr/local/lib",
        "-lhiredis_cluster",
        "-lhiredis",
        "-lmongocxx",
        "-lbsoncxx",
    ],
    linkstatic = 1,
    deps = [
        "//agents/command_router:command_router_lib",
        "//atomdb:atomdb_initializer",
        "//atomdb:atomdb_singleton",
        "//commons:commons_lib",
        "//service_bus:service_bus_lib",
        "//tests/cpp/test_commons:test_atomdb_json_config",
        "//tests/cpp/test_commons:test_system_params",
        "@com_github_google_googletest//:gtest",
    ],
)

cc_test(
    name = "pattern_matching_query_test",
    size = "medium",
    srcs = ["pattern_matching_query_test.cc"],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkstatic = 1,
    deps = [
        "//agents/query_engine:query_engine_lib",
        "//atomdb:atomdb_initializer",
        "//atomdb:atomdb_singleton",
        "//service_bus:service_bus_lib",
        "//tests/cpp/test_commons:test_atomdb_json_config",
        "//tests/cpp/test_commons:test_system_params",
        "@com_github_google_googletest//:gtest",
    ],
)

cc_test(
    name = "context_test",
    size = "small",
    srcs = [
        "context_test.cc",
        "test_utils.cc",
        "test_utils.h",
    ],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkopts = [
        "-L/usr/local/lib",
        "-lhiredis_cluster",
        "-lhiredis",
        "-lmongocxx",
        "-lbsoncxx",
    ],
    linkstatic = 1,
    deps = [
        "//agents/context_broker:context_broker_lib",
        "//agents/query_engine:pattern_matching_query_processor",
        "//atomdb",
        "//atomdb:atomdb_initializer",
        "//attention_broker:attention_broker_lib",
        "//tests/cpp/test_commons:test_atomdb_json_config",
        "//tests/cpp/test_commons:test_system_params",
        "@com_github_google_googletest//:gtest_main",
    ],
)

cc_test(
    name = "atomdb_broker_test",
    size = "small",
    srcs = [
        "atomdb_broker_test.cc",
        "test_utils.cc",
        "test_utils.h",
    ],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkopts = [
        "-L/usr/local/lib",
        "-lhiredis_cluster",
        "-lhiredis",
        "-lmongocxx",
        "-lbsoncxx",
    ],
    linkstatic = 1,
    deps = [
        "//agents/atomdb_broker:atomdb_broker_lib",
        "//atomdb",
        "//atomdb:atomdb_initializer",
        "//attention_broker:attention_broker_lib",
        "//tests/cpp/test_commons:test_atomdb_json_config",
        "//tests/cpp/test_commons:test_system_params",
        "@com_github_google_googletest//:gtest_main",
    ],
)

cc_test(
    name = "query_evolution_test",
    size = "small",
    srcs = ["query_evolution_test.cc"],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkopts = [
        "-L/usr/local/lib",
        "-lhiredis_cluster",
        "-lhiredis",
        "-lmongocxx",
        "-lbsoncxx",
    ],
    linkstatic = 1,
    deps = [
        "//agents/evolution:evolution_lib",
        "//agents/query_engine:pattern_matching_query_processor",
        "//atomdb:atomdb_initializer",
        "//tests/cpp/test_commons:test_atomdb_json_config",
        "//tests/cpp/test_commons:test_system_params",
        "@com_github_google_googletest//:gtest_main",
    ],
)

cc_test(
    name = "link_creation_agent_test",
    size = "small",
    srcs = ["link_creation_agent_test.cc"],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkopts = [
        "-L/usr/local/lib",
        "-lhiredis_cluster",
        "-lhiredis",
        "-lmongocxx",
        "-lbsoncxx",
    ],
    linkstatic = 1,
    deps = [
        "//agents/link_creation_agent:link_creation_agent_lib",
        "//agents/query_engine:pattern_matching_query_processor",
        "//tests/cpp/test_commons:test_atomdb_json_config",
        "//tests/cpp/test_commons:test_system_params",
        "@com_github_google_googletest//:gtest_main",
    ],
)

cc_test(
    name = "config_parser_test",
    size = "small",
    srcs = ["config_parser_test.cc"],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkstatic = 1,
    deps = [
        "//commons:commons_lib",
        "//commons:vault_json_resolver",
        "@com_github_google_googletest//:gtest_main",
    ],
)

cc_test(
    name = "properties_test",
    size = "small",
    srcs = ["properties_test.cc"],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkstatic = 1,
    deps = [
        "//atomdb:atomdb_api_types",
        "//commons:commons_lib",
        "@com_github_google_googletest//:gtest_main",
    ],
)

cc_test(
    name = "utils_test",
    size = "small",
    srcs = [
        "test_utils.cc",
        "test_utils.h",
        "utils_test.cc",
    ],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkstatic = 1,
    deps = [
        "//commons:commons_lib",
        "@com_github_google_googletest//:gtest_main",
    ],
)

cc_test(
    name = "atom_space_types_test",
    size = "small",
    srcs = ["atom_space_types_test.cc"],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkstatic = 1,
    deps = [
        "//commons:commons_lib",
        "//commons/atoms:atoms_lib",
        "//hasher:hasher_lib",
        "//metta:metta_mapping",
        "@com_github_google_googletest//:gtest_main",
    ],
)

cc_test(
    name = "system_parameters_test",
    size = "small",
    srcs = ["system_parameters_test.cc"],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkstatic = 1,
    deps = [
        "//commons:commons_lib",
        "//tests/cpp/test_commons:test_system_params",
        "@com_github_google_googletest//:gtest_main",
    ],
)

cc_test(
    name = "processor_test",
    size = "small",
    srcs = ["processor_test.cc"],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkstatic = 1,
    deps = [
        "//commons:commons_lib",
        "//commons/processor:processor_lib",
        "@com_github_google_googletest//:gtest",
    ],
)

cc_test(
    name = "stoppable_thread_test",
    size = "small",
    srcs = ["stoppable_thread_test.cc"],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkstatic = 1,
    deps = [
        "//commons:commons_lib",
        "@com_github_google_googletest//:gtest_main",
    ],
)

cc_test(
    name = "redis_mongodb_test",
    size = "medium",
    srcs = [
        "redis_mongodb_test.cc",
        "test_utils.cc",
        "test_utils.h",
    ],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkopts = [
        "-L/usr/local/lib",
        "-lhiredis_cluster",
        "-lhiredis",
        "-lmongocxx",
        "-lbsoncxx",
    ],
    linkstatic = 1,
    deps = [
        "//atomdb:atomdb_factory",
        "//atomdb:atomdb_singleton",
        "//atomdb/redis_mongodb:redis_mongodb_lib",
        "//tests/cpp/test_commons:mock_animals_data_lib",
        "//tests/cpp/test_commons:test_atomdb_json_config",
        "@com_github_google_googletest//:gtest_main",
        "@mbedtls",
    ],
)

cc_test(
    name = "db_loader_stv_test",
    size = "medium",
    srcs = ["db_loader_stv_test.cc"],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkopts = [
        "-L/usr/local/lib",
        "-lhiredis_cluster",
        "-lhiredis",
        "-lmongocxx",
        "-lbsoncxx",
    ],
    linkstatic = 1,
    deps = [
        "//atomdb:atomdb_factory",
        "//atomdb/redis_mongodb:redis_mongodb_lib",
        "//commons/atoms:atoms_lib",
        "//metta:metta_lib",
        "//tests/cpp/test_commons:test_atomdb_json_config",
        "@com_github_google_googletest//:gtest_main",
        "@mbedtls",
    ],
)

cc_test(
    name = "redis_mongodb_test_2",
    size = "medium",
    srcs = [
        "redis_mongodb_test_2.cc",
        "test_utils.cc",
        "test_utils.h",
    ],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkopts = [
        "-L/usr/local/lib",
        "-lhiredis_cluster",
        "-lhiredis",
        "-lmongocxx",
        "-lbsoncxx",
    ],
    linkstatic = 1,
    deps = [
        "//atomdb:atomdb_factory",
        "//atomdb:atomdb_singleton",
        "//atomdb/redis_mongodb:redis_mongodb_lib",
        "//tests/cpp/test_commons:mock_animals_data_lib",
        "//tests/cpp/test_commons:test_atomdb_json_config",
        "@com_github_google_googletest//:gtest_main",
        "@mbedtls",
    ],
)

cc_test(
    name = "morkdb_test",
    size = "medium",
    srcs = ["morkdb_test.cc"],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkopts = [
        "-L/usr/local/lib",
        "-lhiredis_cluster",
        "-lhiredis",
        "-lmongocxx",
        "-lbsoncxx",
    ],
    linkstatic = 1,
    deps = [
        "//atomdb:atomdb_initializer",
        "//atomdb:atomdb_singleton",
        "//atomdb/redis_mongodb:redis_mongodb_lib",
        "//tests/cpp/test_commons:mock_animals_data_lib",
        "//tests/cpp/test_commons:test_atomdb_json_config",
        "@com_github_google_googletest//:gtest",
        "@mbedtls",
    ],
)

cc_test(
    name = "redis_mongodb_api_types_test",
    size = "small",
    srcs = ["redis_mongodb_api_types_test.cc"],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkopts = [
        "-L/usr/local/lib",
        "-lhiredis_cluster",
        "-lhiredis",
        "-lmongocxx",
        "-lbsoncxx",
    ],
    linkstatic = 1,
    deps = [
        "//atomdb:atomdb_initializer",
        "//atomdb/redis_mongodb:redis_mongodb_api_types",
        "//commons/atoms:atoms_lib",
        "//tests/cpp/test_commons:test_atomdb_json_config",
        "//tests/cpp/test_commons:test_system_params",
        "@com_github_google_googletest//:gtest",
        "@mbedtls",
    ],
)

cc_test(
    name = "inmemorydb_test",
    size = "small",
    srcs = ["inmemorydb_test.cc"],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkopts = [
        "-L/usr/local/lib",
        "-lhiredis_cluster",
        "-lhiredis",
        "-lmongocxx",
        "-lbsoncxx",
    ],
    linkstatic = 1,
    deps = [
        "//atomdb:atomdb_initializer",
        "//atomdb/inmemorydb:inmemorydb_lib",
        "//commons/atoms:atoms_lib",
        "//tests/cpp/test_commons:test_atomdb_json_config",
        "//tests/cpp/test_commons:test_system_params",
        "@com_github_google_googletest//:gtest",
    ],
)

cc_test(
    name = "protected_atomdb_test",
    size = "small",
    srcs = ["protected_atomdb_test.cc"],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkopts = [
        "-L/usr/local/lib",
        "-lhiredis_cluster",
        "-lhiredis",
        "-lmongocxx",
        "-lbsoncxx",
    ],
    linkstatic = 1,
    deps = [
        "//atomdb:protected_atomdb",
        "//atomdb/auth:auth_lib",
        "//atomdb/inmemorydb:inmemorydb_lib",
        "//atomdb/redis_mongodb:redis_mongodb_lib",
        "//commons/atoms:atoms_lib",
        "//hasher:hasher_lib",
        "//tests/cpp/test_commons:in_memory_access_permission_types",
        "//tests/cpp/test_commons:mock_animals_data_lib",
        "//tests/cpp/test_commons:test_atomdb_json_config",
        "@com_github_google_googletest//:gtest",
        "@mbedtls",
    ],
)

cc_test(
    name = "protected_atomdb_count_test",
    size = "medium",
    srcs = ["protected_atomdb_count_test.cc"],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkopts = [
        "-L/usr/local/lib",
        "-lhiredis_cluster",
        "-lhiredis",
        "-lmongocxx",
        "-lbsoncxx",
    ],
    linkstatic = 1,
    deps = [
        "//atomdb:atomdb_singleton",
        "//atomdb:protected_atomdb",
        "//atomdb/auth:auth_lib",
        "//atomdb/redis_mongodb:redis_mongodb_lib",
        "//commons/atoms:atoms_lib",
        "//hasher:hasher_lib",
        "//tests/cpp/test_commons:mock_animals_data_lib",
        "//tests/cpp/test_commons:test_atomdb_json_config",
        "@com_github_google_googletest//:gtest_main",
        "@mbedtls",
    ],
)

cc_test(
    name = "keychain_test",
    size = "small",
    srcs = ["keychain_test.cc"],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkstatic = 1,
    deps = [
        "//commons:commons_lib",
        "@com_github_google_googletest//:gtest_main",
    ],
)

cc_test(
    name = "authorization_test",
    size = "small",
    srcs = [
        "authorization_test.cc",
        "test_utils.cc",
        "test_utils.h",
    ],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkopts = [
        "-L/usr/local/lib",
        "-lhiredis_cluster",
        "-lhiredis",
        "-lmongocxx",
        "-lbsoncxx",
    ],
    linkstatic = 1,
    deps = [
        "//atomdb:atomdb_initializer",
        "//atomdb/auth:auth_lib",
        "//atomdb/inmemorydb:inmemorydb_lib",
        "//commons/atoms:atoms_lib",
        "//tests/cpp/test_commons:in_memory_access_permission_types",
        "//tests/cpp/test_commons:test_atomdb_json_config",
        "//tests/cpp/test_commons:test_system_params",
        "@com_github_google_googletest//:gtest_main",
        "@mbedtls",
    ],
)

cc_test(
    name = "atomdb_factory_test",
    size = "medium",
    srcs = ["atomdb_factory_test.cc"],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkopts = [
        "-L/usr/local/lib",
        "-lhiredis_cluster",
        "-lhiredis",
        "-lmongocxx",
        "-lbsoncxx",
    ],
    linkstatic = 1,
    deps = [
        "//atomdb:atomdb_factory",
        "//atomdb:protected_atomdb",
        "//atomdb/adapterdb:adapterdb_lib",
        "//atomdb/inmemorydb:inmemorydb_lib",
        "//atomdb/morkdb:morkdb_lib",
        "//atomdb/redis_mongodb:redis_mongodb_lib",
        "//atomdb/remotedb:remotedb_lib",
        "//tests/cpp/test_commons:test_atomdb_json_config",
        "@com_github_google_googletest//:gtest_main",
        "@mbedtls",
    ],
)

cc_test(
    name = "atomdbutils_test",
    size = "small",
    srcs = ["atomdbutils_test.cc"],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkopts = [
        "-L/usr/local/lib",
        "-lhiredis_cluster",
        "-lhiredis",
        "-lmongocxx",
        "-lbsoncxx",
    ],
    linkstatic = 1,
    deps = [
        "//atomdb:atomdb_initializer",
        "//atomdb:atomdb_lib",
        "//atomdb/redis_mongodb:redis_mongodb_lib",
        "//commons/atoms:atoms_lib",
        "//metta:metta_mapping",
        "//tests/cpp/test_commons:test_atomdb_json_config",
        "@com_github_google_googletest//:gtest_main",
    ],
)

cc_test(
    name = "base_query_proxy_test",
    size = "small",
    srcs = ["base_query_proxy_test.cc"],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkopts = [
        "-L/usr/local/lib",
        "-lhiredis_cluster",
        "-lhiredis",
        "-lmongocxx",
        "-lbsoncxx",
    ],
    linkstatic = 1,
    deps = [
        "//agents/query_engine:pattern_matching_query_proxy",
        "//agents/query_engine:query_answer",
        "//atomdb:atomdb_initializer",
        "//atomdb:atomdb_lib",
        "//atomdb/redis_mongodb:redis_mongodb_lib",
        "//commons/atoms:atoms_lib",
        "//tests/cpp/test_commons:test_atomdb_json_config",
        "//tests/cpp/test_commons:test_system_params",
        "@com_github_google_googletest//:gtest_main",
    ],
)

cc_test(
    name = "remote_atomdb_test",
    size = "medium",
    srcs = [
        "remote_atomdb_test.cc",
        "test_utils.cc",
        "test_utils.h",
    ],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    data = [
        "//tests/assets:remotedb_config.json",
        "//tests/assets:remotedb_config_single.json",
    ],
    linkopts = [
        "-L/usr/local/lib",
        "-lhiredis_cluster",
        "-lhiredis",
        "-lmongocxx",
        "-lbsoncxx",
    ],
    linkstatic = 1,
    deps = [
        "//atomdb:atomdb_factory",
        "//atomdb:atomdb_singleton",
        "//atomdb:atomdbutils",
        "//atomdb:protected_atomdb",
        "//atomdb/inmemorydb:inmemorydb_lib",
        "//atomdb/redis_mongodb:redis_mongodb_lib",
        "//atomdb/remotedb:remotedb_lib",
        "//commons/atoms:atoms_lib",
        "//tests/cpp/test_commons:test_atomdb_json_config",
        "@com_github_google_googletest//:gtest",
    ],
)

cc_test(
    name = "remote_atomdb_key_sensitive_test",
    size = "small",
    srcs = [
        "remote_atomdb_key_sensitive_test.cc",
        "test_utils.cc",
        "test_utils.h",
    ],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkopts = [
        "-L/usr/local/lib",
        "-lhiredis_cluster",
        "-lhiredis",
        "-lmongocxx",
        "-lbsoncxx",
    ],
    linkstatic = 1,
    deps = [
        "//atomdb:protected_atomdb",
        "//atomdb/inmemorydb:inmemorydb_lib",
        "//atomdb/remotedb:remotedb_lib",
        "//commons/atoms:atoms_lib",
        "//tests/cpp/test_commons:in_memory_access_permission_types",
        "//tests/cpp/test_commons:test_atomdb_json_config",
        "@com_github_google_googletest//:gtest",
    ],
)

cc_test(
    name = "profiling_test",
    size = "small",
    srcs = [
        "profiling_test.cc",
    ],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkstatic = 1,
    deps = [
        "//commons:commons_lib",
        "@com_github_google_googletest//:gtest_main",
        "@com_github_singnet_das_proto//:attention_broker_cc_grpc",
        "@grpc//:grpc++",
        "@grpc//:grpc++_reflection",
    ],
)

cc_test(
    name = "metta_parser_test",
    size = "small",
    srcs = [
        "metta_parser_test.cc",
        "test_utils.cc",
        "test_utils.h",
    ],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkstatic = 1,
    deps = [
        "//commons/atoms:atoms_lib",
        "//metta:metta_lib",
        "@com_github_google_googletest//:gtest_main",
    ],
)

cc_test(
    name = "postgreswrapper_test",
    size = "medium",
    srcs = [
        "postgreswrapper_test.cc",
    ],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkopts = [
        "-L/usr/local/lib",
        "-lpqxx",
        "-lpq",
        "-lhiredis_cluster",
        "-lhiredis",
        "-lmongocxx",
        "-lbsoncxx",
    ],
    linkstatic = 1,
    deps = [
        "//atomdb:atomdb_initializer",
        "//atomdb:atomdb_singleton",
        "//atomdb/redis_mongodb:redis_mongodb_lib",
        "//db_adapter:db_adapter_lib",
        "//tests/cpp/test_commons:test_atomdb_json_config",
        "@com_github_google_googletest//:gtest_main",
        "@mbedtls",
    ],
)

cc_test(
    name = "morkwrapper_test",
    size = "medium",
    srcs = [
        "morkwrapper_test.cc",
    ],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkopts = [
        "-L/usr/local/lib",
        "-lpqxx",
        "-lpq",
        "-lhiredis_cluster",
        "-lhiredis",
        "-lmongocxx",
        "-lbsoncxx",
    ],
    linkstatic = 1,
    deps = [
        "//atomdb:atomdb_singleton",
        "//db_adapter:db_adapter_lib",
        "//metta:metta_lib",
        "//tests/cpp/test_commons:test_atomdb_json_config",
        "@com_github_google_googletest//:gtest_main",
        "@mbedtls",
    ],
)

cc_test(
    name = "adapterdb_test",
    size = "medium",
    srcs = [
        "adapterdb_test.cc",
    ],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkopts = [
        "-L/usr/local/lib",
        "-lpqxx",
        "-lpq",
        "-lhiredis_cluster",
        "-lhiredis",
        "-lmongocxx",
        "-lbsoncxx",
    ],
    linkstatic = 1,
    deps = [
        "//atomdb:atomdb_factory",
        "//atomdb:atomdb_singleton",
        "//atomdb/redis_mongodb:redis_mongodb_lib",
        "//db_adapter:db_adapter_lib",
        "//tests/cpp/test_commons:test_atomdb_json_config",
        "@com_github_google_googletest//:gtest_main",
        "@mbedtls",
    ],
)

cc_test(
    name = "command_router_http_api_test",
    size = "medium",
    srcs = [
        "command_router_http_api_test.cc",
    ],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkopts = [
        "-L/usr/local/lib",
        "-lpqxx",
        "-lpq",
        "-lhiredis_cluster",
        "-lhiredis",
        "-lmongocxx",
        "-lbsoncxx",
    ],
    linkstatic = 1,
    deps = [
        "//agents/command_router:bus_command_router_processor",
        "//agents/command_router/http_api:bus_command_router_proxy_stream_poller",
        "//agents/command_router/http_api:command_execution",
        "//agents/command_router/http_api:command_router_http_api",
        "//agents/command_router/http_api:command_router_http_api_config",
        "//agents/command_router/http_api:command_router_http_api_singleton",
        "//agents/command_router/http_api:http_command_proxy_factory",
        "//agents/evolution:query_evolution_proxy",
        "//agents/evolution/fitness_functions:fitness_functions_lib",
        "//agents/link_creation_agent:link_creation_proxy",
        "//agents/link_creation_agent/link_creators:link_creators_lib",
        "//agents/query_engine:query_answer",
        "//atomdb:atomdb_initializer",
        "//atomdb:atomdb_singleton",
        "//commons/processor:processor_lib",
        "//service_bus:service_bus_lib",
        "//tests/cpp/test_commons:test_atomdb_json_config",
        "//tests/cpp/test_commons:test_system_params",
        "@com_github_google_googletest//:gtest",
        "@mbedtls",
    ],
)

cc_test(
    name = "base_proxy_test",
    size = "small",
    srcs = ["base_proxy_test.cc"],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkopts = [
        "-L/usr/local/lib",
        "-lhiredis_cluster",
        "-lhiredis",
        "-lmongocxx",
        "-lbsoncxx",
    ],
    linkstatic = 1,
    deps = [
        "//agents:base_proxy",
        "//tests/cpp/test_commons:test_atomdb_json_config",
        "//tests/cpp/test_commons:test_system_params",
        "@com_github_google_googletest//:gtest",
    ],
)

cc_test(
    name = "atomdb_initializer_test",
    size = "small",
    srcs = ["atomdb_initializer_test.cc"],
    copts = [
        "-Iexternal/gtest/googletest/include",
        "-Iexternal/gtest/googletest",
    ],
    linkopts = [
        "-L/usr/local/lib",
        "-lhiredis_cluster",
        "-lhiredis",
        "-lmongocxx",
        "-lbsoncxx",
    ],
    linkstatic = 1,
    deps = [
        "//atomdb:atomdb_initializer",
        "@com_github_google_googletest//:gtest_main",
        "@mbedtls",
    ],
)
