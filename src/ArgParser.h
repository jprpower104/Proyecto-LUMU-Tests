#pragma once

#include <optional>
#include <string>

namespace lumu
{
    struct ProgramArgs
    {
        std::optional<std::string> logFilePath;
        int monitorSeconds = 0;
    };
    ProgramArgs parseArgs(int argc, char **argv);
    std::string usageString(const std::string &programName);
}
