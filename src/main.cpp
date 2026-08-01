#include "ArgParser.h"
#include "HttpMonitor.h"

#include <cstdio>
#include <exception>

int main(int argc, char** argv) {
    lumu::ProgramArgs args;
    try {
        args = lumu::parseArgs(argc, argv);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Error: %s\n\n%s", e.what(), lumu::usageString(argv[0]).c_str());
        return 1;
    }

    lumu::HostHistogram histogram;
    try {
        lumu::HttpMonitor monitor(args);
        histogram = monitor.run();
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Error: %s\n", e.what());
        return 1;
    }

    std::printf("\n=== HTTP Monitor Summary ===\n");
    std::printf("Total HTTP requests detected: %zu\n", histogram.totalRequests());
    std::printf("Distinct hosts requested:     %zu\n\n", histogram.distinctHosts());

    auto top = histogram.topHosts(10);
    if (top.empty()) {
        std::printf("No HTTP requests were observed.\n");
    } else {
        std::printf("Top %zu requested hosts:\n", top.size());
        std::printf("%s", lumu::renderAsciiHistogram(top).c_str());
    }

    return 0;
}
