#include "Error.hpp"
#include "Solver.h"
#include <iostream>
#include <string>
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

    std::cout << "Solver verify tests passed\n";
    return 0;
}
