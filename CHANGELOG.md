# Version 1.2

* Updated the `vnnlib::solver::Solver::verify` method to return the SAT assignment when available.

* Fixed `vnnlib::solver::Solver` methods interfering with each other, and with other child processes, when called concurrently from multiple threads.

* `vnnlib::solver::Solver` methods now throw `vnnlib::solver::SolverException`, a subclass of `VNNLibException`, when the solver cannot be run or its output cannot be understood. Its `kind()` distinguishes a solver that could not be started, was terminated by a signal, exited with a non-zero exit code, or produced malformed output, and its `details()` give the command that was run, the solver's stdout and stderr, the exit code or signal, and the line of malformed output. The message explains what went wrong, including the specific problem with malformed output.

* Improved `vnnlib::solver::Solver`'s coverage of the solver command-line interface in the standard:
  * Added `name()` and `version()` for the `--name` and `--version` global options.
  * Added the `unsatProofs` parameter to `verify` to request a proof of unsatisfiability, and the `extraArguments` parameter to pass non-standard arguments to the solver.
  * Added `supportsUnsatProofs()` and `supportsOnnxOperatorsUnsatProofs()`.
  * Added `supportsNonStandard(capability)` to query capabilities not defined by the standard, returning the lines of the solver's output.

# Version 1.1

* Moved the Query API into the `vnnlib::query` namespace. Existing global names remain available for backwards compatibility and are marked `[[deprecated]]`.

* Added new API for interacting with solvers in the `vnnlib::solver` namespace.

* Standardised the Query API to use `isomorphic-to` (and the corresponding variable names) instead of `isometric-to`.

* As per the standard, the type-checker now rejects floating point constants that aren't exactly representable in the chosen floating point type, i.e. if `x` is a variable with a type `float32` then `x < 0.1` is not a valid assertion as `0.1` cannot be precisely represented in `float32`.

# Version 1.0.1

* Fixed bug where the parser was expecting `Real` as the type. Parser now correctly only accepts `real` as per the standard document.

# Version 1.0

* Initial release.
