# Version 1.2

* Updated the `vnnlib::solver::Solver::verify` method to return the SAT assignment when available.

* Fixed `vnnlib::solver::Solver` methods interfering with each other, and with other child processes, when called concurrently from multiple threads.

# Version 1.1

* Moved the Query API into the `vnnlib::query` namespace. Existing global names remain available for backwards compatibility and are marked `[[deprecated]]`.

* Added new API for interacting with solvers in the `vnnlib::solver` namespace.

* Standardised the Query API to use `isomorphic-to` (and the corresponding variable names) instead of `isometric-to`.

* As per the standard, the type-checker now rejects floating point constants that aren't exactly representable in the chosen floating point type, i.e. if `x` is a variable with a type `float32` then `x < 0.1` is not a valid assertion as `0.1` cannot be precisely represented in `float32`.

# Version 1.0.1

* Fixed bug where the parser was expecting `Real` as the type. Parser now correctly only accepts `real` as per the standard document.

# Version 1.0

* Initial release.
