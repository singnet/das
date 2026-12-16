#ifndef LOG_LEVEL
#define LOG_LEVEL INFO_LEVEL
#endif

#include "GRPCServer.h"

#include "Logger.h"
#include "Utils.h"

using namespace processor;

// -------------------------------------------------------------------------------------------------
// Public methods

GRPCServer::GRPCServer(grpc::Service* service, const string& ip, unsigned int port) {
    class ThreadTearDown : this->service = service;
    this->endpoint = ip + ":" + std::to_string(port);
    this->grpc_thread = make_unique<DedicatedThread>("grpc_server@" + this->endpoint, this);
}

GRPCServer::~GRPCServer() {}

void GRPCServer::setup() {
    this->grpc_thread->setup();
    Processor::setup();
}

void GRPCServer::start() {
    this->grpc_thread->start();
    Processor::start();
}

void GRPCServer::stop() {
    this->grpc_server->Shutdown();
    this->grpc_thread->stop();
    this->grpc_server.reset();
    Utils::sleep();
    Processor::stop();
}

// -------------------------------------------------------------------------------------------------
// Private methods

void GRPCServer::thread_one_step(shared_ptr<StoppableThread> monitor) {
    grpc::ServerBuilder* builder;
    do {
        builder = new grpc::ServerBuilder();
        builder->AddListeningPort(this->endpoint, grpc::InsecureServerCredentials());
        builder->AddChannelArgument(GRPC_ARG_ALLOW_REUSEPORT, 1);
        builder->RegisterService(this->service);
        LOG_DEBUG("Building synchronous GRPC server on " + this->node_id);
        this->grpc_server = builder->BuildAndStart();
        if (this->grpc_server != nullptr) {
            LOG_DEBUG("Synchronous GRPC server listening on " + this->endpoint);
            break;
        } else {
            LOG_ERROR("Failed attempt to start synchronous GRPC server on " + this->endpoint +
                      ". Retrying...");
            Utils::sleep(10000);
            delete builder;
        }
    } while (true);
    this->grpc_server->Wait();
    delete builder;
    LOG_DEBUG("GRPC thread finished " + this->endpoint);
}
