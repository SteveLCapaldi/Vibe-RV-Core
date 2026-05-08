#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "Vtb_phase12_axi_top.h"
#include "axi_mem_model.h"
#include "coremark_loader.h"
#include "verilated.h"

namespace {

std::string hex32(std::uint32_t value) {
    std::ostringstream oss;
    oss << "0x" << std::hex << std::uppercase << value;
    return oss.str();
}

AxiMemOutputs step_one(AxiMemoryModel* mem, bool awvalid, std::uint32_t awaddr,
                       std::uint8_t awlen, std::uint8_t awsize, std::uint8_t awburst,
                       bool wvalid, std::uint32_t wdata, std::uint8_t wstrb,
                       bool wlast, bool bready, bool arvalid, std::uint32_t araddr,
                       std::uint8_t arlen, std::uint8_t arsize, std::uint8_t arburst,
                       bool rready) {
    return mem->step(awvalid, awaddr, awlen, awsize, awburst, wvalid, wdata, wstrb,
                     wlast, bready, arvalid, araddr, arlen, arsize, arburst, rready);
}

void write_text_file(const std::string& path, const std::string& text) {
    std::ofstream output(path);
    if (!output.is_open()) {
        throw std::runtime_error("Failed to write file: " + path);
    }
    output << text;
}

void write_result_file(const std::string& path, const CoreMarkCase& test,
                       const CoreMarkResult& result) {
    std::ofstream output(path);
    if (!output.is_open()) {
        throw std::runtime_error("Failed to write result file: " + path);
    }

    output << "name=" << test.name << "\n";
    output << "run_kind=" << test.run_kind << "\n";
    output << "iterations=" << result.iterations << "\n";
    output << "status=" << result.status << "\n";
    output << "cycles=" << coremark_cycles(result) << "\n";
    output << "instret=" << coremark_instret(result) << "\n";
    output << std::fixed << std::setprecision(6);
    output << "cpi=" << coremark_cpi(result) << "\n";
    output << "coremark_per_mhz=" << coremark_per_mhz(result) << "\n";
}

void run_one_test(const CoreMarkCase& test) {
    Vtb_phase12_axi_top dut;
    AxiMemoryModel imem(524288u);
    AxiMemoryModel dmem(524288u);
    std::vector<std::string> recent_events;
    std::uint64_t host_time = 0u;

    load_coremark_binary(test, &imem, &dmem);
    imem.set_default_delay(1u);
    dmem.set_default_delay(1u);

    dut.clk = 0;
    dut.rst_n = 0;
    dut.ext_irq_i = 0;
    dut.timer_irq_i = 0;
    dut.soft_irq_i = 0;
    dut.time_i = 0ull;
    dut.imem_axi_awready_i = 0;
    dut.imem_axi_wready_i = 0;
    dut.imem_axi_bvalid_i = 0;
    dut.imem_axi_bresp_i = 0;
    dut.imem_axi_arready_i = 0;
    dut.imem_axi_rvalid_i = 0;
    dut.imem_axi_rdata_i = 0;
    dut.imem_axi_rresp_i = 0;
    dut.imem_axi_rlast_i = 0;
    dut.dmem_axi_awready_i = 0;
    dut.dmem_axi_wready_i = 0;
    dut.dmem_axi_bvalid_i = 0;
    dut.dmem_axi_bresp_i = 0;
    dut.dmem_axi_arready_i = 0;
    dut.dmem_axi_rvalid_i = 0;
    dut.dmem_axi_rdata_i = 0;
    dut.dmem_axi_rresp_i = 0;
    dut.dmem_axi_rlast_i = 0;
    dut.eval();

    dut.clk = 1;
    dut.eval();
    dut.clk = 0;
    dut.rst_n = 1;
    dut.eval();

    for (unsigned cycle = 0; cycle < test.max_cycles; ++cycle) {
        dut.ext_irq_i = 0;
        dut.timer_irq_i = 0;
        dut.soft_irq_i = 0;
        dut.time_i = host_time;
        dut.eval();

        AxiMemOutputs imem_out = step_one(&imem,
                                          dut.imem_axi_awvalid_o != 0, dut.imem_axi_awaddr_o,
                                          static_cast<std::uint8_t>(dut.imem_axi_awlen_o),
                                          static_cast<std::uint8_t>(dut.imem_axi_awsize_o),
                                          static_cast<std::uint8_t>(dut.imem_axi_awburst_o),
                                          dut.imem_axi_wvalid_o != 0, dut.imem_axi_wdata_o,
                                          static_cast<std::uint8_t>(dut.imem_axi_wstrb_o),
                                          dut.imem_axi_wlast_o != 0, dut.imem_axi_bready_o != 0,
                                          dut.imem_axi_arvalid_o != 0, dut.imem_axi_araddr_o,
                                          static_cast<std::uint8_t>(dut.imem_axi_arlen_o),
                                          static_cast<std::uint8_t>(dut.imem_axi_arsize_o),
                                          static_cast<std::uint8_t>(dut.imem_axi_arburst_o),
                                          dut.imem_axi_rready_o != 0);

        dut.imem_axi_awready_i = imem_out.awready ? 1 : 0;
        dut.imem_axi_wready_i = imem_out.wready ? 1 : 0;
        dut.imem_axi_bvalid_i = imem_out.bvalid ? 1 : 0;
        dut.imem_axi_bresp_i = imem_out.bresp;
        dut.imem_axi_arready_i = imem_out.arready ? 1 : 0;
        dut.imem_axi_rvalid_i = imem_out.rvalid ? 1 : 0;
        dut.imem_axi_rdata_i = imem_out.rdata;
        dut.imem_axi_rresp_i = imem_out.rresp;
        dut.imem_axi_rlast_i = imem_out.rlast ? 1 : 0;

        AxiMemOutputs dmem_out = step_one(&dmem,
                                          dut.dmem_axi_awvalid_o != 0, dut.dmem_axi_awaddr_o,
                                          static_cast<std::uint8_t>(dut.dmem_axi_awlen_o),
                                          static_cast<std::uint8_t>(dut.dmem_axi_awsize_o),
                                          static_cast<std::uint8_t>(dut.dmem_axi_awburst_o),
                                          dut.dmem_axi_wvalid_o != 0, dut.dmem_axi_wdata_o,
                                          static_cast<std::uint8_t>(dut.dmem_axi_wstrb_o),
                                          dut.dmem_axi_wlast_o != 0, dut.dmem_axi_bready_o != 0,
                                          dut.dmem_axi_arvalid_o != 0, dut.dmem_axi_araddr_o,
                                          static_cast<std::uint8_t>(dut.dmem_axi_arlen_o),
                                          static_cast<std::uint8_t>(dut.dmem_axi_arsize_o),
                                          static_cast<std::uint8_t>(dut.dmem_axi_arburst_o),
                                          dut.dmem_axi_rready_o != 0);

        dut.dmem_axi_awready_i = dmem_out.awready ? 1 : 0;
        dut.dmem_axi_wready_i = dmem_out.wready ? 1 : 0;
        dut.dmem_axi_bvalid_i = dmem_out.bvalid ? 1 : 0;
        dut.dmem_axi_bresp_i = dmem_out.bresp;
        dut.dmem_axi_arready_i = dmem_out.arready ? 1 : 0;
        dut.dmem_axi_rvalid_i = dmem_out.rvalid ? 1 : 0;
        dut.dmem_axi_rdata_i = dmem_out.rdata;
        dut.dmem_axi_rresp_i = dmem_out.rresp;
        dut.dmem_axi_rlast_i = dmem_out.rlast ? 1 : 0;
        dut.eval();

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
        if (recent_events.size() > 32u) {
            recent_events.erase(recent_events.begin());
        }

        if (dmem.read_word(test.tohost_addr) != 0u) {
            CoreMarkResult result = read_coremark_result(dmem, test.report_addr);
            std::string log_text =
                read_coremark_log(dmem, test.log_buffer_addr, result.log_length);

            write_text_file(test.log_axi_path, log_text);
            write_result_file(test.result_axi_path, test, result);

            if (result.status != 1u) {
                std::ostringstream oss;
                oss << test.name << ": FAIL status=" << result.status
                    << " cycles=" << coremark_cycles(result)
                    << " instret=" << coremark_instret(result);
                if (!recent_events.empty()) {
                    oss << " recent=";
                    for (std::size_t idx = 0u; idx < recent_events.size(); ++idx) {
                        if (idx != 0u) {
                            oss << ",";
                        }
                        oss << recent_events[idx];
                    }
                }
                if (!log_text.empty()) {
                    oss << " log_tail=\"" << log_text.substr(log_text.size() > 160u ? log_text.size() - 160u : 0u) << "\"";
                }
                throw std::runtime_error(oss.str());
            }

            std::cout << "PASS: " << test.name
                      << " cycles=" << coremark_cycles(result)
                      << " instret=" << coremark_instret(result)
                      << " cpi=" << std::fixed << std::setprecision(4) << coremark_cpi(result)
                      << " coremark/MHz=" << std::fixed << std::setprecision(6)
                      << coremark_per_mhz(result) << std::endl;
            return;
        }

        dut.clk = 1;
        dut.time_i = host_time;
        dut.eval();
        host_time = host_time + 1u;
        dut.clk = 0;
        dut.time_i = host_time;
        dut.eval();
    }

    std::ostringstream oss;
    oss << test.name << ": timed out"
        << " dmem_arvalid=" << (dut.dmem_axi_arvalid_o != 0)
        << " dmem_awvalid=" << (dut.dmem_axi_awvalid_o != 0)
        << " dmem_wvalid=" << (dut.dmem_axi_wvalid_o != 0)
        << " commit_valid=" << (dut.commit_valid_o != 0)
        << " trap_taken=" << (dut.trap_taken_o != 0)
        << " trap_mcause=" << hex32(dut.trap_mcause_o);
    if (!recent_events.empty()) {
        oss << " recent=";
        for (std::size_t idx = 0u; idx < recent_events.size(); ++idx) {
            if (idx != 0u) {
                oss << ",";
            }
            oss << recent_events[idx];
        }
    }
    throw std::runtime_error(oss.str());
}

}  // namespace

int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);

    try {
        std::vector<CoreMarkCase> tests =
            load_coremark_manifest("tests/coremark/build/manifest_axi.tsv");

        for (const auto& test : tests) {
            run_one_test(test);
        }

        std::cout << "PASS: phase12 coremark (AXI-on)" << std::endl;
        return EXIT_SUCCESS;
    } catch (const std::exception& ex) {
        std::cerr << "FAIL: " << ex.what() << std::endl;
        return EXIT_FAILURE;
    }
}
