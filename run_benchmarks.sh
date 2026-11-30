#!/usr/bin/env bash
# =============================================================================
#  run_benchmarks.sh - build and run the xtd benchmarks (Linux)
#
#  Usage:
#    ./run_benchmarks.sh                            run every benchmark
#    ./run_benchmarks.sh --lib=channels             run one benchmark
#    ./run_benchmarks.sh --lib=channels,pipelines   run several benchmarks
#
#  Options:
#    --help       show this help
#
#  Steps:
#    1. configures and builds the "linux-benchmark" preset (GCC, Release)
#    2. runs the selected benchmarks, one at a time
#    3. writes the results to benchmarks/results/linux/<name>.md
#
#  The script never commits or pushes; review and commit the results yourself.
# =============================================================================
set -Eeuo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PRESET="linux-benchmark"
RESULTS_DIR="benchmarks/results/linux"

usage() {
    sed -n '5,11p' "${BASH_SOURCE[0]}" | sed -E 's/^# ? ?//'
}

die() {
    echo "[ERROR] $*" >&2
    exit 1
}

# --- Arguments ----------------------------------------------------------------
# No arguments: every benchmark. --lib=a,b: only the listed benchmarks.
libs=()

for arg in "$@"; do
    case "${arg}" in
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

cd "${ROOT}"

# --- Validate benchmark names --------------------------------------------------
mapfile -t available < <(find benchmarks -maxdepth 1 -name '*.cpp' -printf '%f\n' | sed 's/\.cpp$//' | sort)

for lib in "${libs[@]}"; do
    printf '%s\n' "${available[@]}" | grep -qx -- "${lib}" \
        || die "unknown benchmark '${lib}'. Available: ${available[*]}"
done

if (( run_all )); then
    targets=(run_benchmarks)
    selection="all"
else
    targets=()
    for lib in "${libs[@]}"; do targets+=("run_benchmark_${lib}"); done
    selection="$(IFS=','; echo "${libs[*]}")"
fi

command -v cmake >/dev/null || die "cmake not found (sudo apt install -y cmake)"

echo "Preset     : ${PRESET}"
echo "Benchmarks : ${selection}"
echo

# --- Build ----------------------------------------------------------------------------
cmake --preset "${PRESET}"

# Compile in parallel first...
if (( run_all )); then
    cmake --build --preset "${PRESET}" -j "$(nproc)"
else
    build_targets=()
    for lib in "${libs[@]}"; do build_targets+=("xtd_bench_${lib}"); done
    cmake --build --preset "${PRESET}" -j "$(nproc)" --target "${build_targets[@]}"
fi

# --- Run --------------------------------------------------------------------------------
# ...then run, one benchmark at a time (-j 1) so they never compete for the CPU.
for target in "${targets[@]}"; do
    cmake --build --preset "${PRESET}" -j 1 --target "${target}"
done

echo
echo "Results: ${ROOT}/${RESULTS_DIR}"
