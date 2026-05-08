#ifndef RV_CORE_SIM_RISCV_SMOKE_SUITE_H
#define RV_CORE_SIM_RISCV_SMOKE_SUITE_H

#include <cstdint>
#include <string>
#include <vector>

#include "axi_mem_model.h"
#include "mem_model.h"

struct RiscvWordInit {
    std::uint32_t addr;
    std::uint32_t data;
};

struct RiscvSmokeTest {
    std::string name;
    std::vector<RiscvWordInit> imem_words;
    std::vector<RiscvWordInit> dmem_words;
    unsigned max_cycles;
    bool include_in_axi_smoke;
};

constexpr std::uint32_t kRiscvTestsTrapBase = 0x00000100u;
constexpr std::uint32_t kRiscvTestsTohost   = 0x00000300u;
constexpr std::uint32_t kRiscvTestsDataBase = 0x00000400u;

std::vector<RiscvSmokeTest> build_riscv_smoke_tests();
void load_riscv_smoke_test(const RiscvSmokeTest& test, SplitMemoryModel* mem);
void load_riscv_smoke_test(const RiscvSmokeTest& test, AxiMemoryModel* imem,
                           AxiMemoryModel* dmem);

#endif
