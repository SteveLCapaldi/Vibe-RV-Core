#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <stdexcept>

#include "Vtb_axi_adapter_basic.h"
#include "axi_mem_model.h"
#include "verilated.h"

namespace {

constexpr std::uint8_t kAxiBurstIncr = 1u;
constexpr std::uint8_t kAxiSizeWord = 2u;

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void drive_axi(Vtb_axi_adapter_basic* dut, AxiMemoryModel* mem) {
    dut->eval();

    AxiMemOutputs axi = mem->step(
        dut->axi_awvalid_o != 0, dut->axi_awaddr_o, static_cast<std::uint8_t>(dut->axi_awlen_o),
        static_cast<std::uint8_t>(dut->axi_awsize_o), static_cast<std::uint8_t>(dut->axi_awburst_o),
        dut->axi_wvalid_o != 0, dut->axi_wdata_o, static_cast<std::uint8_t>(dut->axi_wstrb_o),
        dut->axi_wlast_o != 0, dut->axi_bready_o != 0, dut->axi_arvalid_o != 0,
        dut->axi_araddr_o, static_cast<std::uint8_t>(dut->axi_arlen_o),
        static_cast<std::uint8_t>(dut->axi_arsize_o), static_cast<std::uint8_t>(dut->axi_arburst_o),
        dut->axi_rready_o != 0);

    dut->axi_awready_i = axi.awready ? 1 : 0;
    dut->axi_wready_i = axi.wready ? 1 : 0;
    dut->axi_bvalid_i = axi.bvalid ? 1 : 0;
    dut->axi_bresp_i = axi.bresp;
    dut->axi_arready_i = axi.arready ? 1 : 0;
    dut->axi_rvalid_i = axi.rvalid ? 1 : 0;
    dut->axi_rdata_i = axi.rdata;
    dut->axi_rresp_i = axi.rresp;
    dut->axi_rlast_i = axi.rlast ? 1 : 0;
    dut->eval();
}

void settle_bus(Vtb_axi_adapter_basic* dut, AxiMemoryModel* mem) {
    drive_axi(dut, mem);
}

void advance_clock(Vtb_axi_adapter_basic* dut) {
    dut->clk = 1;
    dut->eval();
    dut->clk = 0;
    dut->eval();
}

void tick(Vtb_axi_adapter_basic* dut, AxiMemoryModel* mem) {
    settle_bus(dut, mem);
    advance_clock(dut);
}

void wait_for_local_ready(Vtb_axi_adapter_basic* dut, AxiMemoryModel* mem,
                          unsigned max_cycles, const char* message) {
    for (unsigned cycle = 0; cycle < max_cycles; ++cycle) {
        settle_bus(dut, mem);
        if (dut->local_ready_o != 0) {
            return;
        }
        advance_clock(dut);
    }

    throw std::runtime_error(message);
}

void reset_dut(Vtb_axi_adapter_basic* dut, AxiMemoryModel* mem) {
    dut->clk = 0;
    dut->rst_n = 0;
    dut->local_req_i = 0;
    dut->local_wen_i = 0;
    dut->local_addr_i = 0u;
    dut->local_wdata_i = 0u;
    dut->local_wmask_i = 0u;
    dut->axi_awready_i = 0;
    dut->axi_wready_i = 0;
    dut->axi_bvalid_i = 0;
    dut->axi_bresp_i = 0u;
    dut->axi_arready_i = 0;
    dut->axi_rvalid_i = 0;
    dut->axi_rdata_i = 0u;
    dut->axi_rresp_i = 0u;
    dut->axi_rlast_i = 0;
    dut->eval();

    mem->reset();

    dut->clk = 1;
    dut->eval();
    dut->clk = 0;
    dut->rst_n = 1;
    dut->eval();
}

void run_read_case(Vtb_axi_adapter_basic* dut, AxiMemoryModel* mem) {
    mem->reset();
    mem->write_word(0x00000000u, 0x11223344u);
    mem->set_default_delay(1u);

    dut->local_req_i = 1;
    dut->local_wen_i = 0;
    dut->local_addr_i = 0x00000000u;
    dut->local_wdata_i = 0u;
    dut->local_wmask_i = 0u;

    tick(dut, mem);
    settle_bus(dut, mem);

    check((dut->axi_arvalid_o != 0), "AXI read should drive ARVALID");
    check((dut->axi_awvalid_o == 0), "AXI read should not drive AWVALID");
    check((dut->axi_wvalid_o == 0), "AXI read should not drive WVALID");
    check(dut->axi_araddr_o == 0x00000000u, "AXI read ARADDR mismatch");
    check(dut->axi_arlen_o == 0u, "AXI read ARLEN should be zero");
    check(dut->axi_arsize_o == kAxiSizeWord, "AXI read ARSIZE should be word");
    check(dut->axi_arburst_o == kAxiBurstIncr, "AXI read ARBURST should be INCR");
    advance_clock(dut);

    wait_for_local_ready(dut, mem, 4u, "AXI read should complete");
    check((dut->local_err_o == 0), "AXI read should not flag error");
    check(dut->local_rdata_o == 0x11223344u, "AXI read data mismatch");

    dut->local_req_i = 0;
    tick(dut, mem);
}

void run_write_case(Vtb_axi_adapter_basic* dut, AxiMemoryModel* mem) {
    mem->reset();
    mem->set_default_delay(1u);

    dut->local_req_i = 1;
    dut->local_wen_i = 1;
    dut->local_addr_i = 0x00000004u;
    dut->local_wdata_i = 0xAABBCCDDu;
    dut->local_wmask_i = 0xCu;

    tick(dut, mem);
    settle_bus(dut, mem);

    check((dut->axi_awvalid_o != 0), "AXI write should drive AWVALID");
    check((dut->axi_wvalid_o != 0), "AXI write should drive WVALID");
    check(dut->axi_awaddr_o == 0x00000004u, "AXI write AWADDR mismatch");
    check(dut->axi_awlen_o == 0u, "AXI write AWLEN should be zero");
    check(dut->axi_awsize_o == kAxiSizeWord, "AXI write AWSIZE should be word");
    check(dut->axi_awburst_o == kAxiBurstIncr, "AXI write AWBURST should be INCR");
    check(dut->axi_wdata_o == 0xAABBCCDDu, "AXI write WDATA mismatch");
    check(dut->axi_wstrb_o == 0xCu, "AXI write WSTRB mismatch");
    check((dut->axi_wlast_o != 0), "AXI write should assert WLAST");
    advance_clock(dut);

    wait_for_local_ready(dut, mem, 4u, "AXI write should complete");
    check((dut->local_err_o == 0), "AXI write should not flag error");
    check(mem->read_word(0x00000004u) == 0xAABB0000u, "AXI write memory update mismatch");

    dut->local_req_i = 0;
    tick(dut, mem);
}

void run_error_read_case(Vtb_axi_adapter_basic* dut, AxiMemoryModel* mem) {
    mem->reset();
    mem->set_default_delay(0u);
    mem->set_error(0x00000008u, true);

    dut->local_req_i = 1;
    dut->local_wen_i = 0;
    dut->local_addr_i = 0x00000008u;
    dut->local_wdata_i = 0u;
    dut->local_wmask_i = 0u;

    tick(dut, mem);
    settle_bus(dut, mem);
    advance_clock(dut);
    wait_for_local_ready(dut, mem, 4u, "AXI error read should complete");
    check((dut->local_err_o != 0), "AXI error read should flag error");

    dut->local_req_i = 0;
    tick(dut, mem);
}

void run_error_write_case(Vtb_axi_adapter_basic* dut, AxiMemoryModel* mem) {
    mem->reset();
    mem->set_default_delay(0u);
    mem->set_error(0x0000000Cu, true);

    dut->local_req_i = 1;
    dut->local_wen_i = 1;
    dut->local_addr_i = 0x0000000Cu;
    dut->local_wdata_i = 0xCAFEBABEu;
    dut->local_wmask_i = 0xFu;

    tick(dut, mem);
    settle_bus(dut, mem);
    advance_clock(dut);
    wait_for_local_ready(dut, mem, 4u, "AXI error write should complete");
    check((dut->local_err_o != 0), "AXI error write should flag error");

    dut->local_req_i = 0;
    tick(dut, mem);
}

}  // namespace

int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);

    try {
        Vtb_axi_adapter_basic dut;
        AxiMemoryModel mem(1024u);

        reset_dut(&dut, &mem);
        run_read_case(&dut, &mem);
        reset_dut(&dut, &mem);
        run_write_case(&dut, &mem);
        reset_dut(&dut, &mem);
        run_error_read_case(&dut, &mem);
        reset_dut(&dut, &mem);
        run_error_write_case(&dut, &mem);

        std::cout << "PASS: axi adapter basic test" << std::endl;
        return EXIT_SUCCESS;
    } catch (const std::exception& ex) {
        std::cerr << "FAIL: " << ex.what() << std::endl;
        return EXIT_FAILURE;
    }
}
