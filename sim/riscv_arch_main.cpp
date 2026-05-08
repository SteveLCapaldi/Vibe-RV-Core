#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "Vcore_top.h"
#include "difftest_ref.h"
#include "mem_model.h"
#include "riscv_arch_loader.h"
#include "verilated.h"

namespace {

struct RunResult {
    bool pass;
    std::uint32_t code;
    std::string detail;
};

std::string hex32(std::uint32_t value) {
    std::ostringstream oss;
    oss << "0x" << std::hex << std::uppercase << value;
    return oss.str();
}

std::vector<std::string> collect_requested_tests(int argc, char** argv) {
    std::vector<std::string> names;

    for (int idx = 1; idx < argc; ++idx) {
        std::string arg(argv[idx]);
        if ((arg == "--list") || (arg == "--all")) {
            continue;
        }
        names.push_back(arg);
    }

    return names;
}

void settle_dut(Vcore_top* dut, SplitMemoryModel* mem, MemResponse* dmem_resp) {
    dut->ext_irq_i = 0;
    dut->timer_irq_i = 0;
    dut->soft_irq_i = 0;
    dut->time_i = 0ull;
    dut->eval();

    MemResponse imem = mem->step_imem(dut->imem_req_o != 0, dut->imem_addr_o);
    dut->imem_ready_i = imem.ready ? 1 : 0;
    dut->imem_rdata_i = imem.rdata;
    dut->imem_err_i = imem.err ? 1 : 0;
    dut->eval();

    *dmem_resp = mem->step_dmem(dut->dmem_req_o != 0, dut->dmem_wen_o != 0,
                                dut->dmem_addr_o, dut->dmem_wdata_o,
                                static_cast<std::uint8_t>(dut->dmem_wmask_o));
    dut->dmem_ready_i = dmem_resp->ready ? 1 : 0;
    dut->dmem_rdata_i = dmem_resp->rdata;
    dut->dmem_err_i = dmem_resp->err ? 1 : 0;
    dut->eval();
}

void reset_dut(Vcore_top* dut, SplitMemoryModel* mem) {
    dut->clk = 0;
    dut->rst_n = 0;
    dut->ext_irq_i = 0;
    dut->timer_irq_i = 0;
    dut->soft_irq_i = 0;
    dut->time_i = 0ull;
    dut->imem_ready_i = 0;
    dut->imem_rdata_i = 0u;
    dut->imem_err_i = 0;
    dut->dmem_ready_i = 0;
    dut->dmem_rdata_i = 0u;
    dut->dmem_err_i = 0;
    dut->eval();

    dut->clk = 1;
    dut->eval();
    dut->clk = 0;
    dut->rst_n = 1;
    dut->eval();

    mem->reset_ports();
}

RunResult run_dut(const ArchTestCase& test) {
    Vcore_top dut;
    SplitMemoryModel mem(262144u, 262144u);
    load_arch_binary(test, &mem);
    reset_dut(&dut, &mem);
    std::vector<std::string> recent_events;

    for (unsigned cycle = 0; cycle < test.max_cycles; ++cycle) {
        MemResponse dmem_resp{};
        settle_dut(&dut, &mem, &dmem_resp);

        if (dut.commit_valid_o != 0) {
            std::ostringstream oss;
            oss << "C@" << hex32(dut.commit_pc_o) << ":" << hex32(dut.commit_instr_o);
            recent_events.push_back(oss.str());
        }

        if (dut.trap_taken_o != 0) {
            std::ostringstream oss;
            oss << "T@" << hex32(dut.trap_mcause_o);
            recent_events.push_back(oss.str());
        }

        if (recent_events.size() > 24u) {
            recent_events.erase(recent_events.begin());
        }

        if (dmem_resp.write_committed && (dmem_resp.write_addr == test.tohost_addr)) {
            std::uint32_t code = mem.read_dmem_word(test.tohost_addr);
            write_arch_signature_hex(mem, test.signature_begin, test.signature_end,
                                     test.signature_dut_local_path);

            std::ostringstream oss;
            oss << "pc=" << hex32(dut.core_top__DOT__u_ifu__DOT__pc_r)
                << " commit_pc=" << hex32(dut.commit_pc_o)
                << " trap=" << (dut.trap_taken_o != 0)
                << " trap_mcause=" << hex32(dut.trap_mcause_o)
                << " tohost=" << hex32(code);
            if (!recent_events.empty()) {
                oss << " recent=";
                for (std::size_t idx = 0u; idx < recent_events.size(); ++idx) {
                    if (idx != 0u) {
                        oss << ",";
                    }
                    oss << recent_events[idx];
                }
            }
            return {code == 1u, code, oss.str()};
        }

        dut.clk = 1;
        dut.eval();
        dut.clk = 0;
        dut.eval();
    }

    std::ostringstream oss;
    oss << test.name << ": DUT timed out pc="
        << hex32(dut.core_top__DOT__u_ifu__DOT__pc_r);
    throw std::runtime_error(oss.str());
}

RunResult run_ref(const ArchTestCase& test) {
    SplitMemoryModel mem(262144u, 262144u);
    DiffTestRef ref;
    RefInterruptLines irqs{};

    load_arch_binary(test, &mem);
    mem.reset_ports();
    ref.reset();

    for (unsigned cycle = 0; cycle < test.max_cycles; ++cycle) {
        RefEvent event = ref.step(irqs, &mem);
        (void)event;

        std::uint32_t code = mem.read_dmem_word(test.tohost_addr);
        if (code != 0u) {
            write_arch_signature_hex(mem, test.signature_begin, test.signature_end,
                                     test.signature_ref_local_path);

            std::ostringstream oss;
            oss << "pc=" << hex32(ref.pc())
                << " mcause=" << hex32(ref.mcause())
                << " mepc=" << hex32(ref.mepc())
                << " tohost=" << hex32(code);
            return {code == 1u, code, oss.str()};
        }
    }

    std::ostringstream oss;
    oss << test.name << ": REF timed out pc=" << hex32(ref.pc());
    throw std::runtime_error(oss.str());
}

}  // namespace

int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);

    try {
        std::vector<ArchTestCase> all_tests =
            load_arch_manifest("tests/riscv-arch-test/build/manifest_local.tsv");

        for (int idx = 1; idx < argc; ++idx) {
            if (std::string(argv[idx]) == "--list") {
                for (const auto& test : all_tests) {
                    std::cout << test.name << std::endl;
                }
                return EXIT_SUCCESS;
            }
        }

        std::vector<ArchTestCase> selected =
            filter_arch_tests(all_tests, collect_requested_tests(argc, argv));

        for (const auto& test : selected) {
            RunResult dut = run_dut(test);
            if (!dut.pass) {
                std::ostringstream oss;
                oss << test.name << ": DUT FAIL code=" << hex32(dut.code)
                    << " source=" << test.source_path << " " << dut.detail;
                throw std::runtime_error(oss.str());
            }

            RunResult ref = run_ref(test);
            if (!ref.pass) {
                std::ostringstream oss;
                oss << test.name << ": REF FAIL code=" << hex32(ref.code)
                    << " source=" << test.source_path << " " << ref.detail;
                throw std::runtime_error(oss.str());
            }

            std::string sig_summary;
            if (!compare_signature_files(test.signature_dut_local_path,
                                         test.signature_ref_local_path,
                                         &sig_summary)) {
                std::ostringstream oss;
                oss << test.name << ": signature mismatch " << sig_summary
                    << " dut=" << test.signature_dut_local_path
                    << " ref=" << test.signature_ref_local_path;
                throw std::runtime_error(oss.str());
            }

            std::cout << "PASS: " << test.name << std::endl;
        }

        std::cout << "PASS: phase11 upstream riscv-arch-tests (AXI-off)" << std::endl;
        return EXIT_SUCCESS;
    } catch (const std::exception& ex) {
        std::cerr << "FAIL: " << ex.what() << std::endl;
        return EXIT_FAILURE;
    }
}
