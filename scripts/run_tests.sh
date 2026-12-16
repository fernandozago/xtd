#!/usr/bin/env bash
# =============================================================================
#  run_tests.sh - build and run the xtd unit tests (Linux)
#
#  Usage:
#    ./scripts/run_tests.sh                            run every test suite
#    ./scripts/run_tests.sh --lib=channels             run one test suite
#    ./scripts/run_tests.sh --lib=channels,pipelines   run several test suites
#    ./scripts/run_tests.sh --release                  build and run in Release (default: Debug)
#
#  Options:
#    --lib=<a,b>  run only the listed suites
#    --release    use the Release build type (omit for Debug)
#    --help       show this help
#
#  Steps:
#    1. configures and builds the "linux-gcc-debug" preset, or
#       "linux-gcc-release" with --release
#    2. runs the selected suites with CTest
#    3. JUnit reports go to build/linux-gcc/test-results/<name>.xml
#
#  Exit code: 0 when every selected test passes, non-zero otherwise.
# =============================================================================
set -Eeuo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PRESET="linux-gcc-debug"

usage() {
    sed -n '5,13p' "${BASH_SOURCE[0]}" | sed -E 's/^# ? ?//'
}

die() {
    echo "[ERROR] $*" >&2
    exit 1
}

# --- Arguments ----------------------------------------------------------------
# No arguments: every suite. --lib=a,b: only the listed suites.
libs=()
release=0

for arg in "$@"; do
    case "${arg}" in
        --release)  release=1 ;;
        --lib=*)
            IFS=',' read -r -a parsed <<< "${arg#--lib=}"
            for name in "${parsed[@]}"; do
                if [[ -n "${name}" ]]; then libs+=("${name}"); fi
            done
            (( ${#libs[@]} > 0 )) || die "--lib needs at least one name: --lib=<name>[,<name>...]"
            ;;
        -h|--help)  usage; exit 0 ;;
        *)          echo "Unknown option: ${arg}" >&2; usage; exit 2 ;;
    esac
done

run_all=0
(( ${#libs[@]} > 0 )) || run_all=1

if (( release )); then PRESET="linux-gcc-release"; fi
RESULTS_DIR="build/linux-gcc/test-results"

cd "${ROOT}"

# --- Validate suite names (one suite per tests/<name>.cpp) -----------------------
mapfile -t available < <(find tests -maxdepth 1 -name '*.cpp' ! -name main.cpp -printf '%f\n' | sed 's/\.cpp$//' | sort)

for lib in "${libs[@]}"; do
    printf '%s\n' "${available[@]}" | grep -qx -- "${lib}" \
        || die "unknown test suite '${lib}'. Available: ${available[*]}"
done

command -v cmake >/dev/null || die "cmake not found (sudo apt install -y cmake)"
command -v ctest >/dev/null || die "ctest not found (it is part of the cmake package)"

if (( run_all )); then
    selection="all"
else
    selection="$(IFS=','; echo "${libs[*]}")"
fi

echo "Preset      : ${PRESET}"
echo "Test suites : ${selection}"
echo

# --- Build ----------------------------------------------------------------------------
cmake --preset "${PRESET}"

# Single executable: every suite plus the header self-containment check.
cmake --build --preset "${PRESET}" -j "$(nproc)" --target tests

# --- Test -----------------------------------------------------------------------------
# CTest test names match the suite names (tests/<name>.cpp -> test "<name>"),
# each one runs `tests --lib=<name>`.
ctest_args=(--preset "${PRESET}" --no-tests=error)
if (( ! run_all )); then
    ctest_args+=(--tests-regex "^($(IFS='|'; echo "${libs[*]}"))\$")
fi

status=0
ctest "${ctest_args[@]}" || status=$?

echo
echo "JUnit reports: ${ROOT}/${RESULTS_DIR}"

if (( status != 0 )); then
    echo "[FAILED] one or more test suites failed (ctest exit code ${status})." >&2
    exit "${status}"
fi

echo "All selected test suites passed."
