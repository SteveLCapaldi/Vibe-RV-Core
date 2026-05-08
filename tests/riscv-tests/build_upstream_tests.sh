#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
UPSTREAM_DIR="${ROOT_DIR}/tests/riscv-tests.upstream"
TARGET_ENV_DIR="${ROOT_DIR}/tests/riscv-tests/env/p"
BUILD_DIR="${ROOT_DIR}/tests/riscv-tests/build"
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
)

INCLUDE_FLAGS=(
  -I"${TARGET_ENV_DIR}"
  -I"${UPSTREAM_DIR}/isa/macros/scalar"
)

LINK_FLAGS=(
  -T"${TARGET_ENV_DIR}/link.ld"
)

if [ ! -x "${CC}" ]; then
  echo "Missing workspace-local toolchain: ${CC}" >&2
  exit 1
fi

mkdir -p "${BUILD_DIR}/bin" "${BUILD_DIR}/elf" "${BUILD_DIR}/dump" \
         "${BUILD_DIR}/meta" "${BUILD_DIR}/signatures/local" \
         "${BUILD_DIR}/signatures/axi"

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

  while IFS= read -r test_name || [ -n "${test_name}" ]; do
    if [ -z "${test_name}" ]; then
      continue
    fi

    local src_path="${UPSTREAM_DIR}/isa/${test_name}.S"
    local stem="${test_name//\//-}"
    local elf_path="${BUILD_DIR}/elf/${stem}.elf"
    local bin_path="${BUILD_DIR}/bin/${stem}.bin"
    local dump_path="${BUILD_DIR}/dump/${stem}.dump"
    local meta_path="${BUILD_DIR}/meta/${stem}.meta"
    local sig_local="${BUILD_DIR}/signatures/local/${stem}.signature.hex"
    local sig_axi="${BUILD_DIR}/signatures/axi/${stem}.signature.hex"
    local tohost_addr
    local sig_begin
    local sig_end

    if [ ! -f "${src_path}" ]; then
      echo "Missing upstream test source: ${src_path}" >&2
      exit 1
    fi

    "${CC}" "${COMMON_FLAGS[@]}" "${INCLUDE_FLAGS[@]}" "${LINK_FLAGS[@]}" \
      "${src_path}" -o "${elf_path}"
    "${OBJCOPY}" -O binary "${elf_path}" "${bin_path}"
    "${OBJDUMP}" --disassemble-all --disassemble-zeroes --section=.text.init \
      --section=.text --section=.data --section=.tohost "${elf_path}" > "${dump_path}"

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
signature_local=${sig_local}
signature_axi=${sig_axi}
max_cycles=40000
include_in_axi=${include_in_axi}
EOF

    printf "%s\t%s\n" "${stem}" "${meta_path}" >> "${manifest_path}"
  done < "${list_file}"
}

emit_manifest "${ROOT_DIR}/tests/riscv-tests/upstream_tests_local.txt" \
  "${BUILD_DIR}/manifest_local.tsv" "0"

emit_manifest "${ROOT_DIR}/tests/riscv-tests/upstream_tests_axi.txt" \
  "${BUILD_DIR}/manifest_axi.tsv" "1"

echo "Built upstream riscv-tests into ${BUILD_DIR}"
