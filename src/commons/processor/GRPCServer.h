#pragma once

#include <memory>

#include "DedicatedThread.h"
#include "Processor.h"

using namespace std;

namespace processor {

/**
 *
 */
class GRPCServer : public Processor, ThreadMethod {
   public:
    GRPCServer(grpc::Service* service, const string& ip, unsigned int port);
    ~GRPCServer();

    virtual void setup();
    virtual void start();
    virtual void stop();

   private:
    unique_ptr<DedicatedThread> grpc_thread;
    unique_ptr<grpc::Server> grpc_server;
    string endpoint;
};

}  // namespace processor
