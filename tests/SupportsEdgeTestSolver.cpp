#include <iostream>
#include <string>
#include <cstdlib>


int main(int argc, char* argv[]) {
    if (argc == 2 && std::string(argv[1]) == "--name") {
        std::cout << "\n";
        return 0;
    }

    if (argc == 2 && std::string(argv[1]) == "--version") {
        std::cout << "1.0\n2.0\n";
        return 0;
    }

    if (argc != 3 || std::string(argv[1]) != "supports") {
        return 1;
    }

    std::string capability = argv[2];

    if (capability == "--onnx-opset-versions") {
        std::cout << "13\n";
        return 0;
    }

    if (capability == "--onnx-element-types") {
        std::cerr << "solver warning\n";
        std::cout << "real\nfloat32\n";
        return 0;
    }

    if (capability == "--onnx-operators-unsat-proofs") {
        std::cout << "Gemm unknown-type\n";
        return 0;
    }

    if (capability == "--unsat-proofs") {
        std::cout << "maybe\n";
        return 0;
    }

    if (capability == "--onnx-operators") {
        std::cout << "Gemm unknown-type\n";
        return 0;
    }

    if (capability == "--optimised-disjunctive-reasoning") {
        std::cout << "true\n";
        return 7;
    }


    if (capability == "--serialise-assignments") {
        std::cout << "false\n" << std::flush;
        std::abort();
    }

    return 1;
}
