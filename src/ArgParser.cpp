#include "ArgParser.h"

#include <cctype>
#include <stdexcept>

namespace lumu
{

    namespace
    {

        bool startsWithIgnoreCase(const std::string &s, const std::string &prefix)
        {
            if (s.size() < prefix.size())
                return false;
            for (std::size_t i = 0; i < prefix.size(); ++i)
            {
                if (std::tolower(static_cast<unsigned char>(s[i])) !=
                    std::tolower(static_cast<unsigned char>(prefix[i])))
                {
                    return false;
                }
            }
            return true;
        }

    }

    std::string usageString(const std::string &programName)
    {
        return "Usage: " + programName + " [/L:<log file path>] <monitor time in seconds>\n"
                                         "  /L:<log file path>   Optional. Read packets from an existing .pcap/.pcapng file\n"
                                         "                       instead of sniffing live traffic.\n"
                                         "  <monitor time in seconds>  Required. How long to monitor for (live mode),\n"
                                         "                       or the time window (from the first packet) to analyze\n"
                                         "                       when reading from a log file. Must be a positive integer.\n";
    }

    ProgramArgs parseArgs(int argc, char **argv)
    {
        ProgramArgs args;
        bool sawSeconds = false;

        for (int i = 1; i < argc; ++i)
        {
            std::string arg = argv[i];
            if (startsWithIgnoreCase(arg, "/L:"))
            {
                if (args.logFilePath.has_value())
                {
                    throw std::runtime_error("Duplicate /L: option");
                }
                std::string path = arg.substr(3);
                if (path.empty())
                {
                    throw std::runtime_error("/L: requires a file path (e.g. /L:capture.pcap)");
                }
                args.logFilePath = path;
                continue;
            }

            if (sawSeconds)
            {
                throw std::runtime_error("Unexpected extra argument: " + arg);
            }
            try
            {
                std::size_t consumed = 0;
                int value = std::stoi(arg, &consumed);
                if (consumed != arg.size())
                    throw std::invalid_argument("trailing characters");
                if (value <= 0)
                    throw std::invalid_argument("must be positive");
                args.monitorSeconds = value;
                sawSeconds = true;
            }
            catch (const std::exception &)
            {
                throw std::runtime_error("Invalid monitor time in seconds: '" + arg + "'");
            }
        }

        if (!sawSeconds)
        {
            throw std::runtime_error("Missing required argument: <monitor time in seconds>");
        }

        return args;
    }

}
