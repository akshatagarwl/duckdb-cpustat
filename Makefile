PROJ_DIR := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))

# Configuration of extension
EXT_NAME=cpustat
EXT_CONFIG=${PROJ_DIR}extension_config.cmake

# DuckDB reports a dev version unless told the tag. A local build must match the v2.0.1 CLI
# that loads it. Change this with the duckdb submodule.
OVERRIDE_GIT_DESCRIBE ?= v2.0.1

include extension-ci-tools/makefiles/duckdb_extension.Makefile

# `make test` passes when `require cpustat` skips every file. This target fails instead.
.PHONY: test-require
test-require:
	./build/release/test/unittest --require cpustat "$(TESTS_BASE_DIRECTORY)*"
