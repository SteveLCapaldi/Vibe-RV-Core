#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
UPSTREAM_DIR="${ROOT_DIR}/tests/coremark.upstream"
PORT_DIR="${ROOT_DIR}/tests/coremark"
BUILD_DIR="${ROOT_DIR}/tests/coremark/build"
TOOLCHAIN_DIR="${ROOT_DIR}/tools/xpack-riscv-none-elf-gcc-15.2.0-1/bin"

CC="${TOOLCHAIN_DIR}/riscv-none-elf-gcc"
OBJCOPY="${TOOLCHAIN_DIR}/riscv-none-elf-objcopy"
OBJDUMP="${TOOLCHAIN_DIR}/riscv-none-elf-objdump"
NM="${TOOLCHAIN_DIR}/riscv-none-elf-nm"

VALIDATION_ITERATIONS="${COREMARK_VALIDATION_ITERATIONS:-1}"
PERFORMANCE_ITERATIONS="${COREMARK_PERFORMANCE_ITERATIONS:-1}"
TOTAL_DATA_SIZE="${COREMARK_TOTAL_DATA_SIZE:-2000}"
MAX_CYCLES="${COREMARK_MAX_CYCLES:-80000000}"
COREMARK_EXECS_MASK="${COREMARK_EXECS_MASK:-1}"

COMMON_CFLAGS=(
  -march=rv32i_zicsr
  -mabi=ilp32
  -mcmodel=medany
  -fvisibility=hidden
  -ffreestanding
  -fno-builtin
  -O3
  -Wall
  -Wextra
  -I"${PORT_DIR}"
  -I"${UPSTREAM_DIR}"
  -DTOTAL_DATA_SIZE="${TOTAL_DATA_SIZE}"
  -DCOREMARK_EXECS_MASK="${COREMARK_EXECS_MASK}"
  -DMAIN_HAS_NOARGC=1
  -DFLAGS_STR="\"-O3 -march=rv32i_zicsr -mabi=ilp32\""
)

LINK_FLAGS=(
  -nostdlib
  -nostartfiles
  -static
  -Wl,--no-relax
  -T"${PORT_DIR}/link.ld"
  -lgcc
)

UPSTREAM_SRCS=(
  "${UPSTREAM_DIR}/core_list_join.c"
  "${UPSTREAM_DIR}/core_matrix.c"
  "${UPSTREAM_DIR}/core_state.c"
  "${UPSTREAM_DIR}/core_util.c"
  "${PORT_DIR}/ee_printf.c"
)

extract_symbol() {
  local elf_path="$1"
  local symbol_name="$2"
  local value

  value="$("${NM}" -n "${elf_path}" | awk -v sym="${symbol_name}" '$3 == sym { print $1; exit }')"
  if [ -z "${value}" ]; then
    echo "0"
  else
    printf "0x%s" "${value}"
  fi
}

compile_case() {
  local case_name="$1"
  local run_kind="$2"
  local iterations="$3"

  local case_dir="${BUILD_DIR}/obj/${case_name}"
  local elf_path="${BUILD_DIR}/elf/${case_name}.elf"
  local bin_path="${BUILD_DIR}/bin/${case_name}.bin"
  local dump_path="${BUILD_DIR}/dump/${case_name}.dump"
  local meta_path="${BUILD_DIR}/meta/${case_name}.meta"
  local result_local="${BUILD_DIR}/results/local/${case_name}.result.txt"
  local result_axi="${BUILD_DIR}/results/axi/${case_name}.result.txt"
  local log_local="${BUILD_DIR}/logs/local/${case_name}.log"
  local log_axi="${BUILD_DIR}/logs/axi/${case_name}.log"
  local tohost_addr
  local report_addr
  local log_addr

  rm -rf "${case_dir}"
  mkdir -p "${case_dir}"

  local case_cflags=("${COMMON_CFLAGS[@]}" -DITERATIONS="${iterations}")

  if [ "${run_kind}" = "validation" ]; then
    case_cflags+=(-DVALIDATION_RUN=1 -DCOREMARK_RUN_VALIDATION=1)
  else
    case_cflags+=(-DPERFORMANCE_RUN=1)
  fi

  "${CC}" "${case_cflags[@]}" -c "${PORT_DIR}/crt0.S" -o "${case_dir}/crt0.o"
  "${CC}" "${case_cflags[@]}" -c "${UPSTREAM_DIR}/core_main.c" -Dmain=coremark_entry -o "${case_dir}/core_main.o"
  "${CC}" "${case_cflags[@]}" -c "${PORT_DIR}/core_portme.c" -o "${case_dir}/core_portme.o"
  "${CC}" "${case_cflags[@]}" -c "${PORT_DIR}/coremark_wrapper.c" -o "${case_dir}/coremark_wrapper.o"

  for src in "${UPSTREAM_SRCS[@]}"; do
    local base
    base="$(basename "${src}" .c)"
    "${CC}" "${case_cflags[@]}" -c "${src}" -o "${case_dir}/${base}.o"
  done

  "${CC}" "${case_dir}/crt0.o" "${case_dir}/core_main.o" "${case_dir}/core_portme.o" \
    "${case_dir}/coremark_wrapper.o" "${case_dir}/core_list_join.o" \
    "${case_dir}/core_matrix.o" "${case_dir}/core_state.o" \
    "${case_dir}/core_util.o" "${case_dir}/ee_printf.o" \
    "${LINK_FLAGS[@]}" -o "${elf_path}"

  "${OBJCOPY}" -O binary "${elf_path}" "${bin_path}"
  "${OBJDUMP}" --disassemble-all --disassemble-zeroes "${elf_path}" > "${dump_path}"

  tohost_addr="$(extract_symbol "${elf_path}" "tohost")"
  report_addr="$(extract_symbol "${elf_path}" "coremark_result")"
  log_addr="$(extract_symbol "${elf_path}" "coremark_log_buffer")"

  cat > "${meta_path}" <<EOF
name=${case_name}
run_kind=${run_kind}
iterations=${iterations}
elf=${elf_path}
bin=${bin_path}
dump=${dump_path}
tohost=${tohost_addr}
report=${report_addr}
log_buffer=${log_addr}
log_capacity=4096
result_local=${result_local}
result_axi=${result_axi}
log_local=${log_local}
log_axi=${log_axi}
max_cycles=${MAX_CYCLES}
EOF
}

if [ ! -x "${CC}" ]; then
  echo "Missing workspace-local toolchain: ${CC}" >&2
  exit 1
fi

if [ ! -d "${UPSTREAM_DIR}" ]; then
  echo "Missing upstream CoreMark tree: ${UPSTREAM_DIR}" >&2
  exit 1
fi

mkdir -p "${BUILD_DIR}/bin" "${BUILD_DIR}/elf" "${BUILD_DIR}/dump" \
         "${BUILD_DIR}/meta" "${BUILD_DIR}/obj" \
         "${BUILD_DIR}/logs/local" "${BUILD_DIR}/logs/axi" \
         "${BUILD_DIR}/results/local" "${BUILD_DIR}/results/axi"

compile_case "coremark-validation" "validation" "${VALIDATION_ITERATIONS}"
compile_case "coremark-performance" "performance" "${PERFORMANCE_ITERATIONS}"

{
  printf "coremark-validation\t%s\n" "${BUILD_DIR}/meta/coremark-validation.meta"
  printf "coremark-performance\t%s\n" "${BUILD_DIR}/meta/coremark-performance.meta"
} > "${BUILD_DIR}/manifest_local.tsv"

cp "${BUILD_DIR}/manifest_local.tsv" "${BUILD_DIR}/manifest_axi.tsv"

echo "Built CoreMark cases into ${BUILD_DIR}"
