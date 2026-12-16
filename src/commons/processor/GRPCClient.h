#pragma once

#include <chrono>
#include <iostream>

#include "Processor.h"

#define GRPC_CHANNEL_CHECK_TIMEOUT_SECONDS ((unsigned int) 60)

using namespace std;

namespace processor {

/**
 *
 */
template <typename T>
class GRPCClient : public Processor {
   public:
    GRPCClient(const string& server_endpoint) {
        this->server_endpoint = server_endpoint;
        this->stub = nullptr;
        this->channel = nullptr;
    }

    virtual ~GRPCClient();

    virtual void setup() {
        this->channel = grpc::CreateChannel(this->server_endpoint, grpc::InsecureChannelCredentials());
        check_channel();
        this->stub =
            T::NewStub(grpc::CreateChannel(this->server_endpoint, grpc::InsecureChannelCredentials()));
        Processor::setup();
    }

    virtual void start() { Processor::start(); }

    virtual void stop() {
        this->stub = nullptr;
        this->channel = nullptr;
        Processor::stop();
    }

    std::unique_ptr<T::Stub>& get_stub() {
        if (is_running()) {
            return this->stub;
        } else {
            Utils::error("GRPC client is not running");
            return nullptr;
        }
    }

   private:
    bool channel_is_ok(gpr_timespec deadline) {
        grpc_connectivity_state state = this->channel->GetState(true);
        while (state != GRPC_CHANNEL_READY) {
            if (!this->channel->WaitForStateChange(state, deadline)) {
                return false;
            }
            state = this->channel->GetState(false);
        }
        return true;
    }

    void check_channel() {
        auto deadline =
            std::chrono::system_clock::now() + std::chrono::seconds(GRPC_CHANNEL_CHECK_TIMEOUT_SECONDS);
        gpr_timespec timeout = grpc::ChronoTimestampToTimespec(deadline);
        if (channel_is_ok(this->channel.get(), timeout)) {
            LOG_DEBUG("Connected to GRPC server at " + this->server_endpoint);
        } else {
            Utils::error("Couldn't connect to GRPC server at " this->server_endpoint);
        }
    }

    std::unique_ptr<T::Stub> stub;
    shared_ptr<grpc::Channel> channel;
    string server_endpoint;
    mutex api_mutex;
};

}  // namespace processor
