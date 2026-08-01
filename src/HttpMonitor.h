#pragma once

#include "ArgParser.h"
#include "HostHistogram.h"

#include <pcapplusplus/TcpReassembly.h>

#include <cstdint>
#include <ctime>
#include <string>
#include <unordered_map>

namespace pcpp
{
    class RawPacket;
    class PcapLiveDevice;
}

namespace lumu
{
    class HttpMonitor
    {
    public:
        explicit HttpMonitor(ProgramArgs args);
        HostHistogram run();

    private:
        ProgramArgs args_;
        HostHistogram histogram_;
        pcpp::TcpReassembly tcpReassembly_;
        std::unordered_map<uint64_t, std::string> streamBuffers_;
        bool haveFirstPacketTime_ = false;
        timespec firstPacketTime_{};

        void runLive();
        void runOffline();

        std::string chooseLiveDevice();
        void handleRawPacket(pcpp::RawPacket *rawPacket);

        void onMessageReady(int8_t side, const pcpp::TcpStreamData &tcpData);
        void onConnectionEnd(const pcpp::ConnectionData &connectionData);
        void extractRequestsFromBuffer(std::string &buffer);

        static void messageReadyTrampoline(int8_t side, const pcpp::TcpStreamData &tcpData, void *cookie);
        static void connectionEndTrampoline(const pcpp::ConnectionData &connectionData,
                                            pcpp::TcpReassembly::ConnectionEndReason reason, void *cookie);
        static void livePacketTrampoline(pcpp::RawPacket *packet, pcpp::PcapLiveDevice *dev, void *cookie);
    };

}
