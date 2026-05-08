#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
UPSTREAM_DIR="${ROOT_DIR}/tests/riscv-arch-test.upstream"
TARGET_DIR="${ROOT_DIR}/tests/riscv-arch-test/config/rv_core_rv32i_zicsr_m"
BUILD_DIR="${ROOT_DIR}/tests/riscv-arch-test/build"
TOOLCHAIN_DIR="${ROOT_DIR}/tools/xpack-riscv-none-elf-gcc-15.2.0-1/bin"

CC="${TOOLCHAIN_DIR}/riscv-none-elf-gcc"
OBJCOPY="${TOOLCHAIN_DIR}/riscv-none-elf-objcopy"
OBJDUMP="${TOOLCHAIN_DIR}/riscv-none-elf-objdump"
NM="${TOOLCHAIN_DIR}/riscv-none-elf-nm"

COMMON_FLAGS=(
  -march=rv32i_zicsr
  -mabi=ilp32
  -static
  -mcmodel=medany
  -fvisibility=hidden
  -nostdlib
  -nostartfiles
  -DXLEN=32
  -DTEST_FLEN=32
  -Wl,--no-relax
)

INCLUDE_FLAGS=(
  -I"${TARGET_DIR}"
  -I"${UPSTREAM_DIR}/tests/env"
)

LINK_FLAGS=(
  -T"${TARGET_DIR}/link.ld"
)

if [ ! -x "${CC}" ]; then
  echo "Missing workspace-local toolchain: ${CC}" >&2
  exit 1
fi

mkdir -p "${BUILD_DIR}/bin" "${BUILD_DIR}/elf" "${BUILD_DIR}/dump" \
         "${BUILD_DIR}/meta" "${BUILD_DIR}/signatures/dut/local" \
         "${BUILD_DIR}/signatures/dut/axi" "${BUILD_DIR}/signatures/ref/local" \
         "${BUILD_DIR}/signatures/ref/axi"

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

emit_manifest() {
  local list_file="$1"
  local manifest_path="$2"
  local include_in_axi="$3"

  : > "${manifest_path}"

  while IFS= read -r rel_path || [ -n "${rel_path}" ]; do
    if [ -z "${rel_path}" ]; then
      continue
    fi

    local src_path="${UPSTREAM_DIR}/tests/${rel_path}"
    local stem="${rel_path//\//-}"
    stem="${stem%.S}"
    local elf_path="${BUILD_DIR}/elf/${stem}.elf"
    local bin_path="${BUILD_DIR}/bin/${stem}.bin"
    local dump_path="${BUILD_DIR}/dump/${stem}.dump"
    local meta_path="${BUILD_DIR}/meta/${stem}.meta"
    local sig_dut_local="${BUILD_DIR}/signatures/dut/local/${stem}.signature.hex"
    local sig_ref_local="${BUILD_DIR}/signatures/ref/local/${stem}.signature.hex"
    local sig_dut_axi="${BUILD_DIR}/signatures/dut/axi/${stem}.signature.hex"
    local sig_ref_axi="${BUILD_DIR}/signatures/ref/axi/${stem}.signature.hex"
    local tohost_addr
    local sig_begin
    local sig_end

    if [ ! -f "${src_path}" ]; then
      echo "Missing upstream arch-test source: ${src_path}" >&2
      exit 1
    fi

    "${CC}" "${COMMON_FLAGS[@]}" "${INCLUDE_FLAGS[@]}" "${LINK_FLAGS[@]}" \
      "${src_path}" -o "${elf_path}"
    "${OBJCOPY}" -O binary "${elf_path}" "${bin_path}"
    "${OBJDUMP}" --disassemble-all --disassemble-zeroes "${elf_path}" > "${dump_path}"

    tohost_addr="$(extract_symbol "${elf_path}" "tohost")"
    sig_begin="$(extract_symbol "${elf_path}" "begin_signature")"
    sig_end="$(extract_symbol "${elf_path}" "end_signature")"

    cat > "${meta_path}" <<EOF
name=${stem}
source=${src_path}
elf=${elf_path}
bin=${bin_path}
dump=${dump_path}
tohost=${tohost_addr}
signature_begin=${sig_begin}
signature_end=${sig_end}
signature_dut_local=${sig_dut_local}
signature_ref_local=${sig_ref_local}
signature_dut_axi=${sig_dut_axi}
signature_ref_axi=${sig_ref_axi}
max_cycles=200000
include_in_axi=${include_in_axi}
EOF

    printf "%s\t%s\n" "${stem}" "${meta_path}" >> "${manifest_path}"
  done < "${list_file}"
}

emit_manifest "${ROOT_DIR}/tests/riscv-arch-test/upstream_tests_local.txt" \
  "${BUILD_DIR}/manifest_local.tsv" "0"

emit_manifest "${ROOT_DIR}/tests/riscv-arch-test/upstream_tests_axi.txt" \
  "${BUILD_DIR}/manifest_axi.tsv" "1"

echo "Built upstream riscv-arch-tests into ${BUILD_DIR}"
