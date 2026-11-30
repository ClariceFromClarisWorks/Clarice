# Regression fixtures

The test tree contains host shims, C harnesses, input/expected-output fixtures and
conditional guest instrumentation. Historical directory names identify the code
area that introduced a test; they are not release or acceptance claims.

Start with [the test guide](../docs/TESTING.md). Host wrappers compile production
code against controlled native API shims. Some focused Python checks extract
source regions, so presentation changes must preserve their assertions and update
markers as necessary. Guest `.inc` fixtures are included only under diagnostic
build flags; do not remove them without checking production conditional includes.

Generated results belong under ignored `work/`. Test reports, captures, personal
machine setup and campaign journals are maintained privately outside this tree.
