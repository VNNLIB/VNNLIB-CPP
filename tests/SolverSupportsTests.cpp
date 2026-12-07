#include "Error.hpp"
#include "Solver.h"
#include "SolverErrorTestUtils.h"
#include <iostream>
#include <string>
#include <vector>

using vnnlib::solver::OperatorSupport;
using vnnlib::solver::OpsetRange;
using vnnlib::solver::Solver;
using vnnlib::solver::VersionRange;

int main(int argc, char* argv[]) {
    if (argc != 3) {
        std::cerr << "Expected test solver paths\n";
        return 1;
    }

    Solver solver(argv[1]);

    OpsetRange opset = solver.supportsOnnxOpsetVersions();

    if (opset.minimum != 13 || opset.maximum != 21) {
        std::cerr << "Unexpected ONNX opset versions\n";
        return 1;
    }

    std::vector<vnnlib::query::TDataType> elementTypes =
        solver.supportsOnnxElementTypes();

    if (elementTypes !=
        std::vector<vnnlib::query::TDataType>{
            vnnlib::query::TDataType::Real,
            vnnlib::query::TDataType::F32,
            vnnlib::query::TDataType::F64}) {
        std::cerr << "Unexpected ONNX element types\n";
        return 1;
    }

    std::vector<OperatorSupport> operators =
        solver.supportsOnnxOperators();

    if (operators.size() != 2 ||
        operators[0].name != "Gemm" ||
        operators[0].elementTypes !=
            std::vector<vnnlib::query::TDataType>{
                vnnlib::query::TDataType::F32,
                vnnlib::query::TDataType::F64} ||
        operators[1].name != "Relu" ||
        !operators[1].elementTypes.empty()) {
        std::cerr << "Unexpected ONNX operators\n";
        return 1;
    }

    VersionRange versions = solver.supportsVNNLibVersions();

    if (versions.minimum.major != 2 ||
        versions.minimum.minor != 0 ||
        versions.minimum.patch.has_value() ||
        !versions.minimum.extra.empty() ||
        versions.maximum.major != 2 ||
        versions.maximum.minor != 3 ||
        versions.maximum.patch != 1 ||
        versions.maximum.extra != "-beta") {
        std::cerr << "Unexpected VNN-LIB versions\n";
        return 1;
    }

    if (solver.supportsHiddenNodeTheories() !=
        std::vector<vnnlib::solver::HiddenNodeTheory>{
            vnnlib::solver::HiddenNodeTheory::NH,
            vnnlib::solver::HiddenNodeTheory::H}) {
        std::cerr << "Unexpected hidden node theories\n";
        return 1;
    }

    if (solver.supportsMultipleInputOutputTheories() !=
        std::vector<vnnlib::solver::MultipleInputOutputTheory>{
            vnnlib::solver::MultipleInputOutputTheory::SIO,
            vnnlib::solver::MultipleInputOutputTheory::MIO}) {
        std::cerr << "Unexpected input/output theories\n";
        return 1;
    }

    if (solver.supportsMultipleNetworkTheories() !=
        std::vector<vnnlib::solver::MultipleNetworkTheory>{
            vnnlib::solver::MultipleNetworkTheory::SNET,
            vnnlib::solver::MultipleNetworkTheory::MNET,
            vnnlib::solver::MultipleNetworkTheory::MENET,
            vnnlib::solver::MultipleNetworkTheory::MINET}) {
        std::cerr << "Unexpected network theories\n";
        return 1;
    }

    if (solver.supportsMultipleNodeComparisonTheories() !=
        std::vector<vnnlib::solver::MultipleNodeComparisonTheory>{
            vnnlib::solver::MultipleNodeComparisonTheory::SNC,
            vnnlib::solver::MultipleNodeComparisonTheory::MNC}) {
        std::cerr << "Unexpected comparison theories\n";
        return 1;
    }

    if (solver.supportsArithmeticComplexityTheories() !=
        std::vector<vnnlib::solver::ArithmeticComplexityTheory>{
            vnnlib::solver::ArithmeticComplexityTheory::BND,
            vnnlib::solver::ArithmeticComplexityTheory::OUTC,
            vnnlib::solver::ArithmeticComplexityTheory::LIN,
            vnnlib::solver::ArithmeticComplexityTheory::POLY}) {
        std::cerr << "Unexpected arithmetic theories\n";
        return 1;
    }

    if (!solver.supportsOptimisedDisjunctiveReasoning()) {
        std::cerr << "Unexpected disjunctive reasoning support\n";
        return 1;
    }

    if (solver.supportsSerialiseAssignments()) {
        std::cerr << "Unexpected assignment support\n";
        return 1;
    }

    Solver edgeSolver(argv[2]);

    bool malformedThrown = false;

    try {
        edgeSolver.supportsOnnxOpsetVersions();
    } catch (const vnnlib::query::VNNLibException&) {
        malformedThrown = true;
    }

    if (!malformedThrown) {
        std::cerr << "Malformed supports output did not throw VNNLibException\n";
        return 1;
    }

    std::vector<vnnlib::query::TDataType> stderrResult =
        edgeSolver.supportsOnnxElementTypes();

    if (stderrResult !=
        std::vector<vnnlib::query::TDataType>{vnnlib::query::TDataType::Real, vnnlib::query::TDataType::F32}) {
        std::cerr << "stderr affected supports result\n";
        return 1;
    }

    bool nonzeroThrown = false;

    try {
        edgeSolver.supportsOptimisedDisjunctiveReasoning();
    } catch (const vnnlib::query::VNNLibException&) {
        nonzeroThrown = true;
    }

    if (!nonzeroThrown) {
        std::cerr << "Non-zero supports exit did not throw VNNLibException\n";
        return 1;
    }


    bool elementTypeThrown = false;

    try {
        edgeSolver.supportsOnnxOperators();
    } catch (const vnnlib::query::VNNLibException&) {
        elementTypeThrown = true;
    }

    if (!elementTypeThrown) {
        std::cerr << "Unknown element type did not throw VNNLibException\n";
        return 1;
    }


    bool crashThrown = false;

    try {
        edgeSolver.supportsSerialiseAssignments();
    } catch (const vnnlib::query::VNNLibException&) {
        crashThrown = true;
    }

    if (!crashThrown) {
        std::cerr << "Abnormal supports termination did not throw VNNLibException\n";
        return 1;
    }

    using vnnlib::solver::SolverErrorKind;
    if (!expectSolverError("supports opset count", [&]() { edgeSolver.supportsOnnxOpsetVersions(); },
            SolverErrorKind::OutputMalformed, std::nullopt,
            {"expected 2 lines (the minimum and maximum supported ONNX opset versions) but found 1"}) ||
        !expectSolverError("supports operator type", [&]() { edgeSolver.supportsOnnxOperators(); },
            SolverErrorKind::OutputMalformed, 1, {"unknown element type 'unknown-type'"}) ||
        !expectSolverError("supports exit code", [&]() { edgeSolver.supportsOptimisedDisjunctiveReasoning(); },
            SolverErrorKind::ExitedWithError, std::nullopt,
            {"exited with code 7", "Command: ", "supports --optimised-disjunctive-reasoning"})) {
        return 1;
    }

    Solver missingSolver("definitely-not-a-real-vnnlib-solver");

    bool missingThrown = false;

    try {
        missingSolver.supportsOnnxOpsetVersions();
    } catch (const vnnlib::query::VNNLibException&) {
        missingThrown = true;
    }

    if (!missingThrown) {
        std::cerr << "Missing solver executable did not throw VNNLibException\n";
        return 1;
    }

    std::cout << "Solver supports tests passed\n";
    return 0;
}
