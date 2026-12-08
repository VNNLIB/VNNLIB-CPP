#include "ProcessRunner.h"
#include "Error.hpp"
#include "Solver.h"
#include <vector>
#include <sstream>
#include <algorithm>
#include <charconv>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <stdexcept>
#include <unordered_set>
#include <utility>


namespace {
//Build verify command args
std::vector<std::string> buildVerifyArguments(
    const std::string& query,
    const std::unordered_map<std::string, std::string>& networks,
    std::optional<int> timeout,
    const std::optional<std::string>& unsatProofs,
    const std::vector<std::string>& extraArguments)
{
    std::vector<std::string> arguments = {"verify", query};

    for (const auto& [name, path] : networks) {
        arguments.push_back("--network");
        arguments.push_back(name + "=" + path);
    }

    if (timeout.has_value()) {
        arguments.push_back("--timeout");
        arguments.push_back(std::to_string(*timeout));
    }

    if (unsatProofs.has_value()) {
        arguments.push_back("--unsat-proofs");
        arguments.push_back(*unsatProofs);
    }

    arguments.insert(arguments.end(), extraArguments.begin(), extraArguments.end());
    return arguments;
}



//Build supports command args
std::vector<std::string> buildSupportsArguments(
    const std::string& capability)
{
    return {"supports", capability};
}


//Split output into lines
std::vector<std::string> splitLines(const std::string& output)
{
    std::vector<std::string> lines;
    std::istringstream stream(output);
    std::string line;

    while (std::getline(stream, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }

        lines.push_back(line);
    }

    return lines;
}


// Thrown by the output parsers. Converted into a SolverException, with the details of the solver run, by `runSolver`.
class MalformedOutput : public std::runtime_error {
public:
    std::optional<size_t> line;

    explicit MalformedOutput(const std::string& reason, std::optional<size_t> line = std::nullopt)
        : std::runtime_error(reason), line(line) {}
};

std::string quote(const std::string& text)
{
    return "'" + text + "'";
}

void expectLineCount(
    const std::vector<std::string>& lines,
    size_t expected,
    const std::string& description)
{
    if (lines.size() != expected) {
        throw MalformedOutput(
            "expected " + std::to_string(expected) + " lines (" + description + ") but found " +
            std::to_string(lines.size()));
    }
}

//Parse non-negative integer
int parseInteger(
    const std::string& value,
    const std::string& errorMessage,
    size_t line)
{
    int result = 0;
    const auto parsed = std::from_chars(value.data(), value.data() + value.size(), result);
    const bool digitsOnly = !value.empty() &&
        std::all_of(value.begin(), value.end(), [](char c) { return c >= '0' && c <= '9'; });
    if (!digitsOnly || parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size()) {
        throw MalformedOutput(errorMessage, line);
    }
    return result;
}

//Parse semantic version
vnnlib::solver::SemanticVersion parseSemanticVersion(
    const std::string& value,
    size_t line)
{
    const std::string errorMessage =
        "expected a version of the form MAJOR.MINOR[.PATCH] but found " + quote(value);

    size_t firstDot = value.find('.');

    if (firstDot == std::string::npos) {
        throw MalformedOutput(errorMessage, line);
    }

    std::string majorText = value.substr(0, firstDot);

    size_t minorStart = firstDot + 1;
    size_t minorEnd = minorStart;

    while (minorEnd < value.size() &&
           value[minorEnd] >= '0' &&
           value[minorEnd] <= '9') {
        minorEnd++;
    }

    if (minorEnd == minorStart) {
        throw MalformedOutput(errorMessage, line);
    }

    std::string minorText =
        value.substr(minorStart, minorEnd - minorStart);

    std::optional<int> patch = std::nullopt;
    std::string extra;

    if (minorEnd < value.size() && value[minorEnd] == '.') {
        size_t patchStart = minorEnd + 1;
        size_t patchEnd = patchStart;

        while (patchEnd < value.size() &&
               value[patchEnd] >= '0' &&
               value[patchEnd] <= '9') {
            patchEnd++;
        }

        if (patchEnd == patchStart) {
            throw MalformedOutput(errorMessage, line);
        }

        patch = parseInteger(
            value.substr(patchStart, patchEnd - patchStart),
            errorMessage, line);

        extra = value.substr(patchEnd);
    } else {
        extra = value.substr(minorEnd);
    }

    return {
        parseInteger(majorText, errorMessage, line),
        parseInteger(minorText, errorMessage, line),
        patch,
        extra
    };
}

//Parse version range
vnnlib::solver::VersionRange parseVersionRange(
    const std::string& output)
{
    std::vector<std::string> lines = splitLines(output);
    expectLineCount(lines, 2, "the minimum and maximum supported VNN-LIB versions");

    return {
        parseSemanticVersion(lines[0], 1),
        parseSemanticVersion(lines[1], 2)
    };
}

//Parse ONNX opset range
vnnlib::solver::OpsetRange parseOpsetRange(
    const std::string& output)
{
    std::vector<std::string> lines = splitLines(output);
    expectLineCount(lines, 2, "the minimum and maximum supported ONNX opset versions");

    const auto opset = [&](size_t index) {
        return parseInteger(
            lines[index],
            "expected an ONNX opset version but found " + quote(lines[index]),
            index + 1);
    };
    return {opset(0), opset(1)};
}



//Parse list output
std::vector<std::string> parseSupportList(
    const std::string& output)
{
    std::vector<std::string> lines = splitLines(output);

    for (size_t i = 0; i < lines.size(); i++) {
        if (lines[i].empty()) {
            throw MalformedOutput("unexpected empty line", i + 1);
        }
    }

    return lines;
}




//Parse element type
vnnlib::query::TDataType parseElementType(
    const std::string& value,
    size_t line)
{
    using vnnlib::query::TDataType;
    static const std::pair<const char*, TDataType> elementTypes[] = {
        {"real", TDataType::Real},
        {"float16", TDataType::F16},
        {"float32", TDataType::F32},
        {"float64", TDataType::F64},
        {"bfloat16", TDataType::BF16},
        {"float8e4m3fn", TDataType::F8E4M3FN},
        {"float8e5m2", TDataType::F8E5M2},
        {"float8e4m3fnuz", TDataType::F8E4M3FNUZ},
        {"float8e5m2fnuz", TDataType::F8E5M2FNUZ},
        {"float4e2m1", TDataType::F4E2M1},
        {"int8", TDataType::I8},
        {"int16", TDataType::I16},
        {"int32", TDataType::I32},
        {"int64", TDataType::I64},
        {"uint8", TDataType::U8},
        {"uint16", TDataType::U16},
        {"uint32", TDataType::U32},
        {"uint64", TDataType::U64},
        {"complex64", TDataType::C64},
        {"complex128", TDataType::C128},
        {"bool", TDataType::Bool},
    };

    for (const auto& [name, type] : elementTypes) {
        if (value == name) return type;
    }

    throw MalformedOutput("unknown element type " + quote(value), line);
}

//Parse element type list
std::vector<vnnlib::query::TDataType> parseElementTypes(
    const std::string& output)
{
    std::vector<std::string> values = parseSupportList(output);
    std::vector<vnnlib::query::TDataType> elementTypes;

    for (size_t i = 0; i < values.size(); i++) {
        elementTypes.push_back(parseElementType(values[i], i + 1));
    }

    return elementTypes;
}


//Parse a single non-empty line of output, e.g. the solver's name or version
std::string parseSingleLine(const std::string& output, const std::string& description)
{
    std::vector<std::string> lines = splitLines(output);
    if (lines.size() != 1) {
        throw MalformedOutput(
            "expected a single line (" + description + ") but found " + std::to_string(lines.size()));
    }

    if (lines[0].empty()) {
        throw MalformedOutput("expected " + description + " but the line was empty", 1);
    }

    return lines[0];
}


//Parse boolean output
bool parseSupportBoolean(const std::string& output)
{
    std::vector<std::string> lines = splitLines(output);
    expectLineCount(lines, 1, "'true' or 'false'");

    if (lines[0] == "true") {
        return true;
    }

    if (lines[0] == "false") {
        return false;
    }

    throw MalformedOutput("expected 'true' or 'false' but found " + quote(lines[0]), 1);
}




//Parse operator output
std::vector<vnnlib::solver::OperatorSupport> parseOperatorSupport(
    const std::string& output)
{
    std::vector<vnnlib::solver::OperatorSupport> operators;
    std::vector<std::string> lines = parseSupportList(output);

    for (size_t i = 0; i < lines.size(); i++) {
        std::istringstream stream(lines[i]);
        vnnlib::solver::OperatorSupport operatorSupport;

        if (!(stream >> operatorSupport.name)) {
            throw MalformedOutput(
                "expected an operator name followed by its supported element types", i + 1);
        }

        std::string elementType;

        while (stream >> elementType) {
            operatorSupport.elementTypes.push_back(
                parseElementType(elementType, i + 1));
        }

        operators.push_back(operatorSupport);
    }

    return operators;
}



//Parse a list of theories, given the name of each theory
template <typename Theory>
std::vector<Theory> parseTheories(
    const std::string& output,
    const std::vector<std::pair<std::string, Theory>>& names,
    const std::string& description)
{
    std::vector<std::string> values = parseSupportList(output);
    std::vector<Theory> theories;

    for (size_t i = 0; i < values.size(); i++) {
        const auto match = std::find_if(names.begin(), names.end(), [&](const auto& entry) {
            return entry.first == values[i];
        });
        if (match == names.end()) {
            throw MalformedOutput("unknown " + description + " " + quote(values[i]), i + 1);
        }
        theories.push_back(match->second);
    }

    return theories;
}

//Parse hidden node theories
std::vector<vnnlib::solver::HiddenNodeTheory> parseHiddenNodeTheories(
    const std::string& output)
{
    using vnnlib::solver::HiddenNodeTheory;
    return parseTheories<HiddenNodeTheory>(output, {
        {"NH", HiddenNodeTheory::NH},
        {"H", HiddenNodeTheory::H},
    }, "hidden node theory");
}

//Parse multiple input output theories
std::vector<vnnlib::solver::MultipleInputOutputTheory> parseMultipleInputOutputTheories(
    const std::string& output)
{
    using vnnlib::solver::MultipleInputOutputTheory;
    return parseTheories<MultipleInputOutputTheory>(output, {
        {"SIO", MultipleInputOutputTheory::SIO},
        {"MIO", MultipleInputOutputTheory::MIO},
    }, "multiple input/output theory");
}

//Parse multiple network theories
std::vector<vnnlib::solver::MultipleNetworkTheory> parseMultipleNetworkTheories(
    const std::string& output)
{
    using vnnlib::solver::MultipleNetworkTheory;
    return parseTheories<MultipleNetworkTheory>(output, {
        {"SNET", MultipleNetworkTheory::SNET},
        {"MENET", MultipleNetworkTheory::MENET},
        {"MINET", MultipleNetworkTheory::MINET},
        {"MNET", MultipleNetworkTheory::MNET},
    }, "multiple network theory");
}

//Parse multiple node comparison theories
std::vector<vnnlib::solver::MultipleNodeComparisonTheory> parseMultipleNodeComparisonTheories(
    const std::string& output)
{
    using vnnlib::solver::MultipleNodeComparisonTheory;
    return parseTheories<MultipleNodeComparisonTheory>(output, {
        {"SNC", MultipleNodeComparisonTheory::SNC},
        {"MNC", MultipleNodeComparisonTheory::MNC},
    }, "multiple node comparison theory");
}

//Parse arithmetic complexity theories
std::vector<vnnlib::solver::ArithmeticComplexityTheory> parseArithmeticComplexityTheories(
    const std::string& output)
{
    using vnnlib::solver::ArithmeticComplexityTheory;
    return parseTheories<ArithmeticComplexityTheory>(output, {
        {"BND", ArithmeticComplexityTheory::BND},
        {"OUTC", ArithmeticComplexityTheory::OUTC},
        {"LIN", ArithmeticComplexityTheory::LIN},
        {"POLY", ArithmeticComplexityTheory::POLY},
    }, "arithmetic complexity theory");
}


//Read verify result
vnnlib::solver::VerificationResult parseVerificationResult(
    const std::vector<std::string>& lines)
{
    const std::string expected = "expected 'sat', 'unsat', 'unknown' or 'timed-out'";

    if (lines.empty()) {
        throw MalformedOutput(expected + " but the output was empty");
    }

    const std::string& result = lines[0];

    if (result == "sat") {
        return vnnlib::solver::VerificationResult::Sat;
    }

    if (result == "unsat") {
        return vnnlib::solver::VerificationResult::Unsat;
    }

    if (result == "unknown") {
        return vnnlib::solver::VerificationResult::Unknown;
    }

    if (result == "timed-out") {
        return vnnlib::solver::VerificationResult::TimedOut;
    }

    throw MalformedOutput(expected + " but found " + quote(result), 1);
}

bool validVariableName(const std::string& name)
{
    const auto letter = [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
    };
    if (name.empty() || !letter(name.front())) return false;
    return std::all_of(name.begin() + 1, name.end(), [&](char c) {
        return letter(c) || (c >= '0' && c <= '9') || c == '_';
    });
}

std::string trimWhitespace(const std::string& text)
{
    const auto first = text.find_first_not_of(" \t");
    if (first == std::string::npos) return {};
    return text.substr(first, text.find_last_not_of(" \t") - first + 1);
}

bool looksLikeAssignmentHeader(const std::string& line)
{
    std::istringstream stream(line);
    std::string name, type, shape;
    if (!(stream >> name >> type) || !validVariableName(name)) return false;
    std::getline(stream, shape);
    shape = trimWhitespace(shape);
    return shape.size() >= 2 && shape.front() == '[' && shape.back() == ']';
}

vnnlib::solver::VerificationResponse parseVerificationResponse(
    const std::string& output)
{
    using namespace vnnlib::solver;
    const std::vector<std::string> lines = splitLines(output);
    const VerificationResult status = parseVerificationResult(lines);
    if (status != VerificationResult::Sat) {
        if (lines.size() != 1) {
            throw MalformedOutput("unexpected output after " + quote(lines[0]), 2);
        }
        return {status, std::nullopt};
    }
    if (lines.size() == 1) {
        throw MalformedOutput("expected an assignment after 'sat' but the output ended");
    }

    std::vector<TensorAssignment> assignments;
    std::unordered_set<std::string> names;
    size_t index = 1;
    while (index < lines.size()) {
        const size_t headerLine = index + 1;
        const std::string& headerText = lines[index++];
        std::istringstream header(headerText);
        std::string name, type, shapeText;
        if (!(header >> name >> type)) {
            throw MalformedOutput(
                "expected an assignment of the form '<name> <type> [<shape>]' but found " +
                quote(headerText), headerLine);
        }
        if (!validVariableName(name)) {
            throw MalformedOutput("invalid variable name " + quote(name), headerLine);
        }
        if (!names.insert(name).second) {
            throw MalformedOutput("duplicate assignment for " + quote(name), headerLine);
        }
        std::getline(header, shapeText);
        shapeText = trimWhitespace(shapeText);
        if (shapeText.size() < 2 || shapeText.front() != '[' || shapeText.back() != ']') {
            throw MalformedOutput(
                "expected the shape of " + quote(name) + " to be of the form [d1, d2, ...] but found " +
                quote(shapeText), headerLine);
        }

        TensorAssignment assignment{name, parseElementType(type, headerLine), {}, {}};
        const std::string dimensions = shapeText.substr(1, shapeText.size() - 2);
        size_t count = 1;
        if (!trimWhitespace(dimensions).empty()) {
            size_t start = 0;
            while (true) {
                const size_t comma = dimensions.find(',', start);
                const std::string dimension = trimWhitespace(dimensions.substr(start, comma - start));
                int64_t value = 0;
                const auto parsed = std::from_chars(
                    dimension.data(), dimension.data() + dimension.size(), value);
                if (dimension.empty() || parsed.ec != std::errc{} ||
                    parsed.ptr != dimension.data() + dimension.size()) {
                    throw MalformedOutput(
                        "invalid dimension " + quote(dimension) + " in the shape of " + quote(name),
                        headerLine);
                }
                if (value <= 0) {
                    throw MalformedOutput(
                        "dimensions must be positive but the shape of " + quote(name) + " contains " +
                        dimension, headerLine);
                }
                if (static_cast<uint64_t>(value) > std::numeric_limits<size_t>::max() / count) {
                    throw MalformedOutput("the shape of " + quote(name) + " has too many elements", headerLine);
                }
                assignment.shape.push_back(value);
                count *= static_cast<size_t>(value);
                if (comma == std::string::npos) break;
                start = comma + 1;
            }
        }

        const std::string expectedValues =
            "expected " + std::to_string(count) + " value(s) for " + quote(name) + " " + shapeText;
        for (size_t i = 0; i < count; ++i) {
            if (index >= lines.size()) {
                throw MalformedOutput(
                    expectedValues + " but the output ended after " + std::to_string(i));
            }
            if (trimWhitespace(lines[index]).empty()) {
                throw MalformedOutput(
                    "expected a value for " + quote(name) + " but found an empty line", index + 1);
            }
            if (looksLikeAssignmentHeader(lines[index])) {
                throw MalformedOutput(
                    expectedValues + " but found the next assignment after " + std::to_string(i),
                    index + 1);
            }
            assignment.values.push_back(lines[index++]);
        }
        assignments.push_back(std::move(assignment));
    }
    return {status, std::move(assignments)};
}


// The name of a signal, if it is a common one
const char* signalName(int signal)
{
#ifndef _WIN32
    switch (signal) {
        case SIGHUP: return "SIGHUP";
        case SIGINT: return "SIGINT";
        case SIGQUIT: return "SIGQUIT";
        case SIGILL: return "SIGILL";
        case SIGABRT: return "SIGABRT";
        case SIGFPE: return "SIGFPE";
        case SIGKILL: return "SIGKILL";
        case SIGBUS: return "SIGBUS";
        case SIGSEGV: return "SIGSEGV";
        case SIGPIPE: return "SIGPIPE";
        case SIGTERM: return "SIGTERM";
        case SIGXCPU: return "SIGXCPU";
        case SIGXFSZ: return "SIGXFSZ";
    }
#else
    (void) signal;
#endif
    return nullptr;
}

// Advice on what a signal usually means for a solver
std::string signalAdvice(int signal)
{
#ifndef _WIN32
    switch (signal) {
        case SIGKILL:
            return " This is often (but not always) the result of the solver running out of memory.";
        case SIGILL:
        case SIGABRT:
        case SIGFPE:
        case SIGBUS:
        case SIGSEGV:
            return " This usually indicates a bug in the solver itself.";
        case SIGXCPU:
            return " The solver exceeded its CPU time limit.";
    }
#else
    (void) signal;
#endif
    return "";
}

// Advice on what an exit code usually means for a solver. Windows reports crashes as NTSTATUS exit codes.
std::string exitCodeAdvice(int exitCode)
{
    switch (static_cast<uint32_t>(exitCode)) {
        case 0xC0000005u:
            return " This is an access violation, which usually indicates a bug in the solver itself.";
        case 0xC000001Du:
            return " This is an illegal instruction, which usually indicates a bug in the solver itself.";
        case 0xC00000FDu:
            return " This is a stack overflow, which usually indicates a bug in the solver itself.";
        case 0xC0000017u:
            return " This indicates that the solver ran out of memory.";
        case 0xC0000409u:
            return " This is a fail-fast exception (e.g. a failed assertion or buffer overrun), which usually "
                   "indicates a bug in the solver itself.";
    }
    return "";
}

std::string formatExitCode(int exitCode)
{
    // Present NTSTATUS-style codes in hexadecimal, as Windows documentation does
    if (exitCode < 0) {
        char buffer[16];
        std::snprintf(buffer, sizeof(buffer), "0x%08X", static_cast<uint32_t>(exitCode));
        return buffer;
    }
    return std::to_string(exitCode);
}

std::string formatCommand(const std::string& executable, const std::vector<std::string>& arguments)
{
    const auto quoted = [](const std::string& text) {
        return text.find_first_of(" \t\"'") == std::string::npos ? text : "\"" + text + "\"";
    };
    std::string command = quoted(executable);
    for (const auto& argument : arguments) {
        command += " " + quoted(argument);
    }
    return command;
}

// The end of the given output, indented, so that long logs do not swamp the message
std::string formatOutputTail(const std::string& output)
{
    const size_t maxLines = 20;
    const size_t maxCharacters = 2000;

    std::vector<std::string> lines = splitLines(output);
    while (!lines.empty() && trimWhitespace(lines.back()).empty()) lines.pop_back();

    const bool tooManyLines = lines.size() > maxLines;
    std::string text;
    for (size_t i = tooManyLines ? lines.size() - maxLines : 0; i < lines.size(); i++) {
        text += "    " + lines[i] + "\n";
    }
    const bool tooManyCharacters = text.size() > maxCharacters;
    if (tooManyCharacters) {
        text = text.substr(text.size() - maxCharacters);
        text = text.substr(std::min(text.size(), text.find('\n') + 1));
    }
    if (tooManyLines || tooManyCharacters) {
        text = "    ...\n" + text;
    }
    return text;
}

std::string describe(const vnnlib::solver::SolverErrorDetails& details)
{
    using vnnlib::solver::SolverErrorKind;
    const std::string solver = "solver " + quote(details.executable);

    std::string message;
    bool includeOutput = true;
    switch (details.kind) {
        case SolverErrorKind::LaunchFailed:
            message = "Could not start " + solver + ": " + details.reason;
            includeOutput = false;
            break;
        case SolverErrorKind::TerminatedBySignal:
            message = "The " + solver + " was " + details.reason + "." +
                signalAdvice(details.signal.value_or(0));
            break;
        case SolverErrorKind::ExitedWithError:
            message = "The " + solver + " " + details.reason + "." +
                exitCodeAdvice(details.exitCode.value_or(0));
            break;
        case SolverErrorKind::OutputMalformed:
            message = "Unexpected output from " + solver +
                (details.outputLine ? " on line " + std::to_string(*details.outputLine) : "") +
                ": " + details.reason;
            break;
    }

    message += "\n  Command: " + formatCommand(details.executable, details.arguments);

    if (includeOutput) {
        // As with most programs, the solver's explanation of a failure is usually on stderr, but fall back
        // to stdout for solvers that report errors there.
        const bool useStdout = details.kind == SolverErrorKind::ExitedWithError &&
            trimWhitespace(details.stderrText).empty();
        const std::string& output = useStdout ? details.stdoutText : details.stderrText;
        const std::string tail = formatOutputTail(output);
        if (!tail.empty()) {
            message += std::string("\n  Solver ") + (useStdout ? "stdout" : "stderr") + ":\n" + tail;
            message.pop_back();
        }
    }

    return message;
}


// Run the solver and parse its output, reporting any failure as a SolverException
template <typename Parse>
auto runSolver(
    const std::string& executable,
    const std::vector<std::string>& arguments,
    Parse parse) -> decltype(parse(std::string{}))
{
    using vnnlib::solver::SolverErrorKind;
    using vnnlib::solver::SolverException;

    vnnlib::solver::SolverErrorDetails details{
        SolverErrorKind::LaunchFailed, "", executable, arguments, "", "",
        std::nullopt, std::nullopt, std::nullopt};

    vnnlib::solver::ProcessResult result;
    try {
        result = vnnlib::solver::runProcess(executable, arguments);
    } catch (const std::exception& e) {
        details.reason = e.what();
        throw SolverException(std::move(details));
    }

    details.stdoutText = result.stdoutText;
    details.stderrText = result.stderrText;

    if (result.launchError) {
        details.reason = *result.launchError;
        throw SolverException(std::move(details));
    }

    if (result.signal) {
        const char* name = signalName(*result.signal);
        details.kind = SolverErrorKind::TerminatedBySignal;
        details.signal = result.signal;
        details.reason = "terminated by signal " + std::to_string(*result.signal) +
            (name ? std::string(" (") + name + ")" : "");
        throw SolverException(std::move(details));
    }

    if (!result.exitedNormally || !result.exitCode || *result.exitCode != 0) {
        details.kind = SolverErrorKind::ExitedWithError;
        details.exitCode = result.exitCode;
        details.reason = result.exitCode
            ? "exited with code " + formatExitCode(*result.exitCode)
            : "terminated abnormally";
        throw SolverException(std::move(details));
    }

    try {
        return parse(result.stdoutText);
    } catch (const MalformedOutput& e) {
        details.kind = SolverErrorKind::OutputMalformed;
        details.reason = e.what();
        details.outputLine = e.line;
        throw SolverException(std::move(details));
    }
}

}



namespace vnnlib::solver {
SolverException::SolverException(SolverErrorDetails details)
    : VNNLibException(describe(details)), details_(std::move(details)) {
}


Solver::Solver(const std::string& executable)
    : executable_(executable) {
}


std::string Solver::name()
{
    return runSolver(executable_, {"--name"}, [](const std::string& output) {
        return parseSingleLine(output, "the solver's name");
    });
}

std::string Solver::version()
{
    return runSolver(executable_, {"--version"}, [](const std::string& output) {
        return parseSingleLine(output, "the solver's version");
    });
}

VerificationResponse Solver::verify(
    const std::string& query,
    const std::unordered_map<std::string, std::string>& networks,
    std::optional<int> timeout,
    const std::optional<std::string>& unsatProofs,
    const std::vector<std::string>& extraArguments)
{
    return runSolver(executable_, buildVerifyArguments(query, networks, timeout, unsatProofs, extraArguments),
        parseVerificationResponse);
}

OpsetRange Solver::supportsOnnxOpsetVersions()
{
    return runSolver(executable_, buildSupportsArguments("--onnx-opset-versions"), parseOpsetRange);
}

std::vector<vnnlib::query::TDataType> Solver::supportsOnnxElementTypes()
{
    return runSolver(executable_, buildSupportsArguments("--onnx-element-types"), parseElementTypes);
}

std::vector<OperatorSupport> Solver::supportsOnnxOperators()
{
    return runSolver(executable_, buildSupportsArguments("--onnx-operators"), parseOperatorSupport);
}

VersionRange Solver::supportsVNNLibVersions()
{
    return runSolver(executable_, buildSupportsArguments("--vnnlib-versions"), parseVersionRange);
}

std::vector<HiddenNodeTheory> Solver::supportsHiddenNodeTheories()
{
    return runSolver(executable_, buildSupportsArguments("--hidden-node-theories"), parseHiddenNodeTheories);
}

std::vector<MultipleInputOutputTheory> Solver::supportsMultipleInputOutputTheories()
{
    return runSolver(executable_, buildSupportsArguments("--multiple-input-output-theories"),
        parseMultipleInputOutputTheories);
}

std::vector<MultipleNetworkTheory> Solver::supportsMultipleNetworkTheories()
{
    return runSolver(executable_, buildSupportsArguments("--multiple-network-theories"),
        parseMultipleNetworkTheories);
}

std::vector<MultipleNodeComparisonTheory> Solver::supportsMultipleNodeComparisonTheories()
{
    return runSolver(executable_, buildSupportsArguments("--multiple-node-comparison-theories"),
        parseMultipleNodeComparisonTheories);
}

std::vector<ArithmeticComplexityTheory> Solver::supportsArithmeticComplexityTheories()
{
    return runSolver(executable_, buildSupportsArguments("--arithmetic-complexity-theories"),
        parseArithmeticComplexityTheories);
}

bool Solver::supportsOptimisedDisjunctiveReasoning()
{
    return runSolver(executable_, buildSupportsArguments("--optimised-disjunctive-reasoning"),
        parseSupportBoolean);
}

bool Solver::supportsSerialiseAssignments()
{
    return runSolver(executable_, buildSupportsArguments("--serialise-assignments"), parseSupportBoolean);
}

bool Solver::supportsUnsatProofs()
{
    return runSolver(executable_, buildSupportsArguments("--unsat-proofs"), parseSupportBoolean);
}

std::vector<OperatorSupport> Solver::supportsOnnxOperatorsUnsatProofs()
{
    return runSolver(executable_, buildSupportsArguments("--onnx-operators-unsat-proofs"), parseOperatorSupport);
}

std::vector<std::string> Solver::supportsNonStandard(const std::string& capability)
{
    return runSolver(executable_, buildSupportsArguments(capability), splitLines);
}
}
