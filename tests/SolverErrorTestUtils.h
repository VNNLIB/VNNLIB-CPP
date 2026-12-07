#pragma once

#include "Solver.h"
#include <functional>
#include <iostream>
#include <optional>
#include <string>

// Checks that `call` throws a SolverException of the given kind, at the given output line (for OutputMalformed),
// whose message contains each of `messageParts`. Returns the exception's details through `details` if given.
inline bool expectSolverError(
    const std::string& description,
    const std::function<void()>& call,
    vnnlib::solver::SolverErrorKind kind,
    std::optional<size_t> line = std::nullopt,
    const std::vector<std::string>& messageParts = {},
    vnnlib::solver::SolverErrorDetails* details = nullptr)
{
    try {
        call();
    } catch (const vnnlib::solver::SolverException& e) {
        bool ok = true;
        if (e.kind() != kind) {
            std::cerr << description << ": unexpected error kind " << static_cast<int>(e.kind()) << '\n';
            ok = false;
        }
        if (kind == vnnlib::solver::SolverErrorKind::OutputMalformed && e.details().outputLine != line) {
            std::cerr << description << ": expected line " << line.value_or(0) << " but got "
                      << e.details().outputLine.value_or(0) << '\n';
            ok = false;
        }
        const std::string message = e.what();
        for (const auto& part : messageParts) {
            if (message.find(part) == std::string::npos) {
                std::cerr << description << ": message does not contain '" << part << "':\n" << message << '\n';
                ok = false;
            }
        }
        if (details) *details = e.details();
        return ok;
    } catch (const std::exception& e) {
        std::cerr << description << ": threw a non-solver exception: " << e.what() << '\n';
        return false;
    }
    std::cerr << description << ": did not throw\n";
    return false;
}
