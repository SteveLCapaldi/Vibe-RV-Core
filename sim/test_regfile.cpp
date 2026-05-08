#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <stdexcept>

#include "Vtb_regfile.h"
#include "verilated.h"

static void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

static void tick(Vtb_regfile* dut) {
    dut->clk = 0;
    dut->eval();

    dut->clk = 1;
    dut->eval();

    dut->clk = 0;
    dut->eval();
}

int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);

    try {
        Vtb_regfile dut;

        dut.clk = 0;
        dut.rst_n = 0;
        dut.rs1_idx_i = 0;
        dut.rs2_idx_i = 0;
        dut.rd_we_i = 0;
        dut.rd_idx_i = 0;
        dut.rd_data_i = 0;
        dut.eval();

        tick(&dut);

        dut.rst_n = 1;
        dut.eval();

        // x0 must read as zero immediately after reset.
        dut.rs1_idx_i = 0;
        dut.rs2_idx_i = 0;
        dut.eval();
        check(dut.rs1_data_o == 0u, "x0 read port rs1 is not zero after reset");
        check(dut.rs2_data_o == 0u, "x0 read port rs2 is not zero after reset");

        // Ordinary register write/read.
        dut.rd_we_i = 1;
        dut.rd_idx_i = 5;
        dut.rd_data_i = 0x12345678u;
        tick(&dut);
        dut.rd_we_i = 0;
        dut.rs1_idx_i = 5;
        dut.eval();
        check(dut.rs1_data_o == 0x12345678u, "x5 write/read mismatch");

        // Writing x0 must be ignored.
        dut.rd_we_i = 1;
        dut.rd_idx_i = 0;
        dut.rd_data_i = 0xDEADBEEFu;
        tick(&dut);
        dut.rd_we_i = 0;
        dut.rs1_idx_i = 0;
        dut.eval();
        check(dut.rs1_data_o == 0u, "x0 changed after write attempt");

        // Second read port should observe an independently written register.
        dut.rd_we_i = 1;
        dut.rd_idx_i = 6;
        dut.rd_data_i = 0xCAFEBABEu;
        tick(&dut);
        dut.rd_we_i = 0;
        dut.rs2_idx_i = 6;
        dut.eval();
        check(dut.rs2_data_o == 0xCAFEBABEu, "x6 read through rs2 mismatch");

        std::cout << "PASS: regfile directed test" << std::endl;
        return EXIT_SUCCESS;
    } catch (const std::exception& ex) {
        std::cerr << "FAIL: " << ex.what() << std::endl;
        return EXIT_FAILURE;
    }
}
