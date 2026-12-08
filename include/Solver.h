#pragma once

#include <optional>
#include <string>
#include <unordered_map>
#include <vector>
#include "Error.hpp"
#include "TypedAST.h"
#include "VNNLibExport.h"


namespace vnnlib::solver {

enum class VerificationResult {
    Sat,
    Unsat,
    Unknown,
    TimedOut
};

struct VNNLIB_API TensorAssignment {
    std::string name;
    vnnlib::query::TDataType dtype;
    vnnlib::query::Shape shape;
    std::vector<std::string> values;
};

struct VNNLIB_API VerificationResponse {
    VerificationResult status;
    std::optional<std::vector<TensorAssignment>> assignments;
};

enum class HiddenNodeTheory {
    NH,
    H
};

enum class MultipleInputOutputTheory {
    SIO,
    MIO
};

enum class MultipleNetworkTheory {
    SNET,
    MENET,
    MINET,
    MNET
};

enum class MultipleNodeComparisonTheory {
    SNC,
    MNC
};

enum class ArithmeticComplexityTheory {
    BND,
    OUTC,
    LIN,
    POLY
};

struct VNNLIB_API SemanticVersion {
    int major;
    int minor;
    std::optional<int> patch;
    std::string extra;
};

struct VNNLIB_API VersionRange {
    SemanticVersion minimum;
    SemanticVersion maximum;
};

struct VNNLIB_API OpsetRange {
    int minimum;
    int maximum;
};

// empty element types means all reported types
struct VNNLIB_API OperatorSupport {
    std::string name;
    std::vector<vnnlib::query::TDataType> elementTypes;
};


// The ways in which running a solver can fail
enum class SolverErrorKind {
    // The solver could not be started, e.g. because the executable does not exist
    LaunchFailed,
    // The solver was terminated by a signal (POSIX only), e.g. SIGKILL when it runs out of memory
    TerminatedBySignal,
    // The solver exited with a non-zero exit code
    ExitedWithError,
    // The solver's output does not follow the VNN-LIB solver interface
    OutputMalformed
};

// Everything known about a failed solver run
struct VNNLIB_API SolverErrorDetails {
    SolverErrorKind kind;
    // A short description of what went wrong, without the context below
    std::string reason;
    // The command that was run, to allow the failure to be reproduced
    std::string executable;
    std::vector<std::string> arguments;
    // Everything the solver printed (empty for LaunchFailed)
    std::string stdoutText;
    std::string stderrText;
    // ExitedWithError: the exit code (on Windows, crashes are reported as NTSTATUS exit codes)
    std::optional<int> exitCode;
    // TerminatedBySignal: the signal number
    std::optional<int> signal;
    // OutputMalformed: the 1-based line of stdout at fault, if a particular line is at fault
    std::optional<size_t> outputLine;
};

// Thrown by every `Solver` method when the solver could not be run or its output could not be understood
class VNNLIB_API SolverException : public vnnlib::query::VNNLibException {
private:
    SolverErrorDetails details_;
public:
    explicit SolverException(SolverErrorDetails details);
    SolverErrorKind kind() const { return details_.kind; }
    const SolverErrorDetails& details() const { return details_; }
};

class VNNLIB_API Solver {
    private:
    std::string executable_;

    public:
    explicit Solver(const std::string& executable);

    // The solver's full name (`<solver> --name`), which may differ from the executable's name
    std::string name();
    // The solver's version (`<solver> --version`). The standard only recommends semantic versioning, so this is
    // returned as reported.
    std::string version();

    // `unsatProofs` is the path that the solver should write a proof of unsatisfiability to, should the query be
    // unsatisfiable. `extraArguments` are non-standard arguments, passed to the solver verbatim after the standard ones.
    VerificationResponse verify(
    const std::string& query,
    const std::unordered_map<std::string, std::string>& networks,
    std::optional<int> timeout = std::nullopt,
    const std::optional<std::string>& unsatProofs = std::nullopt,
    const std::vector<std::string>& extraArguments = {});

    OpsetRange supportsOnnxOpsetVersions();
    std::vector<vnnlib::query::TDataType> supportsOnnxElementTypes();
    std::vector<OperatorSupport> supportsOnnxOperators();
    VersionRange supportsVNNLibVersions();
    std::vector<HiddenNodeTheory> supportsHiddenNodeTheories();
    std::vector<MultipleInputOutputTheory> supportsMultipleInputOutputTheories();
    std::vector<MultipleNetworkTheory> supportsMultipleNetworkTheories();
    std::vector<MultipleNodeComparisonTheory> supportsMultipleNodeComparisonTheories();
    std::vector<ArithmeticComplexityTheory> supportsArithmeticComplexityTheories();
    bool supportsOptimisedDisjunctiveReasoning();
    bool supportsSerialiseAssignments();
    bool supportsUnsatProofs();
    std::vector<OperatorSupport> supportsOnnxOperatorsUnsatProofs();
    // Query a capability not defined by the standard, e.g. "--gpu", passed to the solver verbatim. Returns the
    // lines of the solver's output.
    std::vector<std::string> supportsNonStandard(const std::string& capability);

};

}
