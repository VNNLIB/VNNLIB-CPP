#pragma once

#define MAX_DIMENSIONS 10

#include <memory>
#include <unordered_map>
#include <vector>
#include <string>
#include <stdexcept>
#include <iostream>
#include <string_view>
#include <charconv>
#include <set>

#include "Absyn.H"
#include "json.hpp"
#include "TypedAST.h"

namespace vnnlib::query {


class TypeChecker; // Forward declaration


#define VNNLIB_MAJOR_VERSION 2
#define VNNLIB_MINOR_VERSION 0


enum class ErrorCode {
    MultipleDeclaration,
    TypeMismatch,
    UndeclaredVariable,
    IndexOutOfBounds,
    InvalidScalarAccess,
    TooManyIndices,
    NotEnoughIndices,
    InvalidDimensions,
    MajorVersionMismatch,
    VariableCountMismatch,
    VariableShapeMismatch,
    VariableKindMismatch,
    MissingNetwork,
    ChainedEquivalence,
    MultipleEquivalences,
    UnknownType,
    UnrepresentableFloatConstant,
};

enum class WarningCode {
    MinorVersionMismatch
};

enum class Severity {
    Error,
    Warning,
    Info
};

// Structure to store diagnostic information that will be reported to the user as errors or warnings
struct Diagnostic {
    Diagnostic(Severity severity, int code, std::string message, std::string offending_symbol, std::string hint, int line)
        : severity_(severity), code_(code), message_(std::move(message)), offending_symbol_(std::move(offending_symbol)), hint_(std::move(hint)), line_(line) {}

    std::string toJson() const;
    std::string codeToString() const;

private:
    Severity severity_;
    int code_;
    std::string message_;
    std::string offending_symbol_;
    std::string hint_;
    int line_;
};

// Structure to store network information for validation
struct NetworkInfo {
    std::string name;
    std::vector<const SymbolInfo*> vars;    // References to input and output variables
    bool hasEquivalence = false;            // Whether the network has equivalence constraints
    NetworkInfo() = default;
    NetworkInfo(const std::string& networkName) : name(networkName) {}
};

// Context class to manage symbols and current scope
class Context {
public:
    Context(TypeChecker* typeChecker = nullptr);
    bool addSymbol(VariableName *name, ElementType *type, ListNumber shape, SymbolKind kind, std::string onnxName = "");
    SymbolInfo *getSymbol(const VariableName &name);
    
    TDataType currentDataType;                                  // Data type of the last scanned variable
    std::string lastScannedVariable;                            // Name of the last scanned variable

private:
    std::unordered_map<std::string, SymbolInfo> symbolMap;      // Map to store symbols
    TypeChecker* checker;                                       // Reference to parent TypeChecker for error reporting
};

// TypeChecker class implementing the Visitor pattern
class TypeChecker : public Visitor {
public:
    TypeChecker();
    ~TypeChecker();

    // --- Visitor methods for concrete nodes ---

    void visitScalarDims(ScalarDims *p) override;
    void visitTensorDims(TensorDims *p) override;

    void visitScalarVarExpr(ScalarVarExpr* p) override;
    void visitTensorVarExpr(TensorVarExpr* p) override;
    void visitValExpr(ValExpr* p) override;
    void visitNegate(Negate* p) override;
    void visitPlus(Plus* p) override;
    void visitMinus(Minus* p) override;
    void visitMultiply(Multiply* p) override;

    void visitGreaterThan(GreaterThan* p) override;
    void visitLessThan(LessThan* p) override;
    void visitGreaterEqual(GreaterEqual* p) override;
    void visitLessEqual(LessEqual* p) override;
    void visitNotEqual(NotEqual* p) override;
    void visitEqual(Equal* p) override;
    void visitAnd(And* p) override;
    void visitOr(Or* p) override;

    void visitAssert(Assert* p) override;

    void visitInputDef(InputDef* p) override;
    void visitHiddenDef(HiddenDef* p) override;
    void visitOutputDef(OutputDef* p) override;

    void visitNodeName(NodeName* p) override;
    void visitIsomorphicTo(IsomorphicTo *p) override;
    void visitEqualTo(EqualTo *p) override;
    void visitNetworkDef(NetworkDef* p) override;
    void visitVNNLibVersion(VNNLibVersion *p) override;
    void visitVNNLibQuery(VNNLibQuery* p) override;

    // --- Visitor methods for abstract classes ---

    void visitTensorShape(TensorShape *p) override;
    void visitArithExpr(ArithExpr *p) override;
    void visitBoolExpr(BoolExpr *p) override;
    void visitAssertion(Assertion *p) override;
    void visitElementType(ElementType *p) override;
    void visitOnnxName(OnnxName *p) override;
    void visitInputDefinition(InputDefinition *p) override;
    void visitHiddenDefinition(HiddenDefinition *p) override;
    void visitOutputDefinition(OutputDefinition *p) override;
    void visitNetworkEquivalence(NetworkEquivalence *p) override;
    void visitNetworkDefinition(NetworkDefinition *p) override;
    void visitVersion(Version *p) override;
    void visitQuery(Query *p) override;

    // --- Visitor methods for element types ---

    void visitDType(DType *p) override;

    // --- Visitor methods for list types ---

    void visitListNumber(ListNumber *p) override;
    void visitListArithExpr(ListArithExpr *p) override;
    void visitListBoolExpr(ListBoolExpr *p) override;
    void visitListAssertion(ListAssertion *p) override;
    void visitListInputDefinition(ListInputDefinition *p) override;
    void visitListHiddenDefinition(ListHiddenDefinition *p) override;
    void visitListOutputDefinition(ListOutputDefinition *p) override;
    void visitListNetworkEquivalence(ListNetworkEquivalence *p) override;
    void visitListNetworkDefinition(ListNetworkDefinition *p) override;

    // --- Visitor methods for tokens ---

    void visitInteger(Integer x) override;
    void visitChar(Char x) override;
    void visitDouble(Double x) override;
    void visitString(String x) override;
    void visitIdent(Ident x) override;
    void visitOnnxString(OnnxString x) override;
    void visitVariableName(VariableName *p) override;
    void visitNumber(Number *x) override;
    void visitVersionToken(VersionToken *x) override;

    // Error collection and reporting methods
    void addDiagnostic(Severity severity, int code, const std::string& message,
                       const std::string& offending_symbol = "",
                       const std::string& hint = "",
                       int line = -1);
    int getErrorCount() const;
    int getWarningCount() const;
    std::string getErrorReport() const;
    
    static TDataType mapDType(ElementType *e);
    static Shape mapShape(TensorShape *s);
    static std::vector<int64_t> mapIndices(const ListNumber *i);

    // Helper methods for network congruence validation
    void validateNetworkCongruence(VariableName* referencedNetworkName, const std::string& statementType);
    void collectNetworkVariables(NetworkInfo& networkInfo, const ListInputDefinition* inputs, const ListOutputDefinition* outputs);
    bool areVariablesCongruent(const NetworkInfo& current, const NetworkInfo& target, int line);
    bool validateSymbolCongruence(const SymbolInfo& a, const SymbolInfo& b, const NetworkInfo& current, const NetworkInfo& target, size_t i, int line);

    void validateVariableAccess(const VariableName* name);
    void validateTensorIndexing(VariableName *name, std::vector<int64_t> indices);

protected:
    Context& getContext() { return *ctx; }

private:
    std::unique_ptr<Context> ctx;
    std::vector<Diagnostic> errors;
    std::vector<Diagnostic> warnings;
    std::unordered_map<std::string, NetworkInfo> networks;
    std::string currentNetworkName;
    std::vector<Number*> pendingFloatConstants;

    void visitComparison(ArithExpr* lhs, ArithExpr* rhs);
    void validateFloatConstant(const Number* number, TDataType dataType);
    void validatePendingFloatConstants(TDataType dataType);
};

} // namespace vnnlib::query
