#pragma once

#include <cstdlib>
#include <string>
#include <vector>
#include <optional>
#include "VNNLibExport.h"

namespace vnnlib::solver {
    struct ProcessResult {
        std::string stdoutText;
        std::string stderrText;
        std::optional<int> exitCode;
        bool exitedNormally;
        // Set if the process could not be started, to the operating system's description of why
        std::optional<std::string> launchError;
        // Set if the process was terminated by a signal (POSIX only), to the signal number
        std::optional<int> signal;
    };

    ProcessResult runProcess(
        const std::string& executable,
        const std::vector<std::string>& arguments
    );
}