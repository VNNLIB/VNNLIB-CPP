# VNN-LIB C++

A C++ library for parsing and manipulating neural network queries in the [VNN-LIB format](https://www.vnnlib.org/). 

## Features

Features include:
- Parsing: Convert a VNN-LIB file or string into a type-checked AST.
- Type checking: Reject floating-point constants that are not exactly representable in the precision inferred from variables.
- Manipulations: 
    - Generic traversal of the AST.
    - Conversion of arithmetic expressions into a linear form.
    - Conversion of boolean expressions to Disjunctive Normal Form (DNF).
    - Conversion of query into the reachability format used in prior VNN-COMPs.

## Installation

You can either download the [latest release](https://github.com/VNNLIB/VNNLIB-CPP/releases) of the pre-built library or can follow the [CONTRIBUTING.md](https://github.com/VNNLIB/VNNLIB-CPP/blob/main/CONTRIBUTING.md) instructions
to build from source. Note if doning the latter then you must follow the instructions
to regenerate the parser if you are not on a Linux system.

## Basic Usage

`vnnlib::query::parseQueryFile` can be used to parse a VNN-LIB query into a structured Abstract Syntax Tree (AST) that can then be traversed.
```cpp
#include "VNNLib.h"

TQuery* query = vnnlib::query::parseQueryFile(std::string path);

for (const auto& assertion : query->assertions) {
    ...
}
```

`vnnlib::solver::Solver::verify` can be used to invoke a solver, and returns the verification status and, for SAT, the assignments in the order printed by the solver.
For example:

```cpp
#include "Solver.h"

vnnlib::solver::Solver solver("my-solver");
auto result = solver.verify("query.vnnlib", {{"N", "model.onnx"}});
if (result.assignments) {
    for (const auto& tensor : *result.assignments) {
        // Use tensor.name, tensor.dtype, tensor.shape and tensor.values.
    }
}
```

## Version compatibility

| VNNLIB-C++ version | VNNLIB version |
| --- | --- |
| v1.2 | v2.0 to v2.1 |
| v1.1 | v2.0 to v2.1 |
| v1.0.1 | v2.0 to v2.1 |
| v1.0 | v2.0 to v2.1 |

