#ifndef RV_CORE_SIM_COREMARK_LOADER_H
#define RV_CORE_SIM_COREMARK_LOADER_H

#include <cstdint>
#include <string>
#include <vector>

#include "axi_mem_model.h"
#include "mem_model.h"

struct CoreMarkResult {
    std::uint32_t magic;
    std::uint32_t status;
    std::uint32_t run_type;
    std::uint32_t iterations;
    std::uint32_t total_ticks_lo;
    std::uint32_t total_ticks_hi;
    std::uint32_t cycle_lo;
    std::uint32_t cycle_hi;
    std::uint32_t instret_lo;
    std::uint32_t instret_hi;
    std::uint32_t log_length;
    std::uint32_t validation_seen;
    std::uint32_t error_seen;
    std::uint32_t reserved0;
    std::uint32_t reserved1;
    std::uint32_t reserved2;
};

struct CoreMarkCase {
    std::string name;
    std::string meta_path;
    std::string run_kind;
    std::string elf_path;
    std::string bin_path;
    std::string dump_path;
    std::string result_local_path;
    std::string result_axi_path;
    std::string log_local_path;
    std::string log_axi_path;
    std::uint32_t tohost_addr;
    std::uint32_t report_addr;
    std::uint32_t log_buffer_addr;
    std::uint32_t log_capacity;
    std::uint32_t iterations;
    unsigned max_cycles;
};

std::vector<CoreMarkCase> load_coremark_manifest(const std::string& manifest_path);

void load_coremark_binary(const CoreMarkCase& test, SplitMemoryModel* mem);
void load_coremark_binary(const CoreMarkCase& test, AxiMemoryModel* imem, AxiMemoryModel* dmem);

CoreMarkResult read_coremark_result(const SplitMemoryModel& mem, std::uint32_t addr);
CoreMarkResult read_coremark_result(const AxiMemoryModel& mem, std::uint32_t addr);

std::string read_coremark_log(const SplitMemoryModel& mem, std::uint32_t addr, std::uint32_t length);
std::string read_coremark_log(const AxiMemoryModel& mem, std::uint32_t addr, std::uint32_t length);

double coremark_cpi(const CoreMarkResult& result);
double coremark_per_mhz(const CoreMarkResult& result);
std::uint64_t coremark_cycles(const CoreMarkResult& result);
std::uint64_t coremark_instret(const CoreMarkResult& result);

#endif
