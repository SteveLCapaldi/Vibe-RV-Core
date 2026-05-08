#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "Vtb_phase11_axi_top.h"
#include "axi_mem_model.h"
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

void settle_dut(Vtb_phase11_axi_top* dut, AxiMemoryModel* imem, AxiMemoryModel* dmem) {
    dut->ext_irq_i = 0;
    dut->timer_irq_i = 0;
    dut->soft_irq_i = 0;
    dut->time_i = 0ull;
    dut->eval();

    AxiMemOutputs imem_out = imem->step(
        dut->imem_axi_awvalid_o != 0, dut->imem_axi_awaddr_o, static_cast<std::uint8_t>(dut->imem_axi_awlen_o),
        static_cast<std::uint8_t>(dut->imem_axi_awsize_o), static_cast<std::uint8_t>(dut->imem_axi_awburst_o),
        dut->imem_axi_wvalid_o != 0, dut->imem_axi_wdata_o, static_cast<std::uint8_t>(dut->imem_axi_wstrb_o),
        dut->imem_axi_wlast_o != 0, dut->imem_axi_bready_o != 0, dut->imem_axi_arvalid_o != 0,
        dut->imem_axi_araddr_o, static_cast<std::uint8_t>(dut->imem_axi_arlen_o),
        static_cast<std::uint8_t>(dut->imem_axi_arsize_o), static_cast<std::uint8_t>(dut->imem_axi_arburst_o),
        dut->imem_axi_rready_o != 0);

    AxiMemOutputs dmem_out = dmem->step(
        dut->dmem_axi_awvalid_o != 0, dut->dmem_axi_awaddr_o, static_cast<std::uint8_t>(dut->dmem_axi_awlen_o),
        static_cast<std::uint8_t>(dut->dmem_axi_awsize_o), static_cast<std::uint8_t>(dut->dmem_axi_awburst_o),
        dut->dmem_axi_wvalid_o != 0, dut->dmem_axi_wdata_o, static_cast<std::uint8_t>(dut->dmem_axi_wstrb_o),
        dut->dmem_axi_wlast_o != 0, dut->dmem_axi_bready_o != 0, dut->dmem_axi_arvalid_o != 0,
        dut->dmem_axi_araddr_o, static_cast<std::uint8_t>(dut->dmem_axi_arlen_o),
        static_cast<std::uint8_t>(dut->dmem_axi_arsize_o), static_cast<std::uint8_t>(dut->dmem_axi_arburst_o),
        dut->dmem_axi_rready_o != 0);

    dut->imem_axi_awready_i = imem_out.awready ? 1 : 0;
    dut->imem_axi_wready_i = imem_out.wready ? 1 : 0;
    dut->imem_axi_bvalid_i = imem_out.bvalid ? 1 : 0;
    dut->imem_axi_bresp_i = imem_out.bresp;
    dut->imem_axi_arready_i = imem_out.arready ? 1 : 0;
    dut->imem_axi_rvalid_i = imem_out.rvalid ? 1 : 0;
    dut->imem_axi_rdata_i = imem_out.rdata;
    dut->imem_axi_rresp_i = imem_out.rresp;
    dut->imem_axi_rlast_i = imem_out.rlast ? 1 : 0;

    dut->dmem_axi_awready_i = dmem_out.awready ? 1 : 0;
    dut->dmem_axi_wready_i = dmem_out.wready ? 1 : 0;
    dut->dmem_axi_bvalid_i = dmem_out.bvalid ? 1 : 0;
    dut->dmem_axi_bresp_i = dmem_out.bresp;
    dut->dmem_axi_arready_i = dmem_out.arready ? 1 : 0;
    dut->dmem_axi_rvalid_i = dmem_out.rvalid ? 1 : 0;
    dut->dmem_axi_rdata_i = dmem_out.rdata;
    dut->dmem_axi_rresp_i = dmem_out.rresp;
    dut->dmem_axi_rlast_i = dmem_out.rlast ? 1 : 0;
    dut->eval();
}

void reset_dut(Vtb_phase11_axi_top* dut, AxiMemoryModel* imem, AxiMemoryModel* dmem) {
    dut->clk = 0;
    dut->rst_n = 0;
    dut->ext_irq_i = 0;
    dut->timer_irq_i = 0;
    dut->soft_irq_i = 0;
    dut->time_i = 0ull;
    dut->imem_axi_awready_i = 0;
    dut->imem_axi_wready_i = 0;
    dut->imem_axi_bvalid_i = 0;
    dut->imem_axi_bresp_i = 0u;
    dut->imem_axi_arready_i = 0;
    dut->imem_axi_rvalid_i = 0;
    dut->imem_axi_rdata_i = 0u;
    dut->imem_axi_rresp_i = 0u;
    dut->imem_axi_rlast_i = 0;
    dut->dmem_axi_awready_i = 0;
    dut->dmem_axi_wready_i = 0;
    dut->dmem_axi_bvalid_i = 0;
    dut->dmem_axi_bresp_i = 0u;
    dut->dmem_axi_arready_i = 0;
    dut->dmem_axi_rvalid_i = 0;
    dut->dmem_axi_rdata_i = 0u;
    dut->dmem_axi_rresp_i = 0u;
    dut->dmem_axi_rlast_i = 0;
    dut->eval();

    imem->reset();
    dmem->reset();

    dut->clk = 1;
    dut->eval();
    dut->clk = 0;
    dut->rst_n = 1;
    dut->eval();
}

RunResult run_dut_axi(const ArchTestCase& test) {
    Vtb_phase11_axi_top dut;
    AxiMemoryModel imem(262144u);
    AxiMemoryModel dmem(262144u);
    load_arch_binary(test, &imem, &dmem);
    imem.set_default_delay(1u);
    dmem.set_default_delay(1u);
    reset_dut(&dut, &imem, &dmem);

    std::uint32_t last_tohost = dmem.read_word(test.tohost_addr);

    for (unsigned cycle = 0; cycle < (test.max_cycles * 2u); ++cycle) {
        settle_dut(&dut, &imem, &dmem);

        std::uint32_t tohost = dmem.read_word(test.tohost_addr);
        if ((tohost != 0u) && (tohost != last_tohost)) {
            write_arch_signature_hex(dmem, test.signature_begin, test.signature_end,
                                     test.signature_dut_axi_path);

            std::ostringstream oss;
            oss << "commit_pc=" << hex32(dut.commit_pc_o)
                << " trap=" << (dut.trap_taken_o != 0)
                << " trap_mcause=" << hex32(dut.trap_mcause_o)
                << " tohost=" << hex32(tohost);
            return {tohost == 1u, tohost, oss.str()};
        }
        last_tohost = tohost;

        dut.clk = 1;
        dut.eval();
        dut.clk = 0;
        dut.eval();
    }

    std::ostringstream oss;
    oss << test.name << ": AXI DUT timed out"
        << " commit_pc=" << hex32(dut.commit_pc_o)
        << " trap_mcause=" << hex32(dut.trap_mcause_o);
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
                                     test.signature_ref_axi_path);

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
            load_arch_manifest("tests/riscv-arch-test/build/manifest_axi.tsv");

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
            RunResult dut = run_dut_axi(test);
            if (!dut.pass) {
                std::ostringstream oss;
                oss << test.name << ": AXI DUT FAIL code=" << hex32(dut.code)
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
            if (!compare_signature_files(test.signature_dut_axi_path,
                                         test.signature_ref_axi_path,
                                         &sig_summary)) {
                std::ostringstream oss;
                oss << test.name << ": AXI signature mismatch " << sig_summary
                    << " dut=" << test.signature_dut_axi_path
                    << " ref=" << test.signature_ref_axi_path;
                throw std::runtime_error(oss.str());
            }

            std::cout << "PASS: " << test.name << " (AXI-on)" << std::endl;
        }

        std::cout << "PASS: phase11 upstream riscv-arch-tests (AXI-on subset)" << std::endl;
        return EXIT_SUCCESS;
    } catch (const std::exception& ex) {
        std::cerr << "FAIL: " << ex.what() << std::endl;
        return EXIT_FAILURE;
    }
}
