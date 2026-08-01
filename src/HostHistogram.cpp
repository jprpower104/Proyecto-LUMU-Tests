#include "HostHistogram.h"

#include <algorithm>
#include <queue>
#include <sstream>

namespace lumu
{

    void HostHistogram::recordRequest(const std::string &host)
    {
        ++counts_[host];
        ++totalRequests_;
    }

    namespace
    {

        bool isBetter(const HostHistogram::Entry &a, const HostHistogram::Entry &b)
        {
            if (a.count != b.count)
                return a.count > b.count;
            return a.host < b.host;
        }

    } // namespace

    std::vector<HostHistogram::Entry> HostHistogram::topHosts(std::size_t topN) const
    {
        auto worseThanHeapTop = [](const Entry &heapTop, const Entry &candidate)
        {
            return isBetter(heapTop, candidate);
        };
        std::priority_queue<Entry, std::vector<Entry>, decltype(worseThanHeapTop)> heap(worseThanHeapTop);

        for (const auto &[host, count] : counts_)
        {
            Entry candidate{host, count};
            if (heap.size() < topN)
            {
                heap.push(candidate);
            }
            else if (isBetter(candidate, heap.top()))
            {
                heap.pop();
                heap.push(candidate);
            }
        }

        std::vector<Entry> result;
        result.reserve(heap.size());
        while (!heap.empty())
        {
            result.push_back(heap.top());
            heap.pop();
        }
        std::reverse(result.begin(), result.end());
        return result;
    }

    namespace
    {

        std::size_t starsForCount(std::size_t count)
        {
            if (count == 0)
                return 0;
            if (count <= 20)
                return 1;
            return 2 + (count - 21) / 10;
        }

    }

    std::string renderAsciiHistogram(const std::vector<HostHistogram::Entry> &entries)
    {
        if (entries.empty())
            return {};

        std::size_t maxHostLen = 0;
        for (const auto &e : entries)
        {
            maxHostLen = std::max(maxHostLen, e.host.size());
        }

        std::ostringstream out;
        for (const auto &e : entries)
        {
            out << e.host << std::string(maxHostLen - e.host.size() + 2, ' ') << e.count << "  "
                << std::string(starsForCount(e.count), '*') << '\n';
        }
        return out.str();
    }

}
