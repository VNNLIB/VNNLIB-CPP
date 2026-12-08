#include <iostream>
#include <string>
#include <cstdlib>

#ifdef _WIN32
#include <cstdio>
#include <fcntl.h>
#include <io.h>
#endif

int main(int argc, char* argv[]) {
    if (argc < 3 || std::string(argv[1]) != "verify") {
        return 1;
    }

    std::string query = argv[2];

    if (query == "witness.vnnlib") {
#ifdef _WIN32
        if (_setmode(_fileno(stdout), _O_BINARY) == -1) {
            std::cerr << "Failed to set stdout to binary mode\n";
            return 1;
        }
#endif
        std::cout << "sat\r\n"
                  << "A float32 [2, 2]\r\n0.5\r\n0.3\r\n0.4\r\n0.2\r\n"
                  << "B uint64 [1]\r\n18446744073709551615\r\n"
                  << "H real []\r\n1.234567890123456789\r\n"
                  << "Y int32 [1,2]\r\n-1\r\n2\r\n";
        return 0;
    }

    if (query == "truncated.vnnlib") {
        std::cout << "sat\nA float32 [2]\n0.5\nY float32 []\n";
        return 0;
    }

    if (query == "missing-value.vnnlib") {
        std::cout << "sat\nA float32 [2]\n0.5\n";
        return 0;
    }

    if (query == "bad-shape.vnnlib") {
        std::cout << "sat\nA float32 [2,]\n0.5\n";
        return 0;
    }

    if (query == "zero-dimension.vnnlib") {
        std::cout << "sat\nA float32 [0]\n";
        return 0;
    }

    if (query == "overflow-shape.vnnlib") {
        std::cout << "sat\nA float32 [9223372036854775807,3]\n";
        return 0;
    }

    if (query == "bad-type.vnnlib") {
        std::cout << "sat\nA invalid []\n1\n";
        return 0;
    }

    if (query == "duplicate.vnnlib") {
        std::cout << "sat\nA float32 []\n1\nA float32 []\n2\n";
        return 0;
    }

    if (query == "nonsat-extra.vnnlib") {
        std::cout << "unsat\nA float32 []\n1\n";
        return 0;
    }

    if (query == "sat.vnnlib") {
        std::cout << "sat\n";
        return 0;
    }

    if (query == "unsat.vnnlib") {
        std::cout << "unsat\n";
        return 0;
    }

    if (query == "unknown.vnnlib") {
        std::cout << "unknown\n";
        return 0;
    }

    if (query == "timed-out.vnnlib") {
        std::cout << "timed-out\n";
        return 0;
    }

    if (query == "extra.vnnlib") {
        std::cout << "sat\nextra output\n";
        return 0;
    }

    if (query == "malformed.vnnlib") {
        std::cout << "invalid\n";
        return 0;
    }

    if (query == "stderr.vnnlib") {
        std::cerr << "solver warning\n";
        std::cout << "sat\nX float32 []\n1\n";
        return 0;
    }

    if (query == "nonzero.vnnlib") {
        std::cout << "sat\n";
        return 7;
    }

    if (query == "nonzero-stderr.vnnlib") {
        std::cout << "starting\n";
        std::cerr << "licence check failed\n";
        return 3;
    }

    if (query == "nonzero-stdout.vnnlib") {
        std::cout << "error: network N not found\n";
        return 2;
    }

    if (query == "crash.vnnlib") {
        std::cout << "sat\n" << std::flush;
        std::abort();
    }

    if (query == "arguments.vnnlib") {
        bool networkFound = false;
        bool timeoutFound = false;

        for (int i = 3; i < argc; ++i) {
            std::string argument = argv[i];

            if (argument == "--network" && i + 1 < argc &&
                std::string(argv[i + 1]) == "N=model.onnx") {
                networkFound = true;
            }

            if (argument == "--timeout" && i + 1 < argc &&
                std::string(argv[i + 1]) == "60") {
                timeoutFound = true;
            }
        }

        std::cout << (networkFound && timeoutFound ? "sat\nX float32 []\n1" : "invalid\n");
        return 0;
    }

    if (query == "proof-arguments.vnnlib") {
        // Expect exactly: --unsat-proofs proof.out --flag value
        const bool expected = argc == 7 &&
            std::string(argv[3]) == "--unsat-proofs" && std::string(argv[4]) == "proof.out" &&
            std::string(argv[5]) == "--flag" && std::string(argv[6]) == "value";
        std::cout << (expected ? "unsat\n" : "invalid\n");
        return 0;
    }

    std::cout << "invalid\n";
    return 0;
}
