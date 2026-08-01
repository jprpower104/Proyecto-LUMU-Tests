#include "HttpMonitor.h"

#include <pcapplusplus/Logger.h>
#include <pcapplusplus/PcapFileDevice.h>
#include <pcapplusplus/PcapLiveDevice.h>
#include <pcapplusplus/PcapLiveDeviceList.h>
#include <pcapplusplus/RawPacket.h>

#include <cctype>
#include <chrono>
#include <cstdio>
#include <stdexcept>
#include <thread>

namespace lumu
{

    namespace
    {

        constexpr size_t kMaxPendingBufferBytes = 64 * 1024;

        const char *const kHttpMethods[] = {"GET", "POST", "HEAD", "PUT", "DELETE",
                                            "PATCH", "OPTIONS", "TRACE", "CONNECT"};

        bool looksLikeRequestLine(const std::string &line)
        {
            auto sp = line.find(' ');
            if (sp == std::string::npos)
                return false;
            std::string method = line.substr(0, sp);
            for (const char *m : kHttpMethods)
            {
                if (method == m)
                    return true;
            }
            return false;
        }

        std::string trim(const std::string &s)
        {
            auto b = s.find_first_not_of(" \t");
            if (b == std::string::npos)
                return "";
            auto e = s.find_last_not_of(" \t\r");
            return s.substr(b, e - b + 1);
        }

        std::string stripPort(const std::string &host)
        {
            if (!host.empty() && host.front() == '[')
                return host;
            auto pos = host.rfind(':');
            if (pos == std::string::npos || pos + 1 == host.size())
                return host;
            for (size_t i = pos + 1; i < host.size(); ++i)
            {
                if (!std::isdigit(static_cast<unsigned char>(host[i])))
                    return host;
            }
            return host.substr(0, pos);
        }

    }

    HttpMonitor::HttpMonitor(ProgramArgs args)
        : args_(std::move(args)),
          tcpReassembly_(&HttpMonitor::messageReadyTrampoline, this, nullptr, &HttpMonitor::connectionEndTrampoline)
    {
        pcpp::Logger::getInstance().suppressLogs();
    }

    HostHistogram HttpMonitor::run()
    {
        if (args_.logFilePath)
        {
            runOffline();
        }
        else
        {
            runLive();
        }
        return histogram_;
    }

    std::string HttpMonitor::chooseLiveDevice()
    {
        const auto &devices = pcpp::PcapLiveDeviceList::getInstance().getPcapLiveDevicesList();
        if (devices.empty())
        {
            throw std::runtime_error("No network interfaces found");
        }
        pcpp::PcapLiveDevice *fallback = nullptr;
        for (auto *dev : devices)
        {
            if (dev->getName() != "lo")
                return dev->getName();
            fallback = dev;
        }
        return fallback->getName();
    }

    void HttpMonitor::runLive()
    {
        std::string devName = chooseLiveDevice();
        pcpp::PcapLiveDevice *device = pcpp::PcapLiveDeviceList::getInstance().getPcapLiveDeviceByName(devName);
        if (!device)
        {
            throw std::runtime_error("Could not find network interface '" + devName + "'");
        }
        if (!device->open())
        {
            throw std::runtime_error(
                "Could not open interface '" + devName +
                "' for capture. Live capture needs elevated privileges: run as root, "
                "e.g. 'sudo ./http_monitor 60', or grant the binary capabilities with "
                "'sudo setcap cap_net_raw,cap_net_admin=eip ./http_monitor'.");
        }

        if (!device->setFilter("tcp port 80"))
        {
            std::fprintf(stderr, "Warning: failed to set capture filter, capturing all traffic instead\n");
        }

        std::fprintf(stderr, "Monitoring HTTP traffic on interface '%s' for %d second(s)...\n", devName.c_str(),
                     args_.monitorSeconds);

        if (!device->startCapture(&HttpMonitor::livePacketTrampoline, this))
        {
            device->close();
            throw std::runtime_error("Failed to start capture on interface '" + devName + "'");
        }

        std::this_thread::sleep_for(std::chrono::seconds(args_.monitorSeconds));

        device->stopCapture();
        device->close();
        tcpReassembly_.closeAllConnections();
    }

    void HttpMonitor::runOffline()
    {
        const std::string &path = *args_.logFilePath;
        pcpp::IFileReaderDevice *reader = pcpp::IFileReaderDevice::getReader(path);
        if (!reader)
        {
            throw std::runtime_error("Unrecognized log file format: " + path);
        }
        if (!reader->open())
        {
            delete reader;
            throw std::runtime_error("Could not open log file: " + path);
        }

        std::fprintf(stderr, "Reading packets from '%s' (analyzing a %d second window from the first packet)...\n",
                     path.c_str(), args_.monitorSeconds);

        pcpp::RawPacket rawPacket;
        while (reader->getNextPacket(rawPacket))
        {
            timespec ts = rawPacket.getPacketTimeStamp();
            if (!haveFirstPacketTime_)
            {
                firstPacketTime_ = ts;
                haveFirstPacketTime_ = true;
            }
            else
            {
                double elapsed = static_cast<double>(ts.tv_sec - firstPacketTime_.tv_sec) +
                                 static_cast<double>(ts.tv_nsec - firstPacketTime_.tv_nsec) / 1e9;
                if (elapsed > static_cast<double>(args_.monitorSeconds))
                    break;
            }
            handleRawPacket(&rawPacket);
        }

        tcpReassembly_.closeAllConnections();
        reader->close();
        delete reader;
    }

    void HttpMonitor::handleRawPacket(pcpp::RawPacket *rawPacket) { tcpReassembly_.reassemblePacket(rawPacket); }

    void HttpMonitor::onMessageReady(int8_t side, const pcpp::TcpStreamData &tcpData)
    {
        const auto &conn = tcpData.getConnectionData();
        uint64_t key = (static_cast<uint64_t>(conn.flowKey) << 1) | (static_cast<uint64_t>(side) & 1u);
        std::string &buffer = streamBuffers_[key];
        buffer.append(reinterpret_cast<const char *>(tcpData.getData()), tcpData.getDataLength());
        extractRequestsFromBuffer(buffer);
        if (buffer.size() > kMaxPendingBufferBytes)
        {
            buffer.clear();
        }
    }

    void HttpMonitor::onConnectionEnd(const pcpp::ConnectionData &connectionData)
    {
        uint64_t base = static_cast<uint64_t>(connectionData.flowKey) << 1;
        streamBuffers_.erase(base);
        streamBuffers_.erase(base | 1);
    }

    void HttpMonitor::extractRequestsFromBuffer(std::string &buffer)
    {
        for (;;)
        {
            auto headerEnd = buffer.find("\r\n\r\n");
            if (headerEnd == std::string::npos)
                return;

            std::string headerBlock = buffer.substr(0, headerEnd);
            size_t consumed = headerEnd + 4;

            auto firstLineEnd = headerBlock.find("\r\n");
            std::string requestLine = (firstLineEnd == std::string::npos) ? headerBlock : headerBlock.substr(0, firstLineEnd);

            if (looksLikeRequestLine(requestLine))
            {
                std::string host;
                size_t lineStart = (firstLineEnd == std::string::npos) ? headerBlock.size() : firstLineEnd + 2;
                while (lineStart < headerBlock.size())
                {
                    size_t lineEnd = headerBlock.find("\r\n", lineStart);
                    if (lineEnd == std::string::npos)
                        lineEnd = headerBlock.size();
                    std::string line = headerBlock.substr(lineStart, lineEnd - lineStart);
                    if (line.size() > 5)
                    {
                        std::string name = line.substr(0, 5);
                        for (auto &c : name)
                            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                        if (name == "host:")
                        {
                            host = trim(line.substr(5));
                            break;
                        }
                    }
                    lineStart = lineEnd + 2;
                }

                if (host.empty())
                {
                    // "GET http://host/path HTTP/1.1"
                    auto sp1 = requestLine.find(' ');
                    auto sp2 = (sp1 == std::string::npos) ? std::string::npos : requestLine.find(' ', sp1 + 1);
                    if (sp1 != std::string::npos && sp2 != std::string::npos)
                    {
                        std::string target = requestLine.substr(sp1 + 1, sp2 - sp1 - 1);
                        static const std::string scheme = "http://";
                        if (target.compare(0, scheme.size(), scheme) == 0)
                        {
                            auto hostStart = scheme.size();
                            auto hostEndPos = target.find_first_of("/:", hostStart);
                            if (hostEndPos == std::string::npos)
                                hostEndPos = target.size();
                            host = target.substr(hostStart, hostEndPos - hostStart);
                        }
                    }
                }

                if (!host.empty())
                {
                    histogram_.recordRequest(stripPort(host));
                }
            }

            buffer.erase(0, consumed);
        }
    }

    void HttpMonitor::messageReadyTrampoline(int8_t side, const pcpp::TcpStreamData &tcpData, void *cookie)
    {
        reinterpret_cast<HttpMonitor *>(cookie)->onMessageReady(side, tcpData);
    }

    void HttpMonitor::connectionEndTrampoline(const pcpp::ConnectionData &connectionData,
                                              pcpp::TcpReassembly::ConnectionEndReason reason, void *cookie)
    {
        (void)reason;
        reinterpret_cast<HttpMonitor *>(cookie)->onConnectionEnd(connectionData);
    }

    void HttpMonitor::livePacketTrampoline(pcpp::RawPacket *packet, pcpp::PcapLiveDevice * /*dev*/, void *cookie)
    {
        reinterpret_cast<HttpMonitor *>(cookie)->handleRawPacket(packet);
    }

}