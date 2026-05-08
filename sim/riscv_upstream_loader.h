#ifndef RV_CORE_SIM_RISCV_UPSTREAM_LOADER_H
#define RV_CORE_SIM_RISCV_UPSTREAM_LOADER_H

#include <cstdint>
#include <string>
#include <vector>

#include "axi_mem_model.h"
#include "mem_model.h"

struct UpstreamTestCase {
    std::string name;
    std::string meta_path;
    std::string source_path;
    std::string elf_path;
    std::string bin_path;
    std::string dump_path;
    std::string signature_local_path;
    std::string signature_axi_path;
    std::uint32_t tohost_addr;
    std::uint32_t signature_begin;
    std::uint32_t signature_end;
    unsigned max_cycles;
    bool include_in_axi;
};

std::vector<UpstreamTestCase> load_upstream_manifest(const std::string& manifest_path);
std::vector<UpstreamTestCase> filter_upstream_tests(const std::vector<UpstreamTestCase>& all_tests,
                                                    const std::vector<std::string>& requested);

void load_upstream_binary(const UpstreamTestCase& test, SplitMemoryModel* mem);
void load_upstream_binary(const UpstreamTestCase& test, AxiMemoryModel* imem, AxiMemoryModel* dmem);

void write_signature_hex(const SplitMemoryModel& mem, std::uint32_t begin, std::uint32_t end,
                         const std::string& output_path);
void write_signature_hex(const AxiMemoryModel& mem, std::uint32_t begin, std::uint32_t end,
                         const std::string& output_path);

#endif
