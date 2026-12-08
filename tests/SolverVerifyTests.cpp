#include "Error.hpp"
#include "Solver.h"
#include "SolverErrorTestUtils.h"
#include <csignal>
#include <iostream>
#include <string>
#include <tuple>
#include <unordered_map>

using vnnlib::solver::Solver;
using vnnlib::solver::VerificationResult;

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "Expected test solver path\n";
        return 1;
    }

    Solver solver(argv[1]);

    const auto response = solver.verify("witness.vnnlib", {});
    if (response.status != VerificationResult::Sat || !response.assignments ||
        response.assignments->size() != 4) {
        std::cerr << "Missing SAT assignments\n";
        return 1;
    }
    const auto& assignments = *response.assignments;
    if (assignments[0].name != "A" || assignments[0].dtype != vnnlib::query::TDataType::F32 ||
        assignments[0].shape != vnnlib::query::Shape({2, 2}) ||
        assignments[0].values != std::vector<std::string>({"0.5", "0.3", "0.4", "0.2"}) ||
        assignments[1].dtype != vnnlib::query::TDataType::U64 ||
        assignments[1].values != std::vector<std::string>({"18446744073709551615"}) ||
        assignments[2].name != "H" || assignments[2].dtype != vnnlib::query::TDataType::Real ||
        !assignments[2].shape.empty() ||
        assignments[2].values != std::vector<std::string>({"1.234567890123456789"}) ||
        assignments[3].name != "Y" || assignments[3].shape != vnnlib::query::Shape({1, 2}) ||
        assignments[3].values != std::vector<std::string>({"-1", "2"})) {
        std::cerr << "Incorrect SAT assignments\n";
        return 1;
    }

    for (const auto& test : std::vector<std::pair<std::string, VerificationResult>>{
             {"unsat.vnnlib", VerificationResult::Unsat},
             {"unknown.vnnlib", VerificationResult::Unknown},
             {"timed-out.vnnlib", VerificationResult::TimedOut}}) {
        const auto result = solver.verify(test.first, {});
        if (result.status != test.second || result.assignments) {
            std::cerr << "Unexpected non-SAT response for " << test.first << '\n';
            return 1;
        }
    }

    for (const auto& query : {"sat.vnnlib", "extra.vnnlib", "truncated.vnnlib",
                              "missing-value.vnnlib", "bad-shape.vnnlib",
                              "zero-dimension.vnnlib", "overflow-shape.vnnlib",
                              "bad-type.vnnlib", "duplicate.vnnlib",
                              "nonsat-extra.vnnlib"}) {
        bool thrown = false;
        try {
            solver.verify(query, {});
        } catch (const vnnlib::query::VNNLibException&) {
            thrown = true;
        }
        if (!thrown) {
            std::cerr << "Malformed assignment did not throw for " << query << '\n';
            return 1;
        }
    }

    const auto stderrResult = solver.verify("stderr.vnnlib", {});
    if (stderrResult.status != VerificationResult::Sat || !stderrResult.assignments ||
        stderrResult.assignments->size() != 1) {
        std::cerr << "Solver warning affected verification result\n";
        return 1;
    }

    bool nonzeroThrown = false;

    try {
        solver.verify("nonzero.vnnlib", {});
    } catch (const vnnlib::query::VNNLibException&) {
        nonzeroThrown = true;
    }

    if (!nonzeroThrown) {
        std::cerr << "Non-zero solver exit did not throw VNNLibException\n";
        return 1;
    }

    bool crashThrown = false;

    try {
        solver.verify("crash.vnnlib", {});
    } catch (const vnnlib::query::VNNLibException&) {
        crashThrown = true;
    }

    if (!crashThrown) {
        std::cerr << "Abnormal solver termination did not throw VNNLibException\n";
        return 1;
    }

    Solver missingSolver("definitely-not-a-real-vnnlib-solver");

    bool missingThrown = false;

    try {
        missingSolver.verify("query.vnnlib", {});
    } catch (const vnnlib::query::VNNLibException&) {
        missingThrown = true;
    }

    if (!missingThrown) {
        std::cerr << "Missing solver executable did not throw VNNLibException\n";
        return 1;
    }

    std::unordered_map<std::string, std::string> networks = {
        {"N", "model.onnx"}
    };

    const auto argumentsResult = solver.verify("arguments.vnnlib", networks, 60);
    if (argumentsResult.status != VerificationResult::Sat || !argumentsResult.assignments ||
        argumentsResult.assignments->size() != 1 ||
        argumentsResult.assignments->front().values != std::vector<std::string>({"1"})) {
        std::cerr << "Verify did not forward arguments\n";
        return 1;
    }

    const auto proofResult = solver.verify(
        "proof-arguments.vnnlib", {}, std::nullopt, std::string("proof.out"), {"--flag", "value"});
    if (proofResult.status != VerificationResult::Unsat || proofResult.assignments) {
        std::cerr << "Verify did not forward UNSAT proof and extra arguments\n";
        return 1;
    }

    bool malformedThrown = false;

    try {
        solver.verify("malformed.vnnlib", {});
    } catch (const vnnlib::query::VNNLibException&) {
        malformedThrown = true;
    }

    if (!malformedThrown) {
        std::cerr << "Malformed output did not throw VNNLibException\n";
        return 1;
    }

    // Each failure is reported as a SolverException with the details needed to diagnose it
    using vnnlib::solver::SolverErrorDetails;
    using vnnlib::solver::SolverErrorKind;
    const auto verify = [&](const std::string& query) {
        return [&solver, query]() { solver.verify(query, {}); };
    };

    SolverErrorDetails details;
    if (!expectSolverError("missing executable", [&]() { missingSolver.verify("query.vnnlib", {}); },
            SolverErrorKind::LaunchFailed, std::nullopt,
            {"Could not start solver 'definitely-not-a-real-vnnlib-solver'",
             "Command: definitely-not-a-real-vnnlib-solver verify query.vnnlib"})) {
        return 1;
    }

    if (!expectSolverError("non-zero exit with stderr", verify("nonzero-stderr.vnnlib"),
            SolverErrorKind::ExitedWithError, std::nullopt,
            {"exited with code 3", "Solver stderr:\n    licence check failed"}, &details) ||
        details.exitCode != 3 || details.stderrText.find("licence check failed") == std::string::npos ||
        details.stdoutText.find("starting") == std::string::npos ||
        details.arguments != std::vector<std::string>({"verify", "nonzero-stderr.vnnlib"})) {
        std::cerr << "Non-zero exit details were incorrect\n";
        return 1;
    }

    if (!expectSolverError("non-zero exit with only stdout", verify("nonzero-stdout.vnnlib"),
            SolverErrorKind::ExitedWithError, std::nullopt,
            {"exited with code 2", "Solver stdout:\n    error: network N not found"})) {
        return 1;
    }

#ifndef _WIN32
    if (!expectSolverError("crash", verify("crash.vnnlib"),
            SolverErrorKind::TerminatedBySignal, std::nullopt,
            {"terminated by signal", "(SIGABRT)", "bug in the solver"}, &details) ||
        details.signal != SIGABRT) {
        std::cerr << "Crash details were incorrect\n";
        return 1;
    }
#else
    if (!expectSolverError("crash", verify("crash.vnnlib"), SolverErrorKind::ExitedWithError)) {
        return 1;
    }
#endif

    const std::vector<std::tuple<std::string, std::optional<size_t>, std::string>> malformed = {
        {"malformed.vnnlib", 1, "expected 'sat', 'unsat', 'unknown' or 'timed-out' but found 'invalid'"},
        {"sat.vnnlib", std::nullopt, "expected an assignment after 'sat' but the output ended"},
        {"extra.vnnlib", 2, "expected the shape of 'extra' to be of the form [d1, d2, ...] but found ''"},
        {"truncated.vnnlib", 4, "expected 2 value(s) for 'A' [2] but found the next assignment after 1"},
        {"missing-value.vnnlib", std::nullopt, "expected 2 value(s) for 'A' [2] but the output ended after 1"},
        {"bad-shape.vnnlib", 2, "invalid dimension '' in the shape of 'A'"},
        {"zero-dimension.vnnlib", 2, "dimensions must be positive but the shape of 'A' contains 0"},
        {"overflow-shape.vnnlib", 2, "the shape of 'A' has too many elements"},
        {"bad-type.vnnlib", 2, "unknown element type 'invalid'"},
        {"duplicate.vnnlib", 4, "duplicate assignment for 'A'"},
        {"nonsat-extra.vnnlib", 2, "unexpected output after 'unsat'"},
    };
    for (const auto& [query, line, reason] : malformed) {
        if (!expectSolverError(query, verify(query), SolverErrorKind::OutputMalformed, line,
                {reason, "Command: "}, &details) ||
            details.reason != reason) {
            return 1;
        }
    }

    std::cout << "Solver verify tests passed\n";
    return 0;
}
