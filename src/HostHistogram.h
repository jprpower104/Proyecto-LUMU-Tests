#pragma once

#include <cstddef>
#include <string>
#include <unordered_map>
#include <vector>

namespace lumu {

class HostHistogram {
public:
    struct Entry {
        std::string host;
        std::size_t count;
    };

    void recordRequest(const std::string& host);

    std::size_t totalRequests() const { return totalRequests_; }
    std::size_t distinctHosts() const { return counts_.size(); }

    std::vector<Entry> topHosts(std::size_t topN) const;

private:
    std::unordered_map<std::string, std::size_t> counts_;
    std::size_t totalRequests_ = 0;
};

std::string renderAsciiHistogram(const std::vector<HostHistogram::Entry>& entries);

}