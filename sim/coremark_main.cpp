#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "Vcore_top.h"
#include "coremark_loader.h"
#include "mem_model.h"
#include "verilated.h"

namespace {

std::string hex32(std::uint32_t value) {
    std::ostringstream oss;
    oss << "0x" << std::hex << std::uppercase << value;
    return oss.str();
}

void settle_dut(Vcore_top* dut, SplitMemoryModel* mem, MemResponse* dmem_resp,
                std::uint64_t host_time) {
    dut->ext_irq_i = 0;
    dut->timer_irq_i = 0;
    dut->soft_irq_i = 0;
    dut->time_i = host_time;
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
    Vcore_top dut;
    SplitMemoryModel mem(524288u, 524288u);
    std::vector<std::string> recent_events;
    std::uint64_t host_time = 0u;
    std::uint32_t last_tohost = 0u;
    std::uint64_t commit_count = 0u;
    std::uint64_t trap_count = 0u;
    std::uint32_t last_trap_mcause = 0u;

    load_coremark_binary(test, &mem);
    reset_dut(&dut, &mem);

    for (unsigned cycle = 0; cycle < test.max_cycles; ++cycle) {
        MemResponse dmem_resp{};
        settle_dut(&dut, &mem, &dmem_resp, host_time);

        if (dut.commit_valid_o != 0) {
            commit_count = commit_count + 1u;
            std::ostringstream oss;
            oss << "C@" << hex32(dut.commit_pc_o) << ":" << hex32(dut.commit_instr_o);
            recent_events.push_back(oss.str());
        }
        if (dut.trap_taken_o != 0) {
            trap_count = trap_count + 1u;
            last_trap_mcause = dut.trap_mcause_o;
            std::ostringstream oss;
            oss << "T@" << hex32(dut.trap_mcause_o);
            recent_events.push_back(oss.str());
        }
        if (recent_events.size() > 32u) {
            recent_events.erase(recent_events.begin());
        }

        std::uint32_t tohost = mem.read_dmem_word(test.tohost_addr);
        if (((dmem_resp.write_committed && (dmem_resp.write_addr == test.tohost_addr)) != 0)
            || ((tohost != 0u) && (tohost != last_tohost))) {
            CoreMarkResult result = read_coremark_result(mem, test.report_addr);
            std::string log_text =
                read_coremark_log(mem, test.log_buffer_addr, result.log_length);

            write_text_file(test.log_local_path, log_text);
            write_result_file(test.result_local_path, test, result);

            if (result.status != 1u) {
                std::ostringstream oss;
                oss << test.name << ": FAIL status=" << result.status
                    << " tohost=" << tohost
                    << " cycles=" << coremark_cycles(result)
                    << " instret=" << coremark_instret(result)
                    << " pc=" << hex32(dut.core_top__DOT__u_ifu__DOT__pc_r);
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
        last_tohost = tohost;

        dut.clk = 1;
        dut.time_i = host_time;
        dut.eval();
        host_time = host_time + 1u;
        dut.clk = 0;
        dut.time_i = host_time;
        dut.eval();
    }

    std::ostringstream oss;
    CoreMarkResult partial_result = read_coremark_result(mem, test.report_addr);
    std::string partial_log =
        read_coremark_log(mem, test.log_buffer_addr, partial_result.log_length);
    oss << test.name << ": timed out pc=" << hex32(dut.core_top__DOT__u_ifu__DOT__pc_r)
        << " dmem_req=" << (dut.dmem_req_o != 0)
        << " dmem_wen=" << (dut.dmem_wen_o != 0)
        << " dmem_addr=" << hex32(dut.dmem_addr_o)
        << " dmem_wmask=" << hex32(dut.dmem_wmask_o)
        << " a2=" << hex32(dut.core_top__DOT__u_regfile__DOT__gpr_q[12])
        << " a3=" << hex32(dut.core_top__DOT__u_regfile__DOT__gpr_q[13])
        << " a4=" << hex32(dut.core_top__DOT__u_regfile__DOT__gpr_q[14])
        << " a5=" << hex32(dut.core_top__DOT__u_regfile__DOT__gpr_q[15])
        << " tohost=" << hex32(mem.read_dmem_word(test.tohost_addr))
        << " commit_count=" << commit_count
        << " trap_count=" << trap_count
        << " last_trap_mcause=" << hex32(last_trap_mcause)
        << " commit_valid=" << (dut.commit_valid_o != 0)
        << " trap_taken=" << (dut.trap_taken_o != 0)
        << " trap_mcause=" << hex32(dut.trap_mcause_o)
        << " partial_status=" << partial_result.status
        << " partial_cycles=" << coremark_cycles(partial_result)
        << " partial_instret=" << coremark_instret(partial_result)
        << " partial_log_length=" << partial_result.log_length;
    if (!recent_events.empty()) {
        oss << " recent=";
        for (std::size_t idx = 0u; idx < recent_events.size(); ++idx) {
            if (idx != 0u) {
                oss << ",";
            }
            oss << recent_events[idx];
        }
    }
    if (!partial_log.empty()) {
        std::size_t start = 0u;
        if (partial_log.size() > 160u) {
            start = partial_log.size() - 160u;
        }
        oss << " log_tail=\"" << partial_log.substr(start) << "\"";
    }
    throw std::runtime_error(oss.str());
}

}  // namespace

int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);

    try {
        std::vector<CoreMarkCase> tests =
            load_coremark_manifest("tests/coremark/build/manifest_local.tsv");

        for (const auto& test : tests) {
            run_one_test(test);
        }

        std::cout << "PASS: phase12 coremark (AXI-off)" << std::endl;
        return EXIT_SUCCESS;
    } catch (const std::exception& ex) {
        std::cerr << "FAIL: " << ex.what() << std::endl;
        return EXIT_FAILURE;
    }
}
