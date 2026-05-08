#ifndef RV_CORE_SIM_RISCV_ARCH_LOADER_H
#define RV_CORE_SIM_RISCV_ARCH_LOADER_H

#include <cstdint>
#include <string>
#include <vector>

#include "axi_mem_model.h"
#include "mem_model.h"

struct ArchTestCase {
    std::string name;
    std::string meta_path;
    std::string source_path;
    std::string elf_path;
    std::string bin_path;
    std::string dump_path;
    std::string signature_dut_local_path;
    std::string signature_ref_local_path;
    std::string signature_dut_axi_path;
    std::string signature_ref_axi_path;
    std::uint32_t tohost_addr;
    std::uint32_t signature_begin;
    std::uint32_t signature_end;
    unsigned max_cycles;
    bool include_in_axi;
};

std::vector<ArchTestCase> load_arch_manifest(const std::string& manifest_path);
std::vector<ArchTestCase> filter_arch_tests(const std::vector<ArchTestCase>& all_tests,
                                            const std::vector<std::string>& requested);

void load_arch_binary(const ArchTestCase& test, SplitMemoryModel* mem);
void load_arch_binary(const ArchTestCase& test, AxiMemoryModel* imem, AxiMemoryModel* dmem);

void write_arch_signature_hex(const SplitMemoryModel& mem, std::uint32_t begin, std::uint32_t end,
                              const std::string& output_path);
void write_arch_signature_hex(const AxiMemoryModel& mem, std::uint32_t begin, std::uint32_t end,
                              const std::string& output_path);

bool compare_signature_files(const std::string& lhs_path, const std::string& rhs_path,
                             std::string* summary);

#endif
