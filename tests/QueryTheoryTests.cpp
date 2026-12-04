#include <cassert>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

#include "VNNLib.h"

namespace query = vnnlib::query;

namespace {
void testHiddenNodeTheory() {
    const std::string nh = R"(
(vnnlib-version <2.0>)
(declare-network f
    (declare-input X float32 [1])
    (declare-output Y float32 [1])
)
(assert (<= X[0] 1.0))
)";
    auto parsed = query::parseQueryString(nh);
    assert(parsed->hiddenNodeTheory() == vnnlib::query::THiddenNode::NH);
    assert(parsed->inputOutputTheory() == vnnlib::query::TInputOutput::SIO);
    assert(parsed->multipleNetworksTheory() == vnnlib::query::TMultipleNetworks::SNET);
    assert(parsed->multipleNodeComparisonsTheory() == vnnlib::query::TMultipleNodeComparisons::SNC);
    assert(parsed->arithmeticComplexityTheory() == vnnlib::query::TArithmeticComplexity::BND);
    assert((parsed->elementTypeTheories() == std::vector<vnnlib::query::TDataType>{vnnlib::query::TDataType::F32}));
    
    const std::string h = R"(
(vnnlib-version <2.0>)
(declare-network f
    (declare-input X float32 [1])
    (declare-hidden H float32 [1] "hidden")
    (declare-output Y float32 [1])
)
(assert (<= X[0] 1.0))
)";
    parsed = query::parseQueryString(h);
    assert(parsed->hiddenNodeTheory() == vnnlib::query::THiddenNode::H);
    assert(parsed->inputOutputTheory() == vnnlib::query::TInputOutput::SIO);
    assert(parsed->multipleNetworksTheory() == vnnlib::query::TMultipleNetworks::SNET);
    assert(parsed->multipleNodeComparisonsTheory() == vnnlib::query::TMultipleNodeComparisons::SNC);
    assert(parsed->arithmeticComplexityTheory() == vnnlib::query::TArithmeticComplexity::BND);
    assert((parsed->elementTypeTheories() == std::vector<vnnlib::query::TDataType>{vnnlib::query::TDataType::F32}));
}

void testMultipleInputOutputTheory() {
    const std::string sio = R"(
(vnnlib-version <2.0>)
(declare-network f
    (declare-input X float32 [1])
    (declare-output Y float32 [1])
)
(assert (<= X[0] 1.0))
)";
    auto parsed = query::parseQueryString(sio);
    assert(parsed->hiddenNodeTheory() == vnnlib::query::THiddenNode::NH);
    assert(parsed->inputOutputTheory() == vnnlib::query::TInputOutput::SIO);
    assert(parsed->multipleNetworksTheory() == vnnlib::query::TMultipleNetworks::SNET);
    assert(parsed->multipleNodeComparisonsTheory() == vnnlib::query::TMultipleNodeComparisons::SNC);
    assert(parsed->arithmeticComplexityTheory() == vnnlib::query::TArithmeticComplexity::BND);
    assert((parsed->elementTypeTheories() == std::vector<vnnlib::query::TDataType>{vnnlib::query::TDataType::F32}));

    const std::string mio = R"(
(vnnlib-version <2.0>)
(declare-network f
    (declare-input X1 float32 [1])
    (declare-input X2 float32 [1])
    (declare-output Y float32 [1])
)
(assert (<= X1[0] 1.0))
)";
    parsed = query::parseQueryString(mio);
    assert(parsed->hiddenNodeTheory() == vnnlib::query::THiddenNode::NH);
    assert(parsed->inputOutputTheory() == vnnlib::query::TInputOutput::MIO);
    assert(parsed->multipleNetworksTheory() == vnnlib::query::TMultipleNetworks::SNET);
    assert(parsed->multipleNodeComparisonsTheory() == vnnlib::query::TMultipleNodeComparisons::SNC);
    assert(parsed->arithmeticComplexityTheory() == vnnlib::query::TArithmeticComplexity::BND);
    assert((parsed->elementTypeTheories() == std::vector<vnnlib::query::TDataType>{vnnlib::query::TDataType::F32}));
}

void testMultipleNetworksTheory() {
    const std::string snet = R"(
(vnnlib-version <2.0>)
(declare-network f
    (declare-input X float32 [1])
    (declare-output Y float32 [1])
)
(assert (<= X[0] 1.0))
)";
    auto parsed = query::parseQueryString(snet);
    assert(parsed->hiddenNodeTheory() == vnnlib::query::THiddenNode::NH);
    assert(parsed->inputOutputTheory() == vnnlib::query::TInputOutput::SIO);
    assert(parsed->multipleNetworksTheory() == vnnlib::query::TMultipleNetworks::SNET);
    assert(parsed->multipleNodeComparisonsTheory() == vnnlib::query::TMultipleNodeComparisons::SNC);
    assert(parsed->arithmeticComplexityTheory() == vnnlib::query::TArithmeticComplexity::BND);
    assert((parsed->elementTypeTheories() == std::vector<vnnlib::query::TDataType>{vnnlib::query::TDataType::F32}));

    const std::string mnet = R"(
(vnnlib-version <2.0>)
(declare-network f
    (declare-input X float32 [1])
    (declare-output Y float32 [1])
)
(declare-network g
    (declare-input U float32 [1])
    (declare-output W float32 [1])
)
(assert (<= X[0] 1.0))
)";
    parsed = query::parseQueryString(mnet);
    assert(parsed->hiddenNodeTheory() == vnnlib::query::THiddenNode::NH);
    assert(parsed->inputOutputTheory() == vnnlib::query::TInputOutput::SIO);
    assert(parsed->multipleNetworksTheory() == vnnlib::query::TMultipleNetworks::MNET);
    assert(parsed->multipleNodeComparisonsTheory() == vnnlib::query::TMultipleNodeComparisons::SNC);
    assert(parsed->arithmeticComplexityTheory() == vnnlib::query::TArithmeticComplexity::BND);
    assert((parsed->elementTypeTheories() == std::vector<vnnlib::query::TDataType>{vnnlib::query::TDataType::F32}));

    const std::string minet = R"(
(vnnlib-version <2.0>)
(declare-network f
    (declare-input A float32 [1,10])
    (declare-output B float32 [1,2])
)
(declare-network g
    (isomorphic-to f)
    (declare-input C float32 [1,10])
    (declare-output D float32 [1,2])
)
(assert (<= A[0, 0] 1.0))
)";
    parsed = query::parseQueryString(minet);
    assert(parsed->hiddenNodeTheory() == vnnlib::query::THiddenNode::NH);
    assert(parsed->inputOutputTheory() == vnnlib::query::TInputOutput::SIO);
    assert(parsed->multipleNetworksTheory() == vnnlib::query::TMultipleNetworks::MINET);
    assert(parsed->multipleNodeComparisonsTheory() == vnnlib::query::TMultipleNodeComparisons::SNC);
    assert(parsed->arithmeticComplexityTheory() == vnnlib::query::TArithmeticComplexity::BND);
    assert((parsed->elementTypeTheories() == std::vector<vnnlib::query::TDataType>{vnnlib::query::TDataType::F32}));

    const std::string menet = R"(
(vnnlib-version <2.0>)
(declare-network f
    (declare-input A float32 [1,10])
    (declare-output B float32 [1,2])
)
(declare-network f_copy
    (equal-to f)
    (declare-input C float32 [1,10])
    (declare-output D float32 [1,2])
)
(assert (<= A[0, 0] 1.0))
)";
    parsed = query::parseQueryString(menet);
    assert(parsed->hiddenNodeTheory() == vnnlib::query::THiddenNode::NH);
    assert(parsed->inputOutputTheory() == vnnlib::query::TInputOutput::SIO);
    assert(parsed->multipleNetworksTheory() == vnnlib::query::TMultipleNetworks::MENET);
    assert(parsed->multipleNodeComparisonsTheory() == vnnlib::query::TMultipleNodeComparisons::SNC);
    assert(parsed->arithmeticComplexityTheory() == vnnlib::query::TArithmeticComplexity::BND);
    assert((parsed->elementTypeTheories() == std::vector<vnnlib::query::TDataType>{vnnlib::query::TDataType::F32}));
}

void testMultipleNodeComparisonsTheory() {
    const std::string snc = R"(
(vnnlib-version <2.0>)
(declare-network f
    (declare-input X float32 [2])
    (declare-output Y float32 [1])
)
(declare-network g
    (declare-input A float32 [2])
    (declare-hidden H float32 [1] "hidden")
    (declare-output B float32 [1])
)
(assert (<= (+ X[0] X[1]) 0.125))
(assert (<= Y[0] 0.125))
(assert (<= H[0] 0.5))
(assert (== Y[0] A[0]))
)";
    auto parsed = query::parseQueryString(snc);
    assert(parsed->hiddenNodeTheory() == vnnlib::query::THiddenNode::H);
    assert(parsed->inputOutputTheory() == vnnlib::query::TInputOutput::SIO);
    assert(parsed->multipleNetworksTheory() == vnnlib::query::TMultipleNetworks::MNET);
    assert(parsed->multipleNodeComparisonsTheory() == vnnlib::query::TMultipleNodeComparisons::SNC);
    assert(parsed->arithmeticComplexityTheory() == vnnlib::query::TArithmeticComplexity::LIN);
    assert((parsed->elementTypeTheories() == std::vector<vnnlib::query::TDataType>{vnnlib::query::TDataType::F32}));

    const std::string mnc = R"(
(vnnlib-version <2.0>)
(declare-network f
    (declare-input X float32 [2])
    (declare-output Y float32 [1])
)
(declare-network g
    (declare-input A float32 [2])
    (declare-hidden H float32 [1] "hidden")
    (declare-output B float32 [1])
)
(assert (<= (+ X[0] Y[0]) 0.125))
(assert (<= H[0] A[1]))
(assert (== B[0] H[0]))
)";
    parsed = query::parseQueryString(mnc);
    assert(parsed->hiddenNodeTheory() == vnnlib::query::THiddenNode::H);
    assert(parsed->inputOutputTheory() == vnnlib::query::TInputOutput::SIO);
    assert(parsed->multipleNetworksTheory() == vnnlib::query::TMultipleNetworks::MNET);
    assert(parsed->multipleNodeComparisonsTheory() == vnnlib::query::TMultipleNodeComparisons::MNC);
    assert(parsed->arithmeticComplexityTheory() == vnnlib::query::TArithmeticComplexity::LIN);
    assert((parsed->elementTypeTheories() == std::vector<vnnlib::query::TDataType>{vnnlib::query::TDataType::F32}));
}

namespace {
    const std::string arithmeticNet = R"(
(vnnlib-version <2.0>)
(declare-network test
    (declare-input X real [2])
    (declare-output Y real [2])
)
)";

    vnnlib::query::TArithmeticComplexity arithmetic(const std::string& assertions) {
        return query::parseQueryString(arithmeticNet + assertions)->arithmeticComplexityTheory();
    }
}

void testArithmeticBoundsOnly() {
    assert(arithmetic("(assert (<= X[0] 1.0)) (assert (>= Y[0] 0.5))") == vnnlib::query::TArithmeticComplexity::BND);
}

void testArithmeticOutputComparison() {
    assert(arithmetic("(assert (<= X[0] 1.0)) (assert (>= Y[0] Y[1]))") == vnnlib::query::TArithmeticComplexity::OUTC);
}

void testArithmeticLinear() {
    assert(arithmetic("(assert (<= (+ (* 0.5 X[0]) (* 0.75 X[1])) 1.0)) (assert (>= (+ Y[0] Y[1]) 0.5))") == vnnlib::query::TArithmeticComplexity::LIN);
}

void testArithmeticPolynomial() {
    assert(arithmetic("(assert (<= (* X[0] X[1]) 1.0)) (assert (>= (+ Y[0] Y[1]) 0.5))") == vnnlib::query::TArithmeticComplexity::POLY);
}

void testArithmeticHighestLevelWins() {
    assert(arithmetic("(assert (<= X[0] 1.0)) (assert (<= (* X[0] X[1]) 1.0))") == vnnlib::query::TArithmeticComplexity::POLY);
}

// A negated number is still a constant, so this is a bound
void testArithmeticNegatedConstantIsBound() {
    assert(arithmetic("(assert (>= X[0] (- 1.0)))") == vnnlib::query::TArithmeticComplexity::BND);
}

// A tiny coefficient must not hide a product of two variables
void testArithmeticTinyCoefficientProductIsPolynomial() {
    assert(arithmetic("(assert (<= (* (* 0.0000000001 X[0]) X[1]) 1.0))") == vnnlib::query::TArithmeticComplexity::POLY);
}

// Comparisons inside and/or count the same as top-level ones
void testArithmeticNestedComparison() {
    assert(arithmetic("(assert (and (<= X[0] 1.0) (>= (+ Y[0] Y[1]) 0.5)))") == vnnlib::query::TArithmeticComplexity::LIN);
}

void testElementTypeTheories() {
    const std::string single = R"(
(vnnlib-version <2.0>)
(declare-network f
    (declare-input X float16 [2])
    (declare-output Y float16 [1])
)
(assert (<= X[0] 1.0))
)";
    auto parsed = query::parseQueryString(single);
    assert(parsed->hiddenNodeTheory() == vnnlib::query::THiddenNode::NH);
    assert(parsed->inputOutputTheory() == vnnlib::query::TInputOutput::SIO);
    assert(parsed->multipleNetworksTheory() == vnnlib::query::TMultipleNetworks::SNET);
    assert(parsed->multipleNodeComparisonsTheory() == vnnlib::query::TMultipleNodeComparisons::SNC);
    assert(parsed->arithmeticComplexityTheory() == vnnlib::query::TArithmeticComplexity::BND);
    assert((parsed->elementTypeTheories() == std::vector<vnnlib::query::TDataType>{vnnlib::query::TDataType::F16}));

    const std::string mixed = R"(
(vnnlib-version <2.0>)
(declare-network a
    (declare-input X float16 [2])
    (declare-output Y float32 [1])
)
(assert (<= X[0] 1.0))
)";
    parsed = query::parseQueryString(mixed);
    assert(parsed->hiddenNodeTheory() == vnnlib::query::THiddenNode::NH);
    assert(parsed->inputOutputTheory() == vnnlib::query::TInputOutput::SIO);
    assert(parsed->multipleNetworksTheory() == vnnlib::query::TMultipleNetworks::SNET);
    assert(parsed->multipleNodeComparisonsTheory() == vnnlib::query::TMultipleNodeComparisons::SNC);
    assert(parsed->arithmeticComplexityTheory() == vnnlib::query::TArithmeticComplexity::BND);
    assert((parsed->elementTypeTheories() == std::vector<vnnlib::query::TDataType>{vnnlib::query::TDataType::F16, vnnlib::query::TDataType::F32}));
}

std::string floatQuery(const std::string& type, const std::string& expression) {
    return "(vnnlib-version <2.0>)\n"
           "(declare-network test\n"
           "    (declare-input X " + type + " [1])\n"
           "    (declare-output Y " + type + " [1])\n"
           ")\n"
           "(assert (<= " + expression + "))";
}

void testFloatConstantPrecision() {
    assert(query::checkQueryString(floatQuery("float32", "X[0] 0.125")).empty());
    assert(query::checkQueryString(floatQuery("float32", "0.125 X[0]")).empty());
    assert(query::checkQueryString(floatQuery("real", "X[0] 0.1")).empty());
    assert(query::checkQueryString(floatQuery("float32", "X[0] 16777218.0")).empty());
    assert(query::checkQueryString(floatQuery("float8e4m3fn", "X[0] 448.0")).empty());
    assert(query::checkQueryString(floatQuery("float4e2m1", "X[0] 0.5")).empty());

    const auto inexactF32 = query::checkQueryString(floatQuery("float32", "X[0] 0.1"));
    assert(inexactF32.find("UnrepresentableFloatConstant") != std::string::npos);
    assert(query::checkQueryString(floatQuery("float32", "0.1 X[0]"))
        .find("UnrepresentableFloatConstant") != std::string::npos);
    assert(query::checkQueryString(floatQuery("float32", "X[0] 16777217.0"))
        .find("UnrepresentableFloatConstant") != std::string::npos);
    assert(query::checkQueryString(floatQuery("float64", "X[0] 0.1"))
        .find("UnrepresentableFloatConstant") != std::string::npos);
    assert(query::checkQueryString(floatQuery("float8e4m3fn", "X[0] 480.0"))
        .find("UnrepresentableFloatConstant") != std::string::npos);
    assert(query::checkQueryString(floatQuery("float4e2m1", "X[0] 0.25"))
        .find("UnrepresentableFloatConstant") != std::string::npos);

    bool threw = false;
    try {
        (void)query::parseQueryString(floatQuery("float32", "X[0] 0.1"));
    } catch (const query::VNNLibException&) {
        threw = true;
    }
    assert(threw);
}
}

int main() {
    testHiddenNodeTheory();
    testMultipleInputOutputTheory();
    testMultipleNetworksTheory();
    testMultipleNodeComparisonsTheory();
    testArithmeticBoundsOnly();
    testArithmeticOutputComparison();
    testArithmeticLinear();
    testArithmeticPolynomial();
    testArithmeticHighestLevelWins();
    testArithmeticNegatedConstantIsBound();
    testArithmeticTinyCoefficientProductIsPolynomial();
    testArithmeticNestedComparison();
    testElementTypeTheories();
    testFloatConstantPrecision();
}