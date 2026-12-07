#include "Error.hpp"
#include "ProcessRunner.h"
#include <atomic>
#include <iostream>
#include <optional>
#include <thread>
#include <vector>

#ifdef _WIN32
    const std::string newline = "\r\n";
#else
    const std::string newline = "\n";
#endif

using namespace vnnlib::solver;

vnnlib::solver::ProcessResult res;

bool checkResult(const std::string& expected_stdout, const std::string& expected_stderr, std::optional<int> expected_exitcode, bool expected_exit) {
    if (res.stdoutText != expected_stdout) {
        std::cerr << "Unexpected result for stdout. Got " << res.stdoutText << " but expected " << expected_stdout << '\n';
        return false;
    }

    if (res.stderrText != expected_stderr) {
        std::cerr << "Unexpected result for stderr. Got " << res.stderrText << " but expected " << expected_stderr << '\n';
        return false;
    }

    if (res.exitCode != expected_exitcode) {
        std::cerr << "Unexpected result for exit code. Got " << res.exitCode.value_or(255) << " but expected " << expected_exitcode.value_or(255) << '\n';
        return false;
    }

    if (res.exitedNormally != expected_exit) {
        std::cerr << std::boolalpha << "Unexpected result for expected exit. Got " << res.exitedNormally << " but expected " << expected_exit << '\n';
        return false;
    }

    return true;
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        std::cerr << "Expected process path\n";
        return 1;
    }

    std::string process = argv[1];

    res = vnnlib::solver::runProcess("NotAProcess", {});
    if (!checkResult("", "", std::nullopt, false)) return 1;

    res = vnnlib::solver::runProcess(process, {});
    if (!checkResult("", "Usage: " + process + " <exit_code>" + newline, 1, true)) return 1;

    res = vnnlib::solver::runProcess(process, {"invalidargument"});
    if (!checkResult("This is a test process" + newline, "This is some error text", 1, true)) return 1;

    res = vnnlib::solver::runProcess(process, {"2", "these", "are", "arguments"});
    if (!checkResult("This is a test processthese are arguments " + newline, "This is some error text", 2, true)) return 1;

    res = vnnlib::solver::runProcess(process, {"100", "these", "are", "arguments"});
    if (!checkResult("This is a test processthese are arguments " + newline, "This is some error text", 100, true)) return 1;

    // Concurrent calls must each see only their own child's output and exit code
    std::atomic<bool> concurrentFailure{false};
    std::vector<std::thread> threads;
    for (int t = 0; t < 8; t++) {
        threads.emplace_back([&, t]() {
            const int exitCode = t + 2;
            const std::string marker = "thread" + std::to_string(t);
            for (int i = 0; i < 25; i++) {
                ProcessResult r = vnnlib::solver::runProcess(process, {std::to_string(exitCode), marker});
                if (!r.exitedNormally || r.exitCode != exitCode ||
                    r.stdoutText != "This is a test process" + marker + " " + newline ||
                    r.stderrText != "This is some error text") {
                    concurrentFailure = true;
                }
            }
        });
    }
    for (auto& thread : threads) thread.join();
    if (concurrentFailure) {
        std::cerr << "Concurrent runProcess calls returned another call's result\n";
        return 1;
    }
}