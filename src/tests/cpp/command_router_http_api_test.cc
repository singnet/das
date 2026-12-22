#include <mutex>
#include <nlohmann/json.hpp>
#include <thread>

#include "AtomDBInitializer.h"
#include "AtomDBSingleton.h"
#include "BaseProxy.h"
#include "BaseQueryProxy.h"
#include "BusCommandRouterProcessor.h"
#include "BusCommandRouterProxy.h"
#include "BusCommandRouterProxyStreamPoller.h"
#include "CommandExecution.h"
#include "CommandRouterHttpAPI.h"
#include "CommandRouterHttpAPIConfig.h"
#include "CommandRouterHttpAPISingleton.h"
#include "DedicatedThread.h"
#include "FitnessFunctionRegistry.h"
#include "HttpCommandProxyFactory.h"
#include "JsonConfig.h"
#include "Link.h"
#include "LinkCreationProxy.h"
#include "LinkCreatorRegistry.h"
#include "Node.h"
#include "PatternMatchingQueryProxy.h"
#include "PortPool.h"
#include "QueryAnswer.h"
#include "QueryEvolutionProxy.h"
#include "ServiceBus.h"
#include "TestAtomDBJsonConfig.h"
#include "TestSystemParams.h"
#include "expression_hasher.h"
#include "gtest/gtest.h"
#include "httplib.h"
#include "processor/ThreadPool.h"

using namespace command_router;
using namespace processor;
using namespace commons;
using namespace atomdb;
using namespace query_engine;
using namespace service_bus;
using namespace evolution;
using namespace fitness_functions;
using namespace link_creation_agent;
using namespace link_creators;
using das_test::init_test_system_parameters_singleton;
using json = nlohmann::json;

namespace {

const string TEST_HOST = "localhost";
const int TEST_PORT = 19001;
const int TEST_PORT_THREAD_POOL = 19007;
const int TEST_PORT_PARALLEL = 19008;
const int TEST_PORT_EVOLUTION = 19009;
const int TEST_PORT_LINK_CREATION = 19010;
const string UNKNOWN_EXECUTION_ID = "exec-00000000000000000000000000000000";
const string SHORT_COMMAND_TEXT = "Blah";

json make_execution_body(const string& command = "query",
                         const string& query_token = "(Similarity \"human\" %V)") {
    return {
        {"command", command},
        {"params",
         {{"query", {{"tokens", json::array({query_token})}}}, {"use_metta_as_query_tokens", true}}}};
}

string hash_string(const string& input) {
    char* hash = compute_hash(const_cast<char*>(input.c_str()));
    string result(hash);
    delete[] hash;
    return result;
}

class HangingQueryForwardProxy : public BusCommandProxy {
   public:
    void pack_command_line_args() override {}
};

/** Accepts forwarded queries but never responds, so HTTP executions stay running. */
class HangingQueryForwardProcessor : public BusCommandProcessor {
   public:
    HangingQueryForwardProcessor() : BusCommandProcessor({ServiceBus::PATTERN_MATCHING_QUERY}) {}

    shared_ptr<BusCommandProxy> factory_empty_proxy() override {
        return make_shared<HangingQueryForwardProxy>();
    }

    void run_command(shared_ptr<BusCommandProxy> /*proxy*/) override {}
};

/** Replies with one answer whose handle is hash(query_tokens), plus max_answers-1 extras. */
class EchoQueryProcessor : public BusCommandProcessor {
   public:
    EchoQueryProcessor() : BusCommandProcessor({ServiceBus::PATTERN_MATCHING_QUERY}) {}

    shared_ptr<BusCommandProxy> factory_empty_proxy() override {
        return make_shared<PatternMatchingQueryProxy>();
    }

    void run_command(shared_ptr<BusCommandProxy> proxy) override {
        auto query = dynamic_pointer_cast<PatternMatchingQueryProxy>(proxy);
        if (query == nullptr) {
            return;
        }
        // Bus delivers packed args; real processors untokenize before reading tokens/params.
        query->untokenize(query->args);
        const string query_key = Utils::join(query->get_query_tokens(), ' ');
        unsigned int n = query->parameters.get<unsigned int>(BaseQueryProxy::MAX_ANSWERS);
        if (n == 0) {
            n = 1;
        }
        std::thread([query, query_key, n]() {
            Utils::sleep(5 + (query->get_serial() % 30));
            for (unsigned int i = 0; i < n; ++i) {
                query->push(
                    make_shared<QueryAnswer>(hash_string(query_key + "#" + std::to_string(i)), 0.0));
            }
            query->query_processing_finished();
        }).detach();
    }
};

/** Captures QueryEvolutionProxy parameters after HTTP/router forward. */
class CaptureEvolutionProcessor : public BusCommandProcessor {
   public:
    mutex mutex_;
    Properties last_parameters;
    bool received = false;

    CaptureEvolutionProcessor() : BusCommandProcessor({ServiceBus::QUERY_EVOLUTION}) {}

    shared_ptr<BusCommandProxy> factory_empty_proxy() override {
        return make_shared<QueryEvolutionProxy>();
    }

    void run_command(shared_ptr<BusCommandProxy> proxy) override {
        auto evo = dynamic_pointer_cast<QueryEvolutionProxy>(proxy);
        if (evo == nullptr) {
            return;
        }
        evo->untokenize(evo->args);
        {
            lock_guard<mutex> lock(mutex_);
            last_parameters = evo->parameters;
            received = true;
        }
        evo->query_processing_finished();
    }
};

/** Captures LinkCreationProxy fields after HTTP/router forward. */
class CaptureLinkCreationProcessor : public BusCommandProcessor {
   public:
    mutex mutex_;
    Properties last_parameters;
    string query_tokens;
    string context;
    string description;
    bool received = false;

    CaptureLinkCreationProcessor() : BusCommandProcessor({ServiceBus::LINK_CREATION}) {}

    shared_ptr<BusCommandProxy> factory_empty_proxy() override {
        return make_shared<LinkCreationProxy>();
    }

    void run_command(shared_ptr<BusCommandProxy> proxy) override {
        auto link_creation = dynamic_pointer_cast<LinkCreationProxy>(proxy);
        if (link_creation == nullptr) {
            return;
        }
        link_creation->untokenize(link_creation->args);
        {
            lock_guard<mutex> lock(mutex_);
            last_parameters = link_creation->parameters;
            query_tokens = Utils::join(link_creation->get_query_tokens(), ' ');
            context = link_creation->get_context();
            description = link_creation->to_string();
            received = true;
        }
        link_creation->push(make_shared<QueryAnswer>("link-created", 0.0));
        link_creation->query_processing_finished();
    }
};

/** Sends eval_fitness to the requestor, waits for response, then pushes one answer. */
class RemoteFitnessEvolutionProcessor : public BusCommandProcessor {
   public:
    RemoteFitnessEvolutionProcessor() : BusCommandProcessor({ServiceBus::QUERY_EVOLUTION}) {}

    shared_ptr<BusCommandProxy> factory_empty_proxy() override {
        return make_shared<QueryEvolutionProxy>();
    }

    void run_command(shared_ptr<BusCommandProxy> proxy) override {
        auto evo = dynamic_pointer_cast<QueryEvolutionProxy>(proxy);
        if (evo == nullptr) {
            return;
        }
        evo->untokenize(evo->args);
        std::thread([evo]() {
            Utils::sleep(20);
            QueryAnswer sample(hash_string("evo-sample"), 0.0);
            sample.assignment.assign("C", hash_string("concept"));
            vector<string> bundle = {sample.tokenize()};

            evo->remote_fitness_evaluation(bundle);
            while (!evo->remote_fitness_evaluation_finished() && !evo->is_aborting()) {
                Utils::sleep(10);
            }
            if (evo->is_aborting()) {
                evo->query_processing_finished();
                return;
            }
            auto fitness = evo->get_remotely_evaluated_fitness();
            auto answer = make_shared<QueryAnswer>(hash_string("evo-best"), 0.0);
            if (!fitness.empty()) {
                answer->strength = fitness[0];
            }
            evo->push(answer);
            evo->query_processing_finished();
        }).detach();
    }
};

void initialize_test_service_bus_statics_once() {
    static bool initialized = false;
    if (!initialized) {
        ServiceBus::initialize_statics({ServiceBus::BUS_COMMAND_ROUTER,
                                        ServiceBus::PATTERN_MATCHING_QUERY,
                                        ServiceBus::QUERY_EVOLUTION,
                                        ServiceBus::LINK_CREATION},
                                       49400,
                                       49999);
        initialized = true;
    }
}

/**
 * HTTP API fixture with an in-process command router bus so executions reach "running".
 */
class HttpAPIServerFixture {
   public:
    void start(int port,
               const HttpAPISettings& settings = {},
               unsigned int num_threads = 8,
               shared_ptr<BusCommandProcessor> query_processor = nullptr) {
        initialize_test_service_bus_statics_once();

        const unsigned int query_port = PortPool::get_port();
        const string query_id = TEST_HOST + ":" + std::to_string(query_port);
        const unsigned int router_port = PortPool::get_port();
        const string router_id = TEST_HOST + ":" + std::to_string(router_port);

        if (query_processor == nullptr) {
            query_processor = make_shared<HangingQueryForwardProcessor>();
        }

        this->query_bus = make_shared<ServiceBus>(query_id);
        this->query_bus->register_processor(query_processor);
        Utils::sleep(300);

        this->router_bus = make_shared<ServiceBus>(router_id, query_id);
        this->router_processor = make_shared<BusCommandRouterProcessor>(this->router_bus);
        this->router_bus->register_processor(this->router_processor);
        Utils::sleep(500);

        this->thread_pool = make_shared<ThreadPool>("test_thread_pool", num_threads);
        this->api = make_shared<CommandRouterHttpAPI>(
            TEST_HOST, port, this->thread_pool, this->router_processor, settings, TEST_HOST);
        this->api_thread = make_shared<DedicatedThread>("test_api_thread", this->api.get());
        CommandRouterHttpAPI::initialize(this->api, {this->api_thread, this->thread_pool});
        Utils::sleep(300);
    }

    void stop() {
        if (this->api != nullptr) {
            this->api->stop();
        }
        this->api_thread = nullptr;
        this->thread_pool = nullptr;
        this->api = nullptr;
        this->router_processor = nullptr;
        this->router_bus = nullptr;
        this->query_bus = nullptr;
    }

    httplib::Client make_client(int port) const {
        httplib::Client client(TEST_HOST, port);
        client.set_connection_timeout(2);
        client.set_read_timeout(15);
        return client;
    }

   private:
    shared_ptr<ServiceBus> query_bus;
    shared_ptr<ServiceBus> router_bus;
    shared_ptr<BusCommandRouterProcessor> router_processor;
    shared_ptr<ThreadPool> thread_pool;
    shared_ptr<CommandRouterHttpAPI> api;
    shared_ptr<DedicatedThread> api_thread;
};

class CommandRouterStreamTestEnvironment : public ::testing::Environment {
   public:
    void SetUp() override {
        AtomDBInitializer::init(test_atomdb_json_config());
        init_test_system_parameters_singleton();
        LinkCreatorRegistry::initialize_statics();
    }
};

class StreamTestProxy : public BusCommandRouterProxy {
   public:
    StreamTestProxy() : BusCommandRouterProxy("query", "(Similarity %V1 %V2)") {}

    void enqueue_answers(unsigned int count) {
        vector<string> bundle;
        for (unsigned int i = 0; i < count; ++i) {
            QueryAnswer answer("answer-" + std::to_string(i), 0.0);
            bundle.push_back(answer.tokenize());
        }
        this->from_remote_peer(BaseQueryProxy::ANSWER_BUNDLE, bundle);
    }

    void mark_routed() { this->from_remote_peer(BusCommandRouterProxy::ROUTED, {}); }

    void mark_finished() { this->from_remote_peer(BaseProxy::FINISHED, {}); }
};

size_t total_items(const vector<json>& chunks) {
    size_t count = 0;
    for (const auto& chunk : chunks) {
        count += chunk.size();
    }
    return count;
}

vector<size_t> chunk_sizes(const vector<json>& chunks) {
    vector<size_t> sizes;
    for (const auto& chunk : chunks) {
        sizes.push_back(chunk.size());
    }
    return sizes;
}

JsonConfig make_command_router_config(const json& overrides = json::object()) {
    json root = {{"endpoint", "localhost:40008"},
                 {"ports_range", "48000:48999"},
                 {"http_api",
                  {{"endpoint", "localhost:40009"},
                   {"thread_pool_size", 8},
                   {"max_queued_executions", 200},
                   {"max_events_per_execution", 5000},
                   {"stream_items_per_chunk", 25},
                   {"execution_retention_ms", 123456}}}};
    root.merge_patch(overrides);
    return JsonConfig(root);
}

}  // namespace

class CommandRouterHttpAPITest : public ::testing::Test {
   protected:
    static HttpAPIServerFixture server;

    static void SetUpTestSuite() { server.start(TEST_PORT); }
    static void TearDownTestSuite() { server.stop(); }

    httplib::Client client() { return server.make_client(TEST_PORT); }
};

HttpAPIServerFixture CommandRouterHttpAPITest::server;

class CommandRouterHttpAPIThreadPoolConcurrencyTest : public ::testing::Test {
   protected:
    static constexpr unsigned int kThreadPoolSize = 2;
    static HttpAPIServerFixture server;

    static void SetUpTestSuite() {
        HttpAPISettings settings;
        settings.max_queued_executions = 10;
        server.start(TEST_PORT_THREAD_POOL, settings, kThreadPoolSize);
    }

    static void TearDownTestSuite() { server.stop(); }

    httplib::Client client() { return server.make_client(TEST_PORT_THREAD_POOL); }
};

HttpAPIServerFixture CommandRouterHttpAPIThreadPoolConcurrencyTest::server;

class CommandRouterHttpAPIParallelTest : public ::testing::Test {
   protected:
    static HttpAPIServerFixture server;

    static void SetUpTestSuite() {
        server.start(TEST_PORT_PARALLEL, {}, 8, make_shared<EchoQueryProcessor>());
    }

    static void TearDownTestSuite() { server.stop(); }
};

HttpAPIServerFixture CommandRouterHttpAPIParallelTest::server;

class CommandRouterHttpAPIEvolutionTest : public ::testing::Test {
   protected:
    static HttpAPIServerFixture server;

    static void SetUpTestSuite() {
        server.start(TEST_PORT_EVOLUTION, {}, 4, make_shared<RemoteFitnessEvolutionProcessor>());
    }

    static void TearDownTestSuite() { server.stop(); }

    httplib::Client client() { return server.make_client(TEST_PORT_EVOLUTION); }
};

HttpAPIServerFixture CommandRouterHttpAPIEvolutionTest::server;

class CommandRouterHttpAPILinkCreationTest : public ::testing::Test {
   protected:
    static HttpAPIServerFixture server;

    static void SetUpTestSuite() {
        server.start(TEST_PORT_LINK_CREATION, {}, 4, make_shared<CaptureLinkCreationProcessor>());
    }

    static void TearDownTestSuite() { server.stop(); }

    httplib::Client client() { return server.make_client(TEST_PORT_LINK_CREATION); }
};

HttpAPIServerFixture CommandRouterHttpAPILinkCreationTest::server;

class CommandRouterHttpAPISingletonTest : public ::testing::Test {
    void TearDown() override { CommandRouterHttpAPISingleton::provide(nullptr); }
};

// -----------------------------------------------------------------------------
// CommandExecution (no HTTP)

TEST(CommandExecutionTest, status_and_terminal_flags) {
    EXPECT_EQ(CommandExecution::status_to_string(ExecutionStatus::RUNNING), "running");
    EXPECT_TRUE(CommandExecution::is_terminal(ExecutionStatus::COMPLETED));
    EXPECT_FALSE(CommandExecution::is_terminal(ExecutionStatus::RUNNING));
}

TEST(CommandExecutionTest, terminal_marks_finished_at) {
    CommandExecution exec(
        "exec-abc", "query", {{"query", {{"tokens", json::array({"(Similarity %V1 %V2)"})}}}});

    exec.mark_completed(100, 5);
    EXPECT_GT(exec.finished_at_ms(), 0);
}

TEST(CommandExecutionTest, event_buffer_overflow_raises) {
    CommandExecution exec(
        "exec-abc", "query", {{"query", {{"tokens", json::array({"(Similarity %V1 %V2)"})}}}}, 2);

    exec.mark_running();
    exec.publish_chunk(1, json::array({json("a")}));
    EXPECT_THROW(exec.publish_chunk(2, json::array({json("b"), json("c")})), runtime_error);
}

// -----------------------------------------------------------------------------
// CommandRouterHttpAPIConfig

TEST(CommandRouterHttpAPIConfigTest, from_config_loads_http_api_fields) {
    const auto config = CommandRouterHttpAPIConfig::from_config(make_command_router_config());

    EXPECT_EQ(config.host, "localhost");
    EXPECT_EQ(config.port, 40009);
    EXPECT_EQ(config.thread_pool_size, 8u);
    EXPECT_EQ(config.bus_host, "localhost");
    EXPECT_EQ(config.settings.max_queued_executions, 200u);
    EXPECT_EQ(config.settings.max_events_per_execution, 5000u);
    EXPECT_EQ(config.settings.execution_retention_ms, 123456);
    EXPECT_EQ(config.settings.stream_items_per_chunk, 25u);
}

TEST(CommandRouterHttpAPIConfigTest, from_config_rejects_zero_stream_items_per_chunk) {
    EXPECT_THROW(CommandRouterHttpAPIConfig::from_config(
                     make_command_router_config({{"http_api", {{"stream_items_per_chunk", 0}}}})),
                 runtime_error);
}

TEST(CommandRouterHttpAPIConfigTest, from_config_rejects_invalid_http_api_endpoint) {
    EXPECT_THROW(CommandRouterHttpAPIConfig::from_config(
                     make_command_router_config({{"http_api", {{"endpoint", "not-a-valid-endpoint"}}}})),
                 runtime_error);
}

TEST(CommandRouterHttpAPIConfigTest, from_config_rejects_non_numeric_http_api_port) {
    EXPECT_THROW(CommandRouterHttpAPIConfig::from_config(
                     make_command_router_config({{"http_api", {{"endpoint", "localhost:abc"}}}})),
                 runtime_error);
}

TEST(CommandRouterHttpAPIConfigTest, from_config_rejects_trailing_junk_http_api_port) {
    EXPECT_THROW(CommandRouterHttpAPIConfig::from_config(
                     make_command_router_config({{"http_api", {{"endpoint", "localhost:8080abc"}}}})),
                 runtime_error);
}

// -----------------------------------------------------------------------------
// BusCommandRouterProcessor HTTP dispatch

TEST(BusCommandRouterProcessorTest, dispatch_http_command_get_returns_params) {
    initialize_test_service_bus_statics_once();

    const string router_id = TEST_HOST + ":" + std::to_string(PortPool::get_port());
    auto router_bus = make_shared<ServiceBus>(router_id);
    auto router_processor = make_shared<BusCommandRouterProcessor>(router_bus);
    router_bus->register_processor(router_processor);
    Utils::sleep(500);

    auto caller_proxy = make_shared<BusCommandRouterProxy>("get", "params");
    router_processor->dispatch_http_command(caller_proxy, TEST_HOST + ":http-get-test");
    Utils::sleep(500);

    EXPECT_FALSE(caller_proxy->params_response.empty());
    EXPECT_TRUE(caller_proxy->finished());
}

TEST(BusCommandRouterProcessorTest, dispatch_http_command_preserves_caller_parameters) {
    initialize_test_service_bus_statics_once();

    const string requestor_id = TEST_HOST + ":http-param-preserve-test";
    const string router_id = TEST_HOST + ":" + std::to_string(PortPool::get_port());
    auto router_bus = make_shared<ServiceBus>(router_id);
    auto router_processor = make_shared<BusCommandRouterProcessor>(router_bus);
    router_bus->register_processor(router_processor);
    Utils::sleep(500);

    // Peer store would have use_metta_as_query_tokens=true if HTTP still synced from it.
    auto set_caller = make_shared<BusCommandRouterProxy>("set", "param use_metta_as_query_tokens true");
    router_processor->dispatch_http_command(set_caller, requestor_id);
    Utils::sleep(500);

    auto query_caller = make_shared<BusCommandRouterProxy>("query", "(Similarity %V1 %V2)");
    query_caller->parameters[BaseQueryProxy::USE_METTA_AS_QUERY_TOKENS] = false;
    query_caller->parameters[BaseQueryProxy::MAX_ANSWERS] = (unsigned int) 10;
    router_processor->dispatch_http_command(query_caller, requestor_id);

    EXPECT_FALSE(query_caller->parameters.get<bool>(BaseQueryProxy::USE_METTA_AS_QUERY_TOKENS));
    EXPECT_EQ(query_caller->parameters.get<unsigned int>(BaseQueryProxy::MAX_ANSWERS), 10u);
}

TEST(BusCommandRouterProcessorTest, http_evolution_keeps_bus_parameter_set) {
    initialize_test_service_bus_statics_once();

    const string requestor_id = TEST_HOST + ":http-evo-params-test";
    const unsigned int evo_port = PortPool::get_port();
    const unsigned int router_port = PortPool::get_port();
    const string evo_id = TEST_HOST + ":" + std::to_string(evo_port);
    const string router_id = TEST_HOST + ":" + std::to_string(router_port);

    auto evo_processor = make_shared<CaptureEvolutionProcessor>();
    auto evo_bus = make_shared<ServiceBus>(evo_id);
    evo_bus->register_processor(evo_processor);
    Utils::sleep(300);

    auto router_bus = make_shared<ServiceBus>(router_id, evo_id);
    auto router_processor = make_shared<BusCommandRouterProcessor>(router_bus);
    router_bus->register_processor(router_processor);
    Utils::sleep(500);

    string error;
    const json params = {
        {"evolution",
         {{"query", {{"syntax", "metta"}, {"tokens", json::array({"(Similarity \"human\" %C)"})}}},
          {"fitness_function_tag", FitnessFunctionRegistry::REMOTE_FUNCTION}}},
        {"use_metta_as_query_tokens", true},
        {"context", "test-ctx"},
        {"population_size", 50},
        {"positive_importance_flag", true},
        {"use_cache", false},
        {"initial_rent_rate", 0.1}};

    auto caller = HttpCommandProxyFactory::create(HttpCommandProxyFactory::EVOLUTION, params, error);
    ASSERT_NE(caller, nullptr) << error;
    router_processor->dispatch_http_command(caller, requestor_id);
    Utils::sleep(1500);

    lock_guard<mutex> lock(evo_processor->mutex_);
    ASSERT_TRUE(evo_processor->received);
    EXPECT_EQ(evo_processor->last_parameters.get<unsigned int>(QueryEvolutionProxy::POPULATION_SIZE),
              50u);
    EXPECT_TRUE(
        evo_processor->last_parameters.get<bool>(PatternMatchingQueryProxy::POSITIVE_IMPORTANCE_FLAG));
    EXPECT_EQ(evo_processor->last_parameters.find("use_cache"), evo_processor->last_parameters.end());
    EXPECT_EQ(evo_processor->last_parameters.find("initial_rent_rate"),
              evo_processor->last_parameters.end());
    EXPECT_EQ(evo_processor->last_parameters.find("enforce_cache_recreation"),
              evo_processor->last_parameters.end());
    EXPECT_EQ(evo_processor->last_parameters.find("context"), evo_processor->last_parameters.end());
}

TEST(BusCommandRouterProcessorTest, http_link_creation_forwards_query_and_parameters) {
    initialize_test_service_bus_statics_once();

    const string requestor_id = TEST_HOST + ":http-lc-params-test";
    const unsigned int lc_port = PortPool::get_port();
    const unsigned int router_port = PortPool::get_port();
    const string lc_id = TEST_HOST + ":" + std::to_string(lc_port);
    const string router_id = TEST_HOST + ":" + std::to_string(router_port);

    auto lc_processor = make_shared<CaptureLinkCreationProcessor>();
    auto lc_bus = make_shared<ServiceBus>(lc_id);
    lc_bus->register_processor(lc_processor);
    Utils::sleep(300);

    auto router_bus = make_shared<ServiceBus>(router_id, lc_id);
    auto router_processor = make_shared<BusCommandRouterProcessor>(router_bus);
    router_bus->register_processor(router_processor);
    Utils::sleep(500);

    string error;
    const json params = {
        {"link_creation",
         {{"query",
           {{"syntax", "metta"}, {"tokens", json::array({"(and (Concept %C1) (Concept %C2))"})}}},
          {"link_creator_tag", LinkCreatorRegistry::UNIT_TEST}}},
        {"use_metta_as_query_tokens", true},
        {"context", "link-ctx"},
        {"max_rounds", 2},
        {"link_creation_strength_threshold", 0.25},
        {"positive_importance_flag", true},
        {"log_new_links", false},
        {"use_cache", false},
        {"initial_rent_rate", 0.1}};

    auto caller = HttpCommandProxyFactory::create(HttpCommandProxyFactory::LINK_CREATION, params, error);
    ASSERT_NE(caller, nullptr) << error;
    router_processor->dispatch_http_command(caller, requestor_id);
    Utils::sleep(1500);

    lock_guard<mutex> lock(lc_processor->mutex_);
    ASSERT_TRUE(lc_processor->received);
    EXPECT_EQ(lc_processor->context, "link-ctx");
    EXPECT_EQ(lc_processor->query_tokens, "(and (Concept $C1) (Concept $C2))");
    EXPECT_NE(lc_processor->description.find(LinkCreatorRegistry::UNIT_TEST), string::npos);
    EXPECT_EQ(lc_processor->last_parameters.get<unsigned int>(LinkCreationProxy::MAX_ROUNDS), 2u);
    EXPECT_DOUBLE_EQ(
        lc_processor->last_parameters.get<double>(LinkCreationProxy::LINK_CREATION_STRENGTH_THRESHOLD),
        0.25);
    EXPECT_TRUE(
        lc_processor->last_parameters.get<bool>(PatternMatchingQueryProxy::POSITIVE_IMPORTANCE_FLAG));
    EXPECT_FALSE(lc_processor->last_parameters.get<bool>(LinkCreationProxy::LOG_NEW_LINKS));
    EXPECT_EQ(lc_processor->last_parameters.find("use_cache"), lc_processor->last_parameters.end());
    EXPECT_EQ(lc_processor->last_parameters.find("initial_rent_rate"),
              lc_processor->last_parameters.end());
    EXPECT_EQ(lc_processor->last_parameters.find("population_size"),
              lc_processor->last_parameters.end());
    EXPECT_EQ(lc_processor->last_parameters.find("context"), lc_processor->last_parameters.end());
}

TEST(BusCommandRouterProcessorTest, http_add_and_delete_atom) {
    auto router_processor = make_shared<BusCommandRouterProcessor>();

    string error;
    auto add_proxy = HttpCommandProxyFactory::create(HttpCommandProxyFactory::ADD_ATOM,
                                                     {{"add_atom",
                                                       {{"atom_type", "Symbol"},
                                                        {"name", "\"http_router_add_atom_probe\""},
                                                        {"custom_attribute", "probe"},
                                                        {"custom_attribute_number", 0.4}}}},
                                                     error);
    ASSERT_NE(add_proxy, nullptr) << error;

    const string handle = router_processor->execute_atomdb_cmd("add_atom", add_proxy->get_args()[1]);
    EXPECT_FALSE(handle.empty());
    auto atom = AtomDBSingleton::get_instance()->get_atom(handle);
    ASSERT_NE(atom, nullptr);
    EXPECT_EQ(atom->custom_attributes.get<string>("custom_attribute"), "probe");
    EXPECT_DOUBLE_EQ(atom->custom_attributes.get<double>("custom_attribute_number"), 0.4);
    EXPECT_FALSE(atom->is_toplevel);

    auto delete_proxy = HttpCommandProxyFactory::create(
        HttpCommandProxyFactory::DELETE_ATOM, {{"delete_atom", {{"handle", handle}}}}, error);
    ASSERT_NE(delete_proxy, nullptr) << error;
    EXPECT_EQ(router_processor->execute_atomdb_cmd("delete_atom", delete_proxy->get_args()[1]),
              "deleted");
}

TEST(BusCommandRouterProcessorTest, http_add_atom_integer_custom_attributes) {
    auto router_processor = make_shared<BusCommandRouterProcessor>();
    string error;
    auto add_proxy = HttpCommandProxyFactory::create(HttpCommandProxyFactory::ADD_ATOM,
                                                     {{"add_atom",
                                                       {{"atom_type", "Symbol"},
                                                        {"name", "\"http_router_integer_attrs\""},
                                                        {"zero", 0},
                                                        {"one", 1},
                                                        {"minus_one", -1}}}},
                                                     error);
    ASSERT_NE(add_proxy, nullptr) << error;

    const string handle = router_processor->execute_atomdb_cmd("add_atom", add_proxy->get_args()[1]);
    EXPECT_FALSE(handle.empty());
    auto atom = AtomDBSingleton::get_instance()->get_atom(handle);
    ASSERT_NE(atom, nullptr);
    EXPECT_EQ(atom->custom_attributes.get<long>("zero"), 0L);
    EXPECT_EQ(atom->custom_attributes.get<long>("one"), 1L);
    EXPECT_EQ(atom->custom_attributes.get<long>("minus_one"), -1L);
    EXPECT_EQ(atom->custom_attributes.get_ptr<unsigned int>("zero"), nullptr);
    EXPECT_EQ(atom->custom_attributes.get_ptr<unsigned int>("one"), nullptr);
    EXPECT_EQ(atom->custom_attributes.get_ptr<unsigned int>("minus_one"), nullptr);

    EXPECT_EQ(router_processor->execute_atomdb_cmd("delete_atom", json({{"handle", handle}}).dump()),
              "deleted");
}

TEST(BusCommandRouterProcessorTest, add_atom_rejects_caller_metta_expression) {
    auto router_processor = make_shared<BusCommandRouterProcessor>();
    const string payload =
        R"json({"atom_type":"Expression","targets":[{"atom_type":"Symbol","name":"f"},{"atom_type":"Symbol","name":"a"}],"metta_expression":"(g b)"})json";

    try {
        router_processor->execute_atomdb_cmd("add_atom", payload);
        FAIL() << "caller-supplied metta_expression must be rejected";
    } catch (const runtime_error& error) {
        EXPECT_EQ(string(error.what()), "add_atom.metta_expression cannot be set by the caller");
    }
}

TEST(BusCommandRouterProcessorTest, add_atom_metta_keeps_generated_expression) {
    auto router_processor = make_shared<BusCommandRouterProcessor>();
    const string expression = "(Similarity \"router_metta_probe_a\" \"router_metta_probe_b\")";
    const string handle =
        router_processor->execute_atomdb_cmd("add_atom", json({{"metta", expression}}).dump());

    auto atom = AtomDBSingleton::get_instance()->get_atom(handle);
    ASSERT_NE(atom, nullptr);
    EXPECT_TRUE(atom->is_toplevel);
    EXPECT_EQ(atom->custom_attributes.get<string>("metta_expression"), expression);

    EXPECT_EQ(router_processor->execute_atomdb_cmd(
                  "delete_atom", json({{"handle", handle}, {"delete_link_targets", true}}).dump()),
              "deleted");
}

TEST(BusCommandRouterProcessorTest, add_atom_metta_stores_is_toplevel_false) {
    auto router_processor = make_shared<BusCommandRouterProcessor>();
    const string expression = "(Similarity \"router_metta_toplevel_a\" \"router_metta_toplevel_b\")";
    const string handle = router_processor->execute_atomdb_cmd(
        "add_atom", json({{"metta", expression}, {"is_toplevel", false}}).dump());

    auto atom = AtomDBSingleton::get_instance()->get_atom(handle);
    ASSERT_NE(atom, nullptr);
    EXPECT_FALSE(atom->is_toplevel);
    EXPECT_EQ(atom->custom_attributes.get<string>("metta_expression"), expression);

    EXPECT_EQ(router_processor->execute_atomdb_cmd(
                  "delete_atom", json({{"handle", handle}, {"delete_link_targets", true}}).dump()),
              "deleted");
}

TEST(BusCommandRouterProcessorTest, add_atom_metta_rejects_invalid_toplevel_and_type) {
    auto router_processor = make_shared<BusCommandRouterProcessor>();
    const string bad_toplevel =
        R"json({"metta":"(Similarity \"human\" \"chimp\")","is_toplevel":"no"})json";
    const string bad_type = R"json({"metta":"(Similarity \"human\" \"chimp\")","atom_type":1})json";
    const string both =
        R"json({"metta":"(Similarity \"human\" \"chimp\")","is_toplevel":"no","atom_type":1})json";

    try {
        router_processor->execute_atomdb_cmd("add_atom", bad_toplevel);
        FAIL() << "non-bool is_toplevel must be rejected";
    } catch (const runtime_error& error) {
        EXPECT_EQ(string(error.what()), "add_atom.is_toplevel must be a bool");
    }
    try {
        router_processor->execute_atomdb_cmd("add_atom", bad_type);
        FAIL() << "atom_type combined with metta must be rejected";
    } catch (const runtime_error& error) {
        EXPECT_EQ(string(error.what()),
                  "add_atom.metta cannot be combined with name, targets or atom_type");
    }
    try {
        router_processor->execute_atomdb_cmd("add_atom", both);
        FAIL() << "invalid is_toplevel and atom_type must be rejected";
    } catch (const runtime_error& error) {
        EXPECT_EQ(string(error.what()),
                  "add_atom.metta cannot be combined with name, targets or atom_type");
    }
}

TEST(BusCommandRouterProcessorTest, add_atom_nested_metta_target_is_not_toplevel) {
    auto router_processor = make_shared<BusCommandRouterProcessor>();
    const string payload = R"json({"atom_type":"Expression","targets":[{"metta":"(f a)"}]})json";
    const string outer_handle = router_processor->execute_atomdb_cmd("add_atom", payload);

    auto outer =
        dynamic_pointer_cast<atoms::Link>(AtomDBSingleton::get_instance()->get_atom(outer_handle));
    ASSERT_NE(outer, nullptr);
    EXPECT_TRUE(outer->is_toplevel);
    ASSERT_EQ(outer->targets.size(), 1u);

    auto inner =
        dynamic_pointer_cast<atoms::Link>(AtomDBSingleton::get_instance()->get_atom(outer->targets[0]));
    ASSERT_NE(inner, nullptr);
    EXPECT_FALSE(inner->is_toplevel);
    EXPECT_EQ(inner->custom_attributes.get<string>("metta_expression"), "(f a)");

    EXPECT_EQ(router_processor->execute_atomdb_cmd(
                  "delete_atom", json({{"handle", outer_handle}, {"delete_link_targets", true}}).dump()),
              "deleted");
}

TEST(BusCommandRouterProcessorTest, add_atom_invalid_custom_attribute_does_not_store_sibling) {
    const json add_atom = json::parse(
        R"json({"atom_type":"Link","targets":[{"atom_type":"Symbol","name":"partial_probe"},{"atom_type":"Symbol","name":"bad_probe","extra":[]}]})json");

    string error;
    auto proxy = HttpCommandProxyFactory::create(
        HttpCommandProxyFactory::ADD_ATOM, {{"add_atom", add_atom}}, error);
    EXPECT_EQ(proxy, nullptr);
    EXPECT_EQ(error, "params.add_atom.targets.extra must be a string, number or bool");

    auto router_processor = make_shared<BusCommandRouterProcessor>();
    auto db = AtomDBSingleton::get_instance();
    const atoms::Node partial("Symbol", "partial_probe");
    const atoms::Node bad("Symbol", "bad_probe");
    db->delete_atom(partial.handle(), false);
    db->delete_atom(bad.handle(), false);

    try {
        router_processor->execute_atomdb_cmd("add_atom", add_atom.dump());
        FAIL() << "array custom attribute must be rejected";
    } catch (const runtime_error& caught) {
        EXPECT_EQ(string(caught.what()), "add_atom.targets.extra must be a string, number or bool");
    }
    EXPECT_FALSE(db->node_exists(partial.handle()));
    EXPECT_FALSE(db->node_exists(bad.handle()));
}

TEST(BusCommandRouterProcessorTest, add_atom_missing_handle_does_not_store_nested_atom) {
    auto router_processor = make_shared<BusCommandRouterProcessor>();
    auto db = AtomDBSingleton::get_instance();

    const atoms::Node nested("Symbol", "missing_handle_nested_probe");
    const atoms::Node sibling("Symbol", "missing_handle_sibling_probe");
    const atoms::Node missing("Symbol", "missing_handle_absent_probe");
    db->delete_atom(nested.handle(), false);
    db->delete_atom(sibling.handle(), false);
    db->delete_atom(missing.handle(), false);
    ASSERT_FALSE(db->atom_exists(missing.handle()));

    const json nested_then_missing = {
        {"atom_type", "Expression"},
        {"targets",
         json::array({json{{"atom_type", "Symbol"}, {"name", "missing_handle_nested_probe"}},
                      missing.handle()})}};
    try {
        router_processor->execute_atomdb_cmd("add_atom", nested_then_missing.dump());
        FAIL() << "missing target handle must be rejected";
    } catch (const runtime_error& error) {
        EXPECT_EQ(string(error.what()), "add_atom.targets handle does not exist: " + missing.handle());
    }
    EXPECT_FALSE(db->node_exists(nested.handle()));

    const json sibling_then_nested_missing = {
        {"atom_type", "Expression"},
        {"targets",
         json::array(
             {json{{"atom_type", "Symbol"}, {"name", "missing_handle_sibling_probe"}},
              json{{"atom_type", "Expression"}, {"targets", json::array({missing.handle()})}}})}};
    try {
        router_processor->execute_atomdb_cmd("add_atom", sibling_then_nested_missing.dump());
        FAIL() << "nested missing target handle must be rejected";
    } catch (const runtime_error& error) {
        EXPECT_EQ(string(error.what()),
                  "add_atom.targets.targets handle does not exist: " + missing.handle());
    }
    EXPECT_FALSE(db->node_exists(sibling.handle()));
}

TEST(BusCommandRouterProcessorTest, add_atom_rejects_object_custom_attribute) {
    auto router_processor = make_shared<BusCommandRouterProcessor>();
    const string payload = R"({"atom_type":"Symbol","name":"x","metadata":{"source":"test"}})";

    try {
        router_processor->execute_atomdb_cmd("add_atom", payload);
        FAIL() << "nested custom attribute must be rejected";
    } catch (const runtime_error& error) {
        EXPECT_EQ(string(error.what()), "add_atom.metadata must be a string, number or bool");
    }
}

TEST(BusCommandRouterProcessorTest, http_add_nested_link) {
    auto router_processor = make_shared<BusCommandRouterProcessor>();
    string error;

    auto existing_proxy = HttpCommandProxyFactory::create(
        HttpCommandProxyFactory::ADD_ATOM,
        {{"add_atom", {{"atom_type", "Symbol"}, {"name", "\"existing\""}}}},
        error);
    ASSERT_NE(existing_proxy, nullptr) << error;
    const string existing_handle =
        router_processor->execute_atomdb_cmd("add_atom", existing_proxy->get_args()[1]);

    auto leaf_proxy =
        HttpCommandProxyFactory::create(HttpCommandProxyFactory::ADD_ATOM,
                                        {{"add_atom", {{"atom_type", "Symbol"}, {"name", "\"leaf\""}}}},
                                        error);
    ASSERT_NE(leaf_proxy, nullptr) << error;
    const string leaf_handle =
        router_processor->execute_atomdb_cmd("add_atom", leaf_proxy->get_args()[1]);

    const json params = {
        {"add_atom",
         {{"atom_type", "Expression"},
          {"custom_attribute_number", 0.2},
          {"targets",
           json::array({json{{"atom_type", "Symbol"},
                             {"name", "\"nested_human\""},
                             {"custom_attribute", "probe"}},
                        existing_handle,
                        json{{"atom_type", "Expression"},
                             {"targets",
                              json::array({json{{"atom_type", "Symbol"}, {"name", "\"inner_symbol\""}},
                                           leaf_handle})}}})}}}};

    auto add_proxy = HttpCommandProxyFactory::create(HttpCommandProxyFactory::ADD_ATOM, params, error);
    ASSERT_NE(add_proxy, nullptr) << error;

    const string handle = router_processor->execute_atomdb_cmd("add_atom", add_proxy->get_args()[1]);
    auto atom = AtomDBSingleton::get_instance()->get_atom(handle);
    auto link = std::dynamic_pointer_cast<atoms::Link>(atom);
    ASSERT_NE(link, nullptr);
    ASSERT_EQ(link->targets.size(), 3u);
    EXPECT_TRUE(link->is_toplevel);
    EXPECT_EQ(link->targets[1], existing_handle);
    EXPECT_DOUBLE_EQ(link->custom_attributes.get<double>("custom_attribute_number"), 0.2);

    auto nested_node = std::dynamic_pointer_cast<atoms::Node>(
        AtomDBSingleton::get_instance()->get_atom(link->targets[0]));
    ASSERT_NE(nested_node, nullptr);
    EXPECT_EQ(nested_node->name, "\"nested_human\"");
    EXPECT_FALSE(nested_node->is_toplevel);
    EXPECT_EQ(nested_node->custom_attributes.get<string>("custom_attribute"), "probe");

    auto nested_link = std::dynamic_pointer_cast<atoms::Link>(
        AtomDBSingleton::get_instance()->get_atom(link->targets[2]));
    ASSERT_NE(nested_link, nullptr);
    EXPECT_FALSE(nested_link->is_toplevel);
    ASSERT_EQ(nested_link->targets.size(), 2u);
    EXPECT_EQ(nested_link->targets[1], leaf_handle);

    auto inner_symbol = std::dynamic_pointer_cast<atoms::Node>(
        AtomDBSingleton::get_instance()->get_atom(nested_link->targets[0]));
    ASSERT_NE(inner_symbol, nullptr);
    EXPECT_EQ(inner_symbol->name, "\"inner_symbol\"");

    EXPECT_EQ(router_processor->execute_atomdb_cmd("delete_atom", json({{"handle", handle}}).dump()),
              "deleted");
    EXPECT_EQ(router_processor->execute_atomdb_cmd("delete_atom",
                                                   json({{"handle", nested_link->handle()}}).dump()),
              "deleted");
    EXPECT_EQ(router_processor->execute_atomdb_cmd("delete_atom",
                                                   json({{"handle", nested_node->handle()}}).dump()),
              "deleted");
    EXPECT_EQ(router_processor->execute_atomdb_cmd("delete_atom",
                                                   json({{"handle", inner_symbol->handle()}}).dump()),
              "deleted");
    EXPECT_EQ(
        router_processor->execute_atomdb_cmd("delete_atom", json({{"handle", existing_handle}}).dump()),
        "deleted");
    EXPECT_EQ(
        router_processor->execute_atomdb_cmd("delete_atom", json({{"handle", leaf_handle}}).dump()),
        "deleted");
}

TEST(HttpCommandProxyFactoryTest, create_query_sets_params_onto_proxy_defaults) {
    string error;
    const json params = {{"query", {{"tokens", json::array({"(Similarity \"human\" %C)"})}}},
                         {"populate_metta_mapping", true},
                         {"use_metta_as_query_tokens", "true"},
                         {"max_answers", 7}};

    auto proxy = HttpCommandProxyFactory::create(HttpCommandProxyFactory::QUERY, params, error);
    ASSERT_NE(proxy, nullptr) << error;
    EXPECT_EQ(proxy->get_args()[0], "query");
    EXPECT_EQ(proxy->get_args()[1], "(Similarity \"human\" $C)");
    EXPECT_TRUE(proxy->parameters.get<bool>(BaseQueryProxy::POPULATE_METTA_MAPPING));
    EXPECT_TRUE(proxy->parameters.get<bool>(BaseQueryProxy::USE_METTA_AS_QUERY_TOKENS));
    EXPECT_EQ(proxy->parameters.get<unsigned int>(BaseQueryProxy::MAX_ANSWERS), 7u);
}

TEST(HttpCommandProxyFactoryTest, create_query_preserves_percent_in_quoted_literals) {
    string error;
    const json params = {{"query", {{"tokens", json::array({"(Similarity \"50%\" %C)"})}}},
                         {"use_metta_as_query_tokens", true}};

    auto proxy = HttpCommandProxyFactory::create(HttpCommandProxyFactory::QUERY, params, error);
    ASSERT_NE(proxy, nullptr) << error;
    EXPECT_EQ(proxy->get_args()[1], "(Similarity \"50%\" $C)");
}

TEST(HttpCommandProxyFactoryTest, create_evolution_preserves_percent_in_query_and_correlation) {
    string error;
    const json params = {
        {"evolution",
         {{"query", {{"syntax", "metta"}, {"tokens", json::array({"(Similarity \"50%\" %C)"})}}},
          {"fitness_function_tag", "count_letter"},
          {"correlation_queries",
           json::array(
               {json({{"syntax", "metta"}, {"tokens", json::array({"(Evaluation \"100%\" %V1)"})}})})},
          {"correlation_replacements", json::array({json::array({json::array({"V1", "50%"})})})}}},
        {"use_metta_as_query_tokens", true}};

    auto proxy = HttpCommandProxyFactory::create(HttpCommandProxyFactory::EVOLUTION, params, error);
    ASSERT_NE(proxy, nullptr) << error;
    const string& arg = proxy->get_args()[1];
    EXPECT_NE(arg.find("(query (Similarity \"50%\" $C))"), string::npos);
    EXPECT_NE(arg.find("(Evaluation \"100%\" $V1)"), string::npos);
    EXPECT_NE(arg.find("\"50%\""), string::npos);
}

TEST(HttpCommandProxyFactoryTest, create_rejects_unknown_parameter) {
    string error;
    const json params = {{"query", {{"tokens", json::array({"(Similarity \"human\" %C)"})}}},
                         {"unknown_key", true}};

    auto proxy = HttpCommandProxyFactory::create(HttpCommandProxyFactory::QUERY, params, error);
    EXPECT_EQ(proxy, nullptr);
    EXPECT_NE(error.find("Unknown parameter"), string::npos);
}

TEST(HttpCommandProxyFactoryTest, create_rejects_unsupported_command) {
    string error;
    auto proxy = HttpCommandProxyFactory::create("nope", json::object(), error);
    EXPECT_EQ(proxy, nullptr);
    EXPECT_NE(error.find("Unsupported command"), string::npos);
}

TEST(HttpCommandProxyFactoryTest, create_evolution_builds_metta_arg_and_params) {
    string error;
    const json params = {
        {"evolution",
         {{"query", {{"syntax", "metta"}, {"tokens", json::array({"(Similarity \"human\" %C)"})}}},
          {"fitness_function_tag", "remote_fitness_function"},
          {"correlation_queries",
           json::array(
               {json({{"syntax", "metta"}, {"tokens", json::array({"(Evaluation %V1 %Concept)"})}})})},
          {"correlation_replacements", json::array({json::array({json::array({"V1", "Predicate"})})})},
          {"correlation_mappings",
           json::array(
               {json::array({json::array({"Concept", "Concept"}), json::array({">$0_1_2", "-"})})})}}},
        {"population_size", 50},
        {"max_generations", 3},
        {"use_metta_as_query_tokens", true},
        {"populate_metta_mapping", true}};

    auto proxy = HttpCommandProxyFactory::create(HttpCommandProxyFactory::EVOLUTION, params, error);
    ASSERT_NE(proxy, nullptr) << error;
    EXPECT_EQ(proxy->get_args()[0], "evolution");
    const string& arg = proxy->get_args()[1];
    EXPECT_NE(arg.find("(query (Similarity \"human\" $C))"), string::npos);
    EXPECT_NE(arg.find("(ff remote_fitness_function)"), string::npos);
    EXPECT_NE(arg.find("(cq ("), string::npos);
    EXPECT_NE(arg.find("(cr ("), string::npos);
    EXPECT_NE(arg.find("(cm ("), string::npos);
    EXPECT_EQ(proxy->parameters.get<unsigned int>("population_size"), 50u);
    EXPECT_EQ(proxy->parameters.get<unsigned int>("max_generations"), 3u);
    EXPECT_TRUE(proxy->parameters.get<bool>(BaseQueryProxy::USE_METTA_AS_QUERY_TOKENS));
}

TEST(HttpCommandProxyFactoryTest, create_evolution_requires_query_and_fitness_tag) {
    string error;
    auto missing_query =
        HttpCommandProxyFactory::create(HttpCommandProxyFactory::EVOLUTION,
                                        {{"evolution", {{"fitness_function_tag", "inference_toy"}}}},
                                        error);
    EXPECT_EQ(missing_query, nullptr);
    EXPECT_NE(error.find("params.evolution.query"), string::npos);

    auto missing_ff = HttpCommandProxyFactory::create(
        HttpCommandProxyFactory::EVOLUTION,
        {{"evolution",
          {{"query", {{"syntax", "metta"}, {"tokens", json::array({"(Similarity %A %B)"})}}}}}},
        error);
    EXPECT_EQ(missing_ff, nullptr);
    EXPECT_NE(error.find("fitness_function_tag"), string::npos);
}

TEST(HttpCommandProxyFactoryTest, create_evolution_rejects_fitness_tag_with_delimiters) {
    const json query = {{"syntax", "metta"}, {"tokens", json::array({"(Similarity %A %B)"})}};
    for (const string bad_tag : {"count letter", "count\tletter", "(count_letter)", "a\"b"}) {
        string error;
        auto proxy = HttpCommandProxyFactory::create(
            HttpCommandProxyFactory::EVOLUTION,
            {{"evolution", {{"query", query}, {"fitness_function_tag", bad_tag}}}},
            error);
        EXPECT_EQ(proxy, nullptr) << "tag accepted: " << bad_tag;
        EXPECT_NE(error.find("fitness_function_tag"), string::npos);
    }
}

TEST(HttpCommandProxyFactoryTest, create_evolution_quotes_link_template_tokens) {
    string error;
    const json params = {{"evolution",
                          {{"query",
                            {{"syntax", "link_template"},
                             {"tokens",
                              json::array({"LINK_TEMPLATE",
                                           "Expression",
                                           "3",
                                           "NODE",
                                           "Symbol",
                                           "Similarity",
                                           "VARIABLE",
                                           "v1",
                                           "VARIABLE",
                                           "v2"})}}},
                           {"fitness_function_tag", "count_letter"},
                           {"correlation_queries",
                            json::array({json({{"syntax", "link_template"},
                                               {"tokens",
                                                json::array({"LINK_TEMPLATE",
                                                             "Expression",
                                                             "3",
                                                             "NODE",
                                                             "Symbol",
                                                             "Inheritance",
                                                             "VARIABLE",
                                                             "v1",
                                                             "VARIABLE",
                                                             "v2"})}})})}}},
                         {"use_metta_as_query_tokens", false}};

    auto proxy = HttpCommandProxyFactory::create(HttpCommandProxyFactory::EVOLUTION, params, error);
    ASSERT_NE(proxy, nullptr) << error;
    const string& arg = proxy->get_args()[1];
    EXPECT_NE(arg.find("(query \"LINK_TEMPLATE Expression 3 NODE Symbol Similarity VARIABLE v1 "
                       "VARIABLE v2\")"),
              string::npos);
    EXPECT_NE(arg.find("(ff count_letter)"), string::npos);
    EXPECT_NE(arg.find("\"LINK_TEMPLATE Expression 3 NODE Symbol Inheritance VARIABLE v1 VARIABLE v2\""),
              string::npos);
    EXPECT_FALSE(proxy->parameters.get<bool>(BaseQueryProxy::USE_METTA_AS_QUERY_TOKENS));
}

TEST(HttpCommandProxyFactoryTest, create_evolution_requires_syntax) {
    string error;
    auto proxy =
        HttpCommandProxyFactory::create(HttpCommandProxyFactory::EVOLUTION,
                                        {{"evolution",
                                          {{"query", {{"tokens", json::array({"(Similarity %A %B)"})}}},
                                           {"fitness_function_tag", "count_letter"}}}},
                                        error);
    EXPECT_EQ(proxy, nullptr);
    EXPECT_NE(error.find(".syntax"), string::npos);
}

TEST(HttpCommandProxyFactoryTest, create_evolution_rejects_syntax_flag_mismatch) {
    string error;
    auto proxy = HttpCommandProxyFactory::create(
        HttpCommandProxyFactory::EVOLUTION,
        {{"evolution",
          {{"query",
            {{"syntax", "link_template"}, {"tokens", json::array({"LINK_TEMPLATE", "Expression"})}}},
           {"fitness_function_tag", "count_letter"}}},
         {"use_metta_as_query_tokens", true}},
        error);
    EXPECT_EQ(proxy, nullptr);
    EXPECT_NE(error.find("use_metta_as_query_tokens"), string::npos);
}

TEST(HttpCommandProxyFactoryTest, create_link_creation_builds_metta_arg_and_params) {
    string error;
    const json params = {
        {"link_creation",
         {{"query", {{"syntax", "metta"}, {"tokens", json::array({"(and (Concept \"50%\" %C1))"})}}},
          {"link_creator_tag", "and_two_predicates"}}},
        {"max_rounds", 3},
        {"link_creation_strength_threshold", 0.2},
        {"link_creator_extra_parameters", "spec-tokens"},
        {"use_metta_as_query_tokens", true}};

    auto proxy = HttpCommandProxyFactory::create(HttpCommandProxyFactory::LINK_CREATION, params, error);
    ASSERT_NE(proxy, nullptr) << error;
    EXPECT_EQ(proxy->get_args()[0], "link_creation");
    const string& arg = proxy->get_args()[1];
    EXPECT_NE(arg.find("(query (and (Concept \"50%\" $C1)))"), string::npos);
    EXPECT_NE(arg.find("(lc and_two_predicates)"), string::npos);
    EXPECT_EQ(proxy->parameters.get<unsigned int>(LinkCreationProxy::MAX_ROUNDS), 3u);
    EXPECT_DOUBLE_EQ(proxy->parameters.get<double>(LinkCreationProxy::LINK_CREATION_STRENGTH_THRESHOLD),
                     0.2);
    EXPECT_EQ(proxy->parameters.get<string>(LinkCreationProxy::LINK_CREATOR_EXTRA_PARAMETERS),
              "spec-tokens");
    EXPECT_TRUE(proxy->parameters.get<bool>(BaseQueryProxy::USE_METTA_AS_QUERY_TOKENS));
}

TEST(HttpCommandProxyFactoryTest, create_link_creation_quotes_link_template_tokens) {
    string error;
    const json params = {
        {"link_creation",
         {{"query",
           {{"syntax", "link_template"},
            {"tokens", json::array({"LINK_TEMPLATE", "Expression", "2", "VARIABLE", "C1"})}}},
          {"link_creator_tag", "customizable"}}},
        {"use_metta_as_query_tokens", false}};

    auto proxy = HttpCommandProxyFactory::create(HttpCommandProxyFactory::LINK_CREATION, params, error);
    ASSERT_NE(proxy, nullptr) << error;
    EXPECT_NE(proxy->get_args()[1].find(
                  "(query \"LINK_TEMPLATE Expression 2 VARIABLE C1\") (lc customizable)"),
              string::npos);
    EXPECT_FALSE(proxy->parameters.get<bool>(BaseQueryProxy::USE_METTA_AS_QUERY_TOKENS));
}

TEST(HttpCommandProxyFactoryTest, create_link_creation_rejects_multiple_metta_query_bodies) {
    string error;
    auto proxy = HttpCommandProxyFactory::create(
        HttpCommandProxyFactory::LINK_CREATION,
        {{"link_creation",
          {{"query", {{"syntax", "metta"}, {"tokens", json::array({"(Concept $A)", "(Concept $B)"})}}},
           {"link_creator_tag", "and_two_predicates"}}}},
        error);
    EXPECT_EQ(proxy, nullptr);
    EXPECT_NE(error.find("single expression"), string::npos);
}

TEST(HttpCommandProxyFactoryTest, create_link_creation_requires_query_and_tag) {
    string error;
    auto missing_query = HttpCommandProxyFactory::create(
        HttpCommandProxyFactory::LINK_CREATION,
        {{"link_creation", {{"link_creator_tag", "and_two_predicates"}}}},
        error);
    EXPECT_EQ(missing_query, nullptr);
    EXPECT_NE(error.find("params.link_creation.query"), string::npos);

    auto missing_tag = HttpCommandProxyFactory::create(
        HttpCommandProxyFactory::LINK_CREATION,
        {{"link_creation",
          {{"query", {{"syntax", "metta"}, {"tokens", json::array({"(Concept %C)"})}}}}}},
        error);
    EXPECT_EQ(missing_tag, nullptr);
    EXPECT_NE(error.find("link_creator_tag"), string::npos);
}

TEST(HttpCommandProxyFactoryTest, create_link_creation_rejects_tag_with_delimiters) {
    const json query = {{"syntax", "metta"}, {"tokens", json::array({"(Concept %C)"})}};
    for (const string bad_tag : {"and two", "and\ttwo", "(and_two)", "a\"b"}) {
        string error;
        auto proxy = HttpCommandProxyFactory::create(
            HttpCommandProxyFactory::LINK_CREATION,
            {{"link_creation", {{"query", query}, {"link_creator_tag", bad_tag}}}},
            error);
        EXPECT_EQ(proxy, nullptr) << "tag accepted: " << bad_tag;
        EXPECT_NE(error.find("link_creator_tag"), string::npos);
    }
}

TEST(HttpCommandProxyFactoryTest, create_link_creation_rejects_syntax_flag_mismatch) {
    string error;
    auto proxy = HttpCommandProxyFactory::create(
        HttpCommandProxyFactory::LINK_CREATION,
        {{"link_creation",
          {{"query",
            {{"syntax", "link_template"}, {"tokens", json::array({"LINK_TEMPLATE", "Expression"})}}},
           {"link_creator_tag", "customizable"}}},
         {"use_metta_as_query_tokens", true}},
        error);
    EXPECT_EQ(proxy, nullptr);
    EXPECT_NE(error.find("use_metta_as_query_tokens"), string::npos);
}

TEST(HttpCommandProxyFactoryTest, create_add_atom_builds_node_and_link_args) {
    string error;
    auto node_proxy = HttpCommandProxyFactory::create(
        HttpCommandProxyFactory::ADD_ATOM,
        {{"add_atom", {{"atom_type", "Symbol"}, {"name", "\"human\""}, {"custom_attribute", "probe"}}}},
        error);
    ASSERT_NE(node_proxy, nullptr) << error;
    EXPECT_EQ(node_proxy->get_args()[0], "add_atom");
    const json node_spec = json::parse(node_proxy->get_args()[1]);
    EXPECT_FALSE(node_spec.contains("kind"));
    EXPECT_EQ(node_spec["atom_type"], "Symbol");
    EXPECT_EQ(node_spec["name"], "\"human\"");
    EXPECT_EQ(node_spec["custom_attribute"], "probe");
    EXPECT_FALSE(node_spec.contains("is_toplevel"));

    auto link_proxy = HttpCommandProxyFactory::create(
        HttpCommandProxyFactory::ADD_ATOM,
        {{"add_atom",
          {{"atom_type", "Expression"},
           {"targets", json::array({"handle-a", json{{"atom_type", "Symbol"}, {"name", "\"human\""}}})},
           {"is_toplevel", true},
           {"custom_attribute_number", 0.9}}}},
        error);
    ASSERT_NE(link_proxy, nullptr) << error;
    const json link_spec = json::parse(link_proxy->get_args()[1]);
    EXPECT_FALSE(link_spec.contains("kind"));
    ASSERT_EQ(link_spec["targets"].size(), 2u);
    EXPECT_EQ(link_spec["targets"][0], "handle-a");
    EXPECT_EQ(link_spec["targets"][1]["atom_type"], "Symbol");
    EXPECT_EQ(link_spec["targets"][1]["name"], "\"human\"");
    EXPECT_TRUE(link_spec["is_toplevel"].get<bool>());
    EXPECT_DOUBLE_EQ(link_spec["custom_attribute_number"].get<double>(), 0.9);
}

TEST(HttpCommandProxyFactoryTest, create_add_atom_requires_name_or_targets) {
    string error;
    auto missing =
        HttpCommandProxyFactory::create(HttpCommandProxyFactory::ADD_ATOM, json::object(), error);
    EXPECT_EQ(missing, nullptr);
    EXPECT_NE(error.find("params.add_atom"), string::npos);

    auto both = HttpCommandProxyFactory::create(
        HttpCommandProxyFactory::ADD_ATOM,
        {{"add_atom",
          {{"atom_type", "Expression"}, {"name", "x"}, {"targets", json::array({"handle-a"})}}}},
        error);
    EXPECT_EQ(both, nullptr);
    EXPECT_NE(error.find("name"), string::npos);

    auto missing_shape = HttpCommandProxyFactory::create(
        HttpCommandProxyFactory::ADD_ATOM, {{"add_atom", {{"atom_type", "Expression"}}}}, error);
    EXPECT_EQ(missing_shape, nullptr);
    EXPECT_NE(error.find("name"), string::npos);

    auto bad_target = HttpCommandProxyFactory::create(
        HttpCommandProxyFactory::ADD_ATOM,
        {{"add_atom", {{"atom_type", "Expression"}, {"targets", json::array({1})}}}},
        error);
    EXPECT_EQ(bad_target, nullptr);
    EXPECT_NE(error.find("targets"), string::npos);

    auto bad_nested = HttpCommandProxyFactory::create(
        HttpCommandProxyFactory::ADD_ATOM,
        {{"add_atom",
          {{"atom_type", "Expression"},
           {"targets",
            json::array(
                {json{{"atom_type", "Symbol"}, {"name", "x"}, {"targets", json::array({"h"})}}})}}}},
        error);
    EXPECT_EQ(bad_nested, nullptr);
    EXPECT_NE(error.find("name"), string::npos);
}

TEST(HttpCommandProxyFactoryTest, create_add_and_delete_atom_accept_metta) {
    string error;
    auto add_proxy =
        HttpCommandProxyFactory::create(HttpCommandProxyFactory::ADD_ATOM,
                                        {{"add_atom", {{"metta", "(Similarity \"human\" \"monkey\")"}}}},
                                        error);
    ASSERT_NE(add_proxy, nullptr) << error;
    const json add_spec = json::parse(add_proxy->get_args()[1]);
    EXPECT_EQ(add_spec["metta"], "(Similarity \"human\" \"monkey\")");
    EXPECT_FALSE(add_spec.contains("kind"));

    auto with_attribute = HttpCommandProxyFactory::create(
        HttpCommandProxyFactory::ADD_ATOM,
        {{"add_atom", {{"metta", "(Similarity \"human\" \"monkey\")"}, {"custom_attribute", "probe"}}}},
        error);
    ASSERT_NE(with_attribute, nullptr) << error;
    const json attributed = json::parse(with_attribute->get_args()[1]);
    EXPECT_EQ(attributed["custom_attribute"], "probe");

    auto mixed = HttpCommandProxyFactory::create(
        HttpCommandProxyFactory::ADD_ATOM,
        {{"add_atom", {{"metta", "(Similarity \"human\" \"monkey\")"}, {"name", "human"}}}},
        error);
    EXPECT_EQ(mixed, nullptr);
    EXPECT_NE(error.find("metta"), string::npos);

    auto delete_proxy = HttpCommandProxyFactory::create(
        HttpCommandProxyFactory::DELETE_ATOM,
        {{"delete_atom",
          {{"metta", "(Similarity \"human\" \"monkey\")"}, {"delete_link_targets", false}}}},
        error);
    ASSERT_NE(delete_proxy, nullptr) << error;
    const json delete_spec = json::parse(delete_proxy->get_args()[1]);
    EXPECT_EQ(delete_spec["metta"], "(Similarity \"human\" \"monkey\")");
    EXPECT_FALSE(delete_spec["delete_link_targets"].get<bool>());

    auto both = HttpCommandProxyFactory::create(
        HttpCommandProxyFactory::DELETE_ATOM,
        {{"delete_atom", {{"metta", "(Similarity \"human\" \"monkey\")"}, {"handle", "abc"}}}},
        error);
    EXPECT_EQ(both, nullptr);
    EXPECT_NE(error.find("metta"), string::npos);
}

TEST(HttpCommandProxyFactoryTest, create_add_atom_metta_checks_toplevel_and_type) {
    string error;
    auto with_toplevel = HttpCommandProxyFactory::create(
        HttpCommandProxyFactory::ADD_ATOM,
        {{"add_atom", {{"metta", "(Similarity \"human\" \"monkey\")"}, {"is_toplevel", false}}}},
        error);
    ASSERT_NE(with_toplevel, nullptr) << error;
    const json spec = json::parse(with_toplevel->get_args()[1]);
    EXPECT_FALSE(spec["is_toplevel"].get<bool>());

    auto bad_toplevel = HttpCommandProxyFactory::create(
        HttpCommandProxyFactory::ADD_ATOM,
        {{"add_atom", {{"metta", "(Similarity \"human\" \"chimp\")"}, {"is_toplevel", "no"}}}},
        error);
    EXPECT_EQ(bad_toplevel, nullptr);
    EXPECT_EQ(error, "params.add_atom.is_toplevel must be a bool");

    auto bad_type = HttpCommandProxyFactory::create(
        HttpCommandProxyFactory::ADD_ATOM,
        {{"add_atom", {{"metta", "(Similarity \"human\" \"chimp\")"}, {"atom_type", 1}}}},
        error);
    EXPECT_EQ(bad_type, nullptr);
    EXPECT_EQ(error, "params.add_atom.metta cannot be combined with name, targets or atom_type");

    auto both = HttpCommandProxyFactory::create(
        HttpCommandProxyFactory::ADD_ATOM,
        {{"add_atom",
          {{"metta", "(Similarity \"human\" \"chimp\")"}, {"is_toplevel", "no"}, {"atom_type", 1}}}},
        error);
    EXPECT_EQ(both, nullptr);
    EXPECT_EQ(error, "params.add_atom.metta cannot be combined with name, targets or atom_type");
}

TEST(HttpCommandProxyFactoryTest, create_delete_atom_builds_arg) {
    string error;
    auto proxy = HttpCommandProxyFactory::create(
        HttpCommandProxyFactory::DELETE_ATOM,
        {{"delete_atom", {{"handle", "abc"}, {"delete_link_targets", true}}}},
        error);
    ASSERT_NE(proxy, nullptr) << error;
    EXPECT_EQ(proxy->get_args()[0], "delete_atom");
    const json spec = json::parse(proxy->get_args()[1]);
    EXPECT_EQ(spec["handle"], "abc");
    EXPECT_TRUE(spec["delete_link_targets"].get<bool>());

    auto missing = HttpCommandProxyFactory::create(
        HttpCommandProxyFactory::DELETE_ATOM, {{"delete_atom", json::object()}}, error);
    EXPECT_EQ(missing, nullptr);
    EXPECT_NE(error.find("handle"), string::npos);
}

// -----------------------------------------------------------------------------
// BusCommandRouterProxyStreamPoller (HTTP stream polling)

TEST(BusCommandRouterProxyStreamPollerTest, stream_emits_one_item_per_chunk_by_default) {
    auto proxy = make_shared<StreamTestProxy>();
    proxy->mark_routed();
    proxy->enqueue_answers(5);
    proxy->mark_finished();

    vector<json> chunks;
    auto on_chunk = [&](const json& chunk) { chunks.push_back(chunk); };

    const auto poll_result = BusCommandRouterProxyStreamPoller::poll_stream(
        proxy, "query", 1, nullptr, on_chunk, nullptr, nullptr);
    ASSERT_TRUE(poll_result.ok);
    EXPECT_FALSE(poll_result.is_count_only);
    EXPECT_EQ(chunks.size(), 5u);
    EXPECT_EQ(chunk_sizes(chunks), (vector<size_t>{1, 1, 1, 1, 1}));
    EXPECT_EQ(total_items(chunks), 5u);
    EXPECT_EQ(chunks.front()[0]["handles"][0][0], "answer-0");
}

TEST(BusCommandRouterProxyStreamPollerTest,
     streams_handles_when_use_metta_true_but_populate_metta_mapping_false) {
    auto proxy = make_shared<StreamTestProxy>();
    proxy->parameters[BaseQueryProxy::USE_METTA_AS_QUERY_TOKENS] = true;
    proxy->parameters[BaseQueryProxy::POPULATE_METTA_MAPPING] = false;
    proxy->mark_routed();

    QueryAnswer answer("7ec8526b8c8f15a6ac55273fedbf694f", 0.0);
    answer.assignment.assign("C", "181a19436acef495c8039a610be59603");
    vector<string> bundle = {answer.tokenize()};
    proxy->from_remote_peer(BaseQueryProxy::ANSWER_BUNDLE, bundle);
    proxy->mark_finished();

    vector<json> chunks;
    const auto poll_result = BusCommandRouterProxyStreamPoller::poll_stream(
        proxy,
        "query",
        1,
        nullptr,
        [&](const json& chunk) { chunks.push_back(chunk); },
        nullptr,
        nullptr);
    ASSERT_TRUE(poll_result.ok);
    ASSERT_EQ(chunks.size(), 1u);
    EXPECT_EQ(chunks[0][0]["handles"][0][0], "7ec8526b8c8f15a6ac55273fedbf694f");
    EXPECT_EQ(chunks[0][0]["assignment"]["C"], "181a19436acef495c8039a610be59603");
}

TEST(BusCommandRouterProxyTest, count_command_sets_total_and_marks_count_received) {
    auto proxy = make_shared<BusCommandRouterProxy>("query", "(Similarity $P $C)");

    ASSERT_TRUE(proxy->from_remote_peer(PatternMatchingQueryProxy::COUNT, {"14"}));
    EXPECT_EQ(proxy->get_count(), 14u);
    EXPECT_TRUE(proxy->count_received);
}

TEST(BusCommandRouterProxyTest, count_command_rejects_negative_and_invalid_count) {
    auto negative_proxy = make_shared<BusCommandRouterProxy>("query", "(Similarity $P $C)");
    EXPECT_THROW(negative_proxy->from_remote_peer(PatternMatchingQueryProxy::COUNT, {"-1"}),
                 runtime_error);

    auto invalid_proxy = make_shared<BusCommandRouterProxy>("query", "(Similarity $P $C)");
    EXPECT_THROW(invalid_proxy->from_remote_peer(PatternMatchingQueryProxy::COUNT, {"abc"}),
                 invalid_argument);
}

TEST(BusCommandRouterProxyStreamPollerTest, count_only_emits_total) {
    auto proxy = make_shared<StreamTestProxy>();
    proxy->mark_routed();
    proxy->from_remote_peer(PatternMatchingQueryProxy::COUNT, {"14"});
    proxy->mark_finished();

    vector<json> chunks;
    const auto poll_result = BusCommandRouterProxyStreamPoller::poll_stream(
        proxy,
        "query",
        1,
        nullptr,
        [&](const json& chunk) { chunks.push_back(chunk); },
        nullptr,
        nullptr);
    ASSERT_TRUE(poll_result.ok);
    EXPECT_TRUE(poll_result.is_count_only);
    EXPECT_EQ(poll_result.count_only_total, 14);
    ASSERT_EQ(chunks.size(), 1u);
    EXPECT_EQ(chunks[0], json::array({json("14")}));
}

TEST(BusCommandRouterProxyStreamPollerTest, streams_answers_when_count_flag_true_but_answers_arrive) {
    auto proxy = make_shared<StreamTestProxy>();
    proxy->parameters[PatternMatchingQueryProxy::COUNT_FLAG] = true;
    proxy->mark_routed();
    proxy->enqueue_answers(3);
    proxy->mark_finished();

    vector<json> chunks;
    const auto poll_result = BusCommandRouterProxyStreamPoller::poll_stream(
        proxy,
        "query",
        1,
        nullptr,
        [&](const json& chunk) { chunks.push_back(chunk); },
        nullptr,
        nullptr);
    ASSERT_TRUE(poll_result.ok);
    EXPECT_FALSE(poll_result.is_count_only);
    EXPECT_EQ(chunks.size(), 3u);
    EXPECT_EQ(total_items(chunks), 3u);
}

TEST(BusCommandRouterProxyStreamPollerTest, stream_groups_items_per_chunk) {
    auto proxy = make_shared<StreamTestProxy>();
    proxy->mark_routed();
    proxy->enqueue_answers(7);
    proxy->mark_finished();

    vector<json> chunks;
    auto on_chunk = [&](const json& chunk) { chunks.push_back(chunk); };

    const auto poll_result = BusCommandRouterProxyStreamPoller::poll_stream(
        proxy, "query", 3, nullptr, on_chunk, nullptr, nullptr);
    ASSERT_TRUE(poll_result.ok);
    EXPECT_FALSE(poll_result.is_count_only);
    EXPECT_EQ(chunks.size(), 3u);
    EXPECT_EQ(chunk_sizes(chunks), (vector<size_t>{3, 3, 1}));
    EXPECT_EQ(total_items(chunks), 7u);
}

TEST(BusCommandRouterProxyStreamPollerTest, rejects_zero_items_per_chunk) {
    auto proxy = make_shared<StreamTestProxy>();
    proxy->mark_routed();
    proxy->enqueue_answers(1);
    proxy->mark_finished();

    string error_message;
    auto on_error = [&](const string& message) { error_message = message; };

    const auto poll_result = BusCommandRouterProxyStreamPoller::poll_stream(
        proxy, "query", 0, nullptr, nullptr, on_error, nullptr);
    EXPECT_FALSE(poll_result.ok);
    EXPECT_NE(error_message.find("items_per_chunk"), string::npos);
}

TEST(BusCommandRouterProxyStreamPollerTest, get_and_set_emit_single_chunk) {
    auto get_proxy = make_shared<StreamTestProxy>();
    get_proxy->from_remote_peer(BusCommandRouterProxy::PARAMS_RESPONSE, {"params-body"});

    vector<json> get_chunks;
    const auto get_result = BusCommandRouterProxyStreamPoller::poll_stream(
        get_proxy,
        "get",
        1,
        nullptr,
        [&](const json& chunk) { get_chunks.push_back(chunk); },
        nullptr,
        nullptr);
    ASSERT_TRUE(get_result.ok);
    EXPECT_FALSE(get_result.is_count_only);
    ASSERT_EQ(get_chunks.size(), 1u);
    EXPECT_EQ(get_chunks[0], json::array({json("params-body")}));

    auto set_proxy = make_shared<StreamTestProxy>();
    set_proxy->from_remote_peer(BusCommandRouterProxy::SET_PARAM_ACK, {"ack-body"});

    vector<json> set_chunks;
    const auto set_result = BusCommandRouterProxyStreamPoller::poll_stream(
        set_proxy,
        "set",
        1,
        nullptr,
        [&](const json& chunk) { set_chunks.push_back(chunk); },
        nullptr,
        nullptr);
    ASSERT_TRUE(set_result.ok);
    EXPECT_FALSE(set_result.is_count_only);
    ASSERT_EQ(set_chunks.size(), 1u);
    EXPECT_EQ(set_chunks[0], json::array({json("ack-body")}));
}

TEST(BusCommandRouterProxyStreamPollerTest, get_and_set_reject_empty_response) {
    auto get_proxy = make_shared<StreamTestProxy>();
    get_proxy->mark_finished();

    string get_error;
    const auto get_result = BusCommandRouterProxyStreamPoller::poll_stream(
        get_proxy, "get", 1, nullptr, nullptr, [&](const string& msg) { get_error = msg; }, nullptr);
    EXPECT_FALSE(get_result.ok);
    EXPECT_NE(get_error.find("params response"), string::npos);

    auto set_proxy = make_shared<StreamTestProxy>();
    set_proxy->mark_finished();

    string set_error;
    const auto set_result = BusCommandRouterProxyStreamPoller::poll_stream(
        set_proxy, "set", 1, nullptr, nullptr, [&](const string& msg) { set_error = msg; }, nullptr);
    EXPECT_FALSE(set_result.ok);
    EXPECT_NE(set_error.find("parameter ack"), string::npos);
}

// -----------------------------------------------------------------------------
// HTTP API

TEST_F(CommandRouterHttpAPITest, ping_and_unknown_route) {
    auto res_ping = client().Get("/ping");
    ASSERT_TRUE(res_ping);
    EXPECT_EQ(res_ping->status, 200);
    EXPECT_EQ(res_ping->body, "PONG!");

    auto res_unknown = client().Get("/blah");
    ASSERT_TRUE(res_unknown);
    EXPECT_EQ(res_unknown->status, 404);
}

TEST_F(CommandRouterHttpAPITest, create_execution_returns_202) {
    auto res =
        client().Post("/command-router/executions", make_execution_body().dump(), "application/json");
    ASSERT_TRUE(res);
    EXPECT_EQ(res->status, 202);

    auto payload = json::parse(res->body);
    EXPECT_EQ(payload["status"], "pending");
}

TEST_F(CommandRouterHttpAPITest, create_execution_rejects_invalid_requests) {
    auto bad_json = client().Post("/command-router/executions", "{bad", "application/json");
    ASSERT_TRUE(bad_json);
    EXPECT_EQ(bad_json->status, 400);

    auto missing_field =
        client().Post("/command-router/executions", R"({"command":"query"})", "application/json");
    ASSERT_TRUE(missing_field);
    EXPECT_EQ(missing_field->status, 400);

    auto legacy_fields = client().Post(
        "/command-router/executions",
        json({{"command_type", "query"}, {"command_text", "(Similarity \"human\" %V)"}}).dump(),
        "application/json");
    ASSERT_TRUE(legacy_fields);
    EXPECT_EQ(legacy_fields->status, 400);

    auto bad_command = client().Post(
        "/command-router/executions", make_execution_body("set").dump(), "application/json");
    ASSERT_TRUE(bad_command);
    EXPECT_EQ(bad_command->status, 400);

    auto invalid_command = client().Post(
        "/command-router/executions", make_execution_body("invalid").dump(), "application/json");
    ASSERT_TRUE(invalid_command);
    EXPECT_EQ(invalid_command->status, 400);
}

TEST(CommandExecutionTest, stream_events_use_command_params_envelope) {
    CommandExecution exec(
        "exec-abc", "query", {{"query", {{"tokens", json::array({"(Similarity %V1 %V2)"})}}}});

    exec.mark_running();
    const json answer = {{"handles", json::array({json::array({"h1"})})}};
    exec.publish_chunk(1, json::array({answer}));
    exec.mark_completed(12, 1);

    size_t next_index = 0;
    bool stream_finished = false;
    auto running = exec.wait_next_event(next_index, chrono::milliseconds(10), stream_finished);
    ASSERT_TRUE(running.has_value());
    auto running_event = json::parse(*running);
    EXPECT_EQ(running_event["command"], CommandExecution::COMMAND_EXECUTION_STATUS);
    EXPECT_EQ(running_event["params"]["status"], "running");
    EXPECT_EQ(running_event["params"]["execution_id"], "exec-abc");

    auto answers = exec.wait_next_event(next_index, chrono::milliseconds(10), stream_finished);
    ASSERT_TRUE(answers.has_value());
    auto answers_event = json::parse(*answers);
    EXPECT_EQ(answers_event["command"], CommandExecution::COMMAND_QUERY_ANSWERS);
    EXPECT_EQ(answers_event["params"]["seq"], 1);
    EXPECT_EQ(answers_event["params"]["received_count"], 1);
    ASSERT_TRUE(answers_event["params"]["answers"].is_array());
    EXPECT_EQ(answers_event["params"]["answers"].size(), 1u);

    auto completed = exec.wait_next_event(next_index, chrono::milliseconds(10), stream_finished);
    ASSERT_TRUE(completed.has_value());
    auto completed_event = json::parse(*completed);
    EXPECT_EQ(completed_event["command"], CommandExecution::COMMAND_EXECUTION_STATUS);
    EXPECT_EQ(completed_event["params"]["status"], "completed");
    EXPECT_EQ(completed_event["params"]["total_items"], 1);
    EXPECT_EQ(completed_event["params"]["duration_ms"], 12);
}

TEST_F(CommandRouterHttpAPITest, get_execution_reports_running_then_unknown_returns_404) {
    auto create =
        client().Post("/command-router/executions", make_execution_body().dump(), "application/json");
    ASSERT_TRUE(create);
    ASSERT_EQ(create->status, 202);

    const auto execution_id = json::parse(create->body)["execution_id"].get<string>();

    string status;
    for (int attempt = 0; attempt < 20; ++attempt) {
        auto get_res = client().Get("/command-router/executions/" + execution_id);
        ASSERT_TRUE(get_res);
        ASSERT_EQ(get_res->status, 200);
        status = json::parse(get_res->body)["status"].get<string>();
        if (status == "running") {
            break;
        }
        Utils::sleep(100);
    }
    EXPECT_EQ(status, "running");

    auto unknown = client().Get("/command-router/executions/" + UNKNOWN_EXECUTION_ID);
    ASSERT_TRUE(unknown);
    EXPECT_EQ(unknown->status, 404);
}

TEST_F(CommandRouterHttpAPITest, cancel_running_execution_aborts_and_second_cancel_returns_409) {
    auto create =
        client().Post("/command-router/executions", make_execution_body().dump(), "application/json");
    ASSERT_TRUE(create);
    ASSERT_EQ(create->status, 202);

    const auto execution_id = json::parse(create->body)["execution_id"].get<string>();

    string status;
    for (int attempt = 0; attempt < 50; ++attempt) {
        auto get_res = client().Get("/command-router/executions/" + execution_id);
        ASSERT_TRUE(get_res);
        ASSERT_EQ(get_res->status, 200);
        status = json::parse(get_res->body)["status"].get<string>();
        if (status == "running") {
            break;
        }
        Utils::sleep(100);
    }
    ASSERT_EQ(status, "running");

    auto cancel =
        client().Post("/command-router/executions/" + execution_id + "/cancel", "", "application/json");
    ASSERT_TRUE(cancel);
    EXPECT_EQ(cancel->status, 200);

    for (int attempt = 0; attempt < 30; ++attempt) {
        auto get_res = client().Get("/command-router/executions/" + execution_id);
        ASSERT_TRUE(get_res);
        ASSERT_EQ(get_res->status, 200);
        status = json::parse(get_res->body)["status"].get<string>();
        if (status == "aborted") {
            break;
        }
        Utils::sleep(100);
    }
    EXPECT_EQ(status, "aborted");

    auto second_cancel =
        client().Post("/command-router/executions/" + execution_id + "/cancel", "", "application/json");
    ASSERT_TRUE(second_cancel);
    EXPECT_EQ(second_cancel->status, 409);
    EXPECT_EQ(json::parse(second_cancel->body)["status"], "aborted");
}

TEST_F(CommandRouterHttpAPIThreadPoolConcurrencyTest, running_executions_bounded_by_thread_pool_size) {
    vector<string> execution_ids;
    for (int i = 0; i < 4; ++i) {
        auto create =
            client().Post("/command-router/executions",
                          make_execution_body("query", SHORT_COMMAND_TEXT + std::to_string(i)).dump(),
                          "application/json");
        ASSERT_TRUE(create);
        ASSERT_EQ(create->status, 202);
        execution_ids.push_back(json::parse(create->body)["execution_id"].get<string>());
    }

    int max_observed_running = 0;
    for (int attempt = 0; attempt < 100; ++attempt) {
        int running_count = 0;
        for (const auto& execution_id : execution_ids) {
            auto get_res = client().Get("/command-router/executions/" + execution_id);
            ASSERT_TRUE(get_res);
            ASSERT_EQ(get_res->status, 200);
            if (json::parse(get_res->body)["status"].get<string>() == "running") {
                ++running_count;
            }
        }
        max_observed_running = std::max(max_observed_running, running_count);
        Utils::sleep(50);
    }

    EXPECT_GT(max_observed_running, 0);
    EXPECT_LE(max_observed_running, static_cast<int>(kThreadPoolSize));
}

TEST_F(CommandRouterHttpAPIParallelTest, parallel_queries_keep_params_and_answers_isolated) {
    constexpr int N = 20;
    vector<string> errors(N);

    auto worker = [&](int i) {
        const string token = "(Similarity \"c-" + std::to_string(i) + "\" %V)";
        const string expected_key = "(Similarity \"c-" + std::to_string(i) + "\" $V)";
        const unsigned int max_answers = 1u + static_cast<unsigned int>(i % 4);

        json body = {{"command", "query"},
                     {"params",
                      {{"query", {{"tokens", json::array({token})}}},
                       {"use_metta_as_query_tokens", true},
                       {"populate_metta_mapping", false},
                       {"max_answers", max_answers}}}};

        httplib::Client http(TEST_HOST, TEST_PORT_PARALLEL);
        http.set_connection_timeout(2);
        http.set_read_timeout(30);

        auto create = http.Post("/command-router/executions", body.dump(), "application/json");
        if (!create || create->status != 202) {
            errors[i] = "create failed";
            return;
        }
        const string id = json::parse(create->body)["execution_id"].get<string>();

        httplib::ws::WebSocketClient ws("ws://" + TEST_HOST + ":" + std::to_string(TEST_PORT_PARALLEL) +
                                        "/command-router/ws/" + id);
        if (!ws.is_valid() || !ws.connect()) {
            errors[i] = "ws connect failed";
            return;
        }
        ws.set_read_timeout(10, 0);

        vector<string> handles;
        string status;
        string msg;
        while (ws.read(msg)) {
            auto event = json::parse(msg);
            if (event.value("command", "") == CommandExecution::COMMAND_QUERY_ANSWERS) {
                for (const auto& answer : event["params"]["answers"]) {
                    handles.push_back(answer["handles"][0][0].get<string>());
                }
            } else if (event.value("command", "") == CommandExecution::COMMAND_EXECUTION_STATUS) {
                status = event["params"].value("status", "");
            }
        }
        ws.close();

        if (status != "completed") {
            errors[i] = "status=" + status;
            return;
        }
        if (handles.size() != max_answers) {
            errors[i] = "count got=" + std::to_string(handles.size()) +
                        " expected=" + std::to_string(max_answers);
            return;
        }
        for (unsigned int k = 0; k < max_answers; ++k) {
            const string expected = hash_string(expected_key + "#" + std::to_string(k));
            if (handles[k] != expected) {
                errors[i] = "handle mismatch at " + std::to_string(k) + " got=" + handles[k] +
                            " expected=" + expected;
                return;
            }
        }
    };

    vector<std::thread> threads;
    for (int i = 0; i < N; ++i) {
        threads.emplace_back(worker, i);
    }
    for (auto& t : threads) {
        t.join();
    }
    for (int i = 0; i < N; ++i) {
        EXPECT_TRUE(errors[i].empty()) << "client " << i << ": " << errors[i];
    }
}

TEST_F(CommandRouterHttpAPITest, websocket_streams_lifecycle_events) {
    {
        httplib::ws::WebSocketClient ws("ws://" + TEST_HOST + ":" + std::to_string(TEST_PORT) +
                                        "/command-router/ws/" + UNKNOWN_EXECUTION_ID);
        ASSERT_TRUE(ws.is_valid());
        ASSERT_TRUE(ws.connect());

        string msg;
        EXPECT_FALSE(ws.read(msg));
    }

    auto create =
        client().Post("/command-router/executions", make_execution_body().dump(), "application/json");
    ASSERT_TRUE(create);
    ASSERT_EQ(create->status, 202);

    const auto execution_id = json::parse(create->body)["execution_id"].get<string>();

    httplib::ws::WebSocketClient ws("ws://" + TEST_HOST + ":" + std::to_string(TEST_PORT) +
                                    "/command-router/ws/" + execution_id);
    ASSERT_TRUE(ws.is_valid());
    ASSERT_TRUE(ws.connect());
    ws.set_read_timeout(5, 0);

    bool saw_running = false;
    string msg;
    while (ws.read(msg)) {
        auto event = json::parse(msg);
        ASSERT_TRUE(event.contains("command"));
        ASSERT_TRUE(event.contains("params"));
        EXPECT_EQ(event["params"]["execution_id"].get<string>(), execution_id);
        if (event["command"] == CommandExecution::COMMAND_EXECUTION_STATUS &&
            event["params"].value("status", "") == "running") {
            saw_running = true;
            break;
        }
    }
    ws.close();
    EXPECT_TRUE(saw_running);

    client().Post("/command-router/executions/" + execution_id + "/cancel", "", "application/json");
}

// -----------------------------------------------------------------------------
// Singleton

TEST_F(CommandRouterHttpAPISingletonTest, provide_and_get_instance) {
    auto pool = make_shared<ThreadPool>("test_pool", 1);
    auto api = make_shared<CommandRouterHttpAPI>("localhost", 19002, pool, nullptr);
    CommandRouterHttpAPISingleton::provide(api);
    EXPECT_EQ(CommandRouterHttpAPISingleton::get_instance().get(), api.get());
}

TEST_F(CommandRouterHttpAPISingletonTest, init_after_provide_throws) {
    auto pool = make_shared<ThreadPool>("double_init_pool", 1);
    CommandRouterHttpAPISingleton::provide(
        make_shared<CommandRouterHttpAPI>("localhost", 19005, pool, nullptr));

    json raw = {{"http_api", {{"endpoint", "localhost:19005"}}}};
    EXPECT_THROW(
        CommandRouterHttpAPISingleton::init(JsonConfig(raw), make_shared<BusCommandRouterProcessor>()),
        runtime_error);
}

TEST_F(CommandRouterHttpAPIEvolutionTest, evolution_remote_fitness_round_trip) {
    const json body = {
        {"command", "evolution"},
        {"params",
         {{"evolution",
           {{"query", {{"syntax", "metta"}, {"tokens", json::array({"(Similarity \"human\" %C)"})}}},
            {"fitness_function_tag", FitnessFunctionRegistry::REMOTE_FUNCTION}}},
          {"use_metta_as_query_tokens", true},
          {"populate_metta_mapping", false},
          {"population_size", 1},
          {"max_generations", 1},
          {"max_bundle_size", 10}}}};

    auto create = client().Post("/command-router/executions", body.dump(), "application/json");
    ASSERT_TRUE(create);
    ASSERT_EQ(create->status, 202) << create->body;
    const string execution_id = json::parse(create->body)["execution_id"].get<string>();

    httplib::ws::WebSocketClient ws("ws://" + TEST_HOST + ":" + std::to_string(TEST_PORT_EVOLUTION) +
                                    "/command-router/ws/" + execution_id);
    ASSERT_TRUE(ws.is_valid());
    ASSERT_TRUE(ws.connect());
    ws.set_read_timeout(30, 0);

    bool saw_eval_fitness = false;
    bool saw_answer = false;
    string terminal_status;
    string msg;
    while (ws.read(msg)) {
        auto event = json::parse(msg);
        const string command = event.value("command", "");
        if (command == CommandExecution::COMMAND_EVAL_FITNESS) {
            saw_eval_fitness = true;
            const int seq = event["params"]["seq"].get<int>();
            ASSERT_TRUE(event["params"]["answers"].is_array());
            ASSERT_FALSE(event["params"]["answers"].empty());
            json response = {
                {"command", CommandExecution::COMMAND_EVAL_FITNESS_RESPONSE},
                {"params",
                 {{"execution_id", execution_id}, {"seq", seq}, {"fitness", json::array({0.42})}}}};
            ASSERT_TRUE(ws.send(response.dump()));
        } else if (command == CommandExecution::COMMAND_QUERY_ANSWERS) {
            saw_answer = true;
            ASSERT_FALSE(event["params"]["answers"].empty());
            EXPECT_NEAR(event["params"]["answers"][0]["strength"].get<double>(), 0.42, 1e-5);
        } else if (command == CommandExecution::COMMAND_EXECUTION_STATUS) {
            terminal_status = event["params"].value("status", "");
            if (terminal_status == "completed" || terminal_status == "error" ||
                terminal_status == "aborted") {
                break;
            }
        }
    }
    ws.close();

    EXPECT_TRUE(saw_eval_fitness);
    EXPECT_TRUE(saw_answer);
    EXPECT_EQ(terminal_status, "completed");
}

TEST_F(CommandRouterHttpAPILinkCreationTest, link_creation_streams_one_answer_and_completes) {
    const json body = {{"command", "link_creation"},
                       {"params",
                        {{"link_creation",
                          {{"query", {{"syntax", "metta"}, {"tokens", json::array({"(Concept %C)"})}}},
                           {"link_creator_tag", LinkCreatorRegistry::UNIT_TEST}}},
                         {"use_metta_as_query_tokens", true},
                         {"context", "default"}}}};

    auto create = client().Post("/command-router/executions", body.dump(), "application/json");
    ASSERT_TRUE(create);
    ASSERT_EQ(create->status, 202) << create->body;
    const string execution_id = json::parse(create->body)["execution_id"].get<string>();

    httplib::ws::WebSocketClient ws("ws://" + TEST_HOST + ":" + std::to_string(TEST_PORT_LINK_CREATION) +
                                    "/command-router/ws/" + execution_id);
    ASSERT_TRUE(ws.is_valid());
    ASSERT_TRUE(ws.connect());
    ws.set_read_timeout(30, 0);

    bool saw_answers = false;
    int answer_count = 0;
    string terminal_status;
    string msg;
    while (ws.read(msg)) {
        auto event = json::parse(msg);
        const string command = event.value("command", "");
        if (command == CommandExecution::COMMAND_QUERY_ANSWERS) {
            saw_answers = true;
            ASSERT_TRUE(event["params"]["answers"].is_array());
            answer_count += static_cast<int>(event["params"]["answers"].size());
        } else if (command == CommandExecution::COMMAND_EXECUTION_STATUS) {
            terminal_status = event["params"].value("status", "");
            if (terminal_status == "completed" || terminal_status == "error" ||
                terminal_status == "aborted") {
                EXPECT_EQ(event["params"].value("total_items", -1), 1);
                break;
            }
        }
    }
    ws.close();

    EXPECT_TRUE(saw_answers);
    EXPECT_EQ(answer_count, 1);
    EXPECT_EQ(terminal_status, "completed");
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    ::testing::AddGlobalTestEnvironment(new CommandRouterStreamTestEnvironment());
    return RUN_ALL_TESTS();
}
