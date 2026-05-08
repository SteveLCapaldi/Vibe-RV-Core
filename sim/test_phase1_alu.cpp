#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <stdexcept>

#include "Vtb_phase1_top.h"
#include "verilated.h"

namespace {

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void tick(Vtb_phase1_top* dut) {
    dut->clk = 0;
    dut->eval();

    dut->clk = 1;
    dut->eval();

    dut->clk = 0;
    dut->eval();
}

void reset_dut(Vtb_phase1_top* dut) {
    dut->clk = 0;
    dut->rst_n = 0;
    dut->pc_i = 0;
    dut->instr_i = 0;
    dut->eval();

    tick(dut);

    dut->rst_n = 1;
    dut->eval();
}

void drive_instr(Vtb_phase1_top* dut, std::uint32_t pc, std::uint32_t instr) {
    dut->pc_i = pc;
    dut->instr_i = instr;
    dut->eval();
}

void commit_instr(Vtb_phase1_top* dut) {
    tick(dut);
}

std::uint32_t encode_u_type(std::uint32_t imm20, std::uint32_t rd, std::uint32_t opcode) {
    return ((imm20 & 0xFFFFFu) << 12) | ((rd & 0x1Fu) << 7) | (opcode & 0x7Fu);
}

std::uint32_t encode_i_type(std::int32_t imm12, std::uint32_t rs1, std::uint32_t funct3,
                            std::uint32_t rd, std::uint32_t opcode) {
    std::uint32_t imm_u = static_cast<std::uint32_t>(imm12) & 0xFFFu;
    return (imm_u << 20) |
           ((rs1 & 0x1Fu) << 15) |
           ((funct3 & 0x7u) << 12) |
           ((rd & 0x1Fu) << 7) |
           (opcode & 0x7Fu);
}

std::uint32_t encode_r_type(std::uint32_t funct7, std::uint32_t rs2, std::uint32_t rs1,
                            std::uint32_t funct3, std::uint32_t rd, std::uint32_t opcode) {
    return ((funct7 & 0x7Fu) << 25) |
           ((rs2 & 0x1Fu) << 20) |
           ((rs1 & 0x1Fu) << 15) |
           ((funct3 & 0x7u) << 12) |
           ((rd & 0x1Fu) << 7) |
           (opcode & 0x7Fu);
}

}  // namespace

int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);

    try {
        Vtb_phase1_top dut;
        reset_dut(&dut);

        // LUI x1, 0x12345 -> 0x12345000
        drive_instr(&dut, 0x00000000u, encode_u_type(0x12345u, 1u, 0x37u));
        check(dut.valid_o == 1, "LUI should decode as valid");
        check(dut.illegal_instr_o == 0, "LUI should not be illegal");
        check(dut.commit_rd_we_o == 1, "LUI should write rd");
        check(dut.commit_rd_idx_o == 1, "LUI rd index mismatch");
        check(dut.commit_rd_data_o == 0x12345000u, "LUI result mismatch");
        commit_instr(&dut);

        // AUIPC x2, 0x00012 at PC 0x1000 -> 0x13000
        drive_instr(&dut, 0x00001000u, encode_u_type(0x00012u, 2u, 0x17u));
        check(dut.commit_rd_data_o == 0x00013000u, "AUIPC result mismatch");
        commit_instr(&dut);

        // ADDI x3, x1, -1
        drive_instr(&dut, 0x00000000u, encode_i_type(-1, 1u, 0x0u, 3u, 0x13u));
        check(dut.imm_o == 0xFFFFFFFFu, "ADDI immediate sign-extension mismatch");
        check(dut.commit_rd_data_o == 0x12344FFFu, "ADDI result mismatch");
        commit_instr(&dut);

        // Attempted write to x0 must be suppressed.
        drive_instr(&dut, 0x00000000u, encode_i_type(7, 1u, 0x0u, 0u, 0x13u));
        check(dut.commit_rd_we_o == 0, "Write-back to x0 must be suppressed");
        commit_instr(&dut);

        // x0 must still read back as zero.
        drive_instr(&dut, 0x00000000u, encode_i_type(9, 0u, 0x0u, 4u, 0x13u));
        check(dut.rs1_data_o == 0x00000000u, "x0 source operand is not zero");
        check(dut.commit_rd_data_o == 0x00000009u, "ADDI from x0 mismatch");
        commit_instr(&dut);

        // ADD x5, x1, x2
        drive_instr(&dut, 0x00000000u, encode_r_type(0x00u, 2u, 1u, 0x0u, 5u, 0x33u));
        check(dut.commit_rd_data_o == 0x12358000u, "ADD result mismatch");
        commit_instr(&dut);

        // SUB x6, x2, x1
        drive_instr(&dut, 0x00000000u, encode_r_type(0x20u, 1u, 2u, 0x0u, 6u, 0x33u));
        check(dut.commit_rd_data_o == 0xEDCCE000u, "SUB result mismatch");
        commit_instr(&dut);

        // AND x7, x1, x2
        drive_instr(&dut, 0x00000000u, encode_r_type(0x00u, 2u, 1u, 0x7u, 7u, 0x33u));
        check(dut.commit_rd_data_o == 0x00001000u, "AND result mismatch");
        commit_instr(&dut);

        // OR x8, x1, x2
        drive_instr(&dut, 0x00000000u, encode_r_type(0x00u, 2u, 1u, 0x6u, 8u, 0x33u));
        check(dut.commit_rd_data_o == 0x12357000u, "OR result mismatch");
        commit_instr(&dut);

        // XOR x9, x1, x2
        drive_instr(&dut, 0x00000000u, encode_r_type(0x00u, 2u, 1u, 0x4u, 9u, 0x33u));
        check(dut.commit_rd_data_o == 0x12356000u, "XOR result mismatch");
        commit_instr(&dut);

        // Prepare operands for signed/unsigned comparison.
        drive_instr(&dut, 0x00000000u, encode_u_type(0xFFFFFu, 11u, 0x37u));
        commit_instr(&dut);

        drive_instr(&dut, 0x00000000u, encode_u_type(0x00001u, 12u, 0x37u));
        commit_instr(&dut);

        // SLT x13, x11, x12 -> signed negative < positive
        drive_instr(&dut, 0x00000000u, encode_r_type(0x00u, 12u, 11u, 0x2u, 13u, 0x33u));
        check(dut.cmp_lt_o == 1, "Signed compare should report x11 < x12");
        check(dut.cmp_ltu_o == 0, "Unsigned compare should report x11 !< x12");
        check(dut.cmp_eq_o == 0, "Equality compare should be false");
        check(dut.commit_rd_data_o == 1u, "SLT result mismatch");
        commit_instr(&dut);

        // SLTU x14, x11, x12 -> unsigned false
        drive_instr(&dut, 0x00000000u, encode_r_type(0x00u, 12u, 11u, 0x3u, 14u, 0x33u));
        check(dut.commit_rd_data_o == 0u, "SLTU result mismatch");
        commit_instr(&dut);

        // Shift setup: x15 = 1, x16 = 4
        drive_instr(&dut, 0x00000000u, encode_i_type(1, 0u, 0x0u, 15u, 0x13u));
        commit_instr(&dut);

        drive_instr(&dut, 0x00000000u, encode_i_type(4, 0u, 0x0u, 16u, 0x13u));
        commit_instr(&dut);

        // SLL x17, x15, x16 -> 16
        drive_instr(&dut, 0x00000000u, encode_r_type(0x00u, 16u, 15u, 0x1u, 17u, 0x33u));
        check(dut.commit_rd_data_o == 0x00000010u, "SLL result mismatch");
        commit_instr(&dut);

        // Prepare arithmetic right-shift source x18 = 0x80000000.
        drive_instr(&dut, 0x00000000u, encode_u_type(0x80000u, 18u, 0x37u));
        commit_instr(&dut);

        // SRL x19, x18, x16 -> 0x08000000
        drive_instr(&dut, 0x00000000u, encode_r_type(0x00u, 16u, 18u, 0x5u, 19u, 0x33u));
        check(dut.commit_rd_data_o == 0x08000000u, "SRL result mismatch");
        commit_instr(&dut);

        // SRA x20, x18, x16 -> 0xF8000000
        drive_instr(&dut, 0x00000000u, encode_r_type(0x20u, 16u, 18u, 0x5u, 20u, 0x33u));
        check(dut.commit_rd_data_o == 0xF8000000u, "SRA result mismatch");
        commit_instr(&dut);

        // Unsupported instruction example: LW x1, 0(x0)
        drive_instr(&dut, 0x00000000u, 0x00002083u);
        check(dut.valid_o == 0, "Unsupported instruction must not be valid");
        check(dut.illegal_instr_o == 1, "Unsupported instruction must be illegal");
        check(dut.commit_rd_we_o == 0, "Illegal instruction must not write back");

        std::cout << "PASS: phase1 ALU/decode directed test" << std::endl;
        return EXIT_SUCCESS;
    } catch (const std::exception& ex) {
        std::cerr << "FAIL: " << ex.what() << std::endl;
        return EXIT_FAILURE;
    }
}
