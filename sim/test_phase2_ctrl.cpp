#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <stdexcept>

#include "Vtb_phase2_top.h"
#include "verilated.h"

namespace {

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void tick(Vtb_phase2_top* dut) {
    dut->clk = 0;
    dut->eval();

    dut->clk = 1;
    dut->eval();

    dut->clk = 0;
    dut->eval();
}

void reset_dut(Vtb_phase2_top* dut) {
    dut->clk = 0;
    dut->rst_n = 0;
    dut->instr_i = 0;
    dut->eval();
    tick(dut);
    dut->rst_n = 1;
    dut->eval();
}

void drive_instr(Vtb_phase2_top* dut, std::uint32_t instr) {
    dut->instr_i = instr;
    dut->eval();
}

void execute_instr(Vtb_phase2_top* dut, std::uint32_t instr) {
    drive_instr(dut, instr);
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

std::uint32_t encode_b_type(std::int32_t imm13, std::uint32_t rs2, std::uint32_t rs1,
                            std::uint32_t funct3, std::uint32_t opcode) {
    std::uint32_t imm_u = static_cast<std::uint32_t>(imm13) & 0x1FFFu;
    return (((imm_u >> 12) & 0x1u) << 31) |
           (((imm_u >> 5) & 0x3Fu) << 25) |
           ((rs2 & 0x1Fu) << 20) |
           ((rs1 & 0x1Fu) << 15) |
           ((funct3 & 0x7u) << 12) |
           (((imm_u >> 1) & 0xFu) << 8) |
           (((imm_u >> 11) & 0x1u) << 7) |
           (opcode & 0x7Fu);
}

std::uint32_t encode_j_type(std::int32_t imm21, std::uint32_t rd, std::uint32_t opcode) {
    std::uint32_t imm_u = static_cast<std::uint32_t>(imm21) & 0x1FFFFFu;
    return (((imm_u >> 20) & 0x1u) << 31) |
           (((imm_u >> 1) & 0x3FFu) << 21) |
           (((imm_u >> 11) & 0x1u) << 20) |
           (((imm_u >> 12) & 0xFFu) << 12) |
           ((rd & 0x1Fu) << 7) |
           (opcode & 0x7Fu);
}

void step_and_check_pc(Vtb_phase2_top* dut, std::uint32_t instr,
                       std::uint32_t expected_pc_before,
                       std::uint32_t expected_pc_after) {
    drive_instr(dut, instr);
    check(dut->pc_o == expected_pc_before, "Unexpected PC before instruction");
    tick(dut);
    check(dut->pc_o == expected_pc_after, "Unexpected PC after instruction");
}

}  // namespace

int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);

    try {
        Vtb_phase2_top dut;
        reset_dut(&dut);

        check(dut.pc_o == 0x00000000u, "PC should reset to RESET_PC");

        // Sequential PC progression with a not-taken branch.
        execute_instr(&dut, encode_i_type(1, 0u, 0x0u, 1u, 0x13u));  // x1 = 1
        check(dut.pc_o == 0x00000004u, "PC should advance by 4 after first instruction");

        execute_instr(&dut, encode_b_type(8, 0u, 1u, 0x0u, 0x63u));  // BEQ x1,x0, +8 not taken
        check(dut.ctrl_flow_taken_o == 0, "Not-taken BEQ should not redirect");
        check(dut.instr_addr_misaligned_o == 0, "Not-taken branch must not flag misaligned");
        check(dut.pc_o == 0x00000008u, "PC should advance sequentially for not-taken branch");

        // JAL should redirect and write PC+4.
        drive_instr(&dut, encode_j_type(8, 5u, 0x6Fu));              // JAL x5, +8
        check(dut.pc_o == 0x00000008u, "JAL should execute at the current PC");
        check(dut.ctrl_flow_taken_o == 1, "JAL must redirect");
        check(dut.ctrl_flow_target_o == 0x00000010u, "JAL target mismatch");
        check(dut.commit_rd_we_o == 1, "JAL should write link register");
        check(dut.commit_rd_idx_o == 5u, "JAL rd mismatch");
        check(dut.commit_rd_data_o == 0x0000000Cu, "JAL link address mismatch");
        tick(&dut);
        check(dut.pc_o == 0x00000010u, "PC should jump to JAL target");

        // JALR should apply bit[0]=0 and write PC+4.
        execute_instr(&dut, encode_i_type(0x101, 0u, 0x0u, 2u, 0x13u));  // x2 = 0x101
        check(dut.pc_o == 0x00000014u, "PC after ADDI setup is incorrect");

        drive_instr(&dut, encode_i_type(3, 2u, 0x0u, 6u, 0x67u));       // JALR x6, x2, 3 => 0x104
        check(dut.ctrl_flow_taken_o == 1, "JALR must redirect");
        check(dut.ctrl_flow_target_o == 0x00000104u, "JALR target mismatch");
        check(dut.commit_rd_we_o == 1, "JALR should write link register");
        check(dut.commit_rd_idx_o == 6u, "JALR rd mismatch");
        check(dut.commit_rd_data_o == 0x00000018u, "JALR link address mismatch");
        tick(&dut);
        check(dut.pc_o == 0x00000104u, "PC should jump to JALR target");

        // Prepare registers for branch tests:
        execute_instr(&dut, encode_i_type(5, 0u, 0x0u, 10u, 0x13u));    // x10 = 5
        execute_instr(&dut, encode_i_type(5, 0u, 0x0u, 11u, 0x13u));    // x11 = 5
        execute_instr(&dut, encode_i_type(-1, 0u, 0x0u, 12u, 0x13u));   // x12 = -1
        execute_instr(&dut, encode_i_type(1, 0u, 0x0u, 13u, 0x13u));    // x13 = 1

        // BEQ taken.
        std::uint32_t pc_before = dut.pc_o;
        drive_instr(&dut, encode_b_type(8, 11u, 10u, 0x0u, 0x63u));
        check(dut.ctrl_flow_taken_o == 1, "BEQ should be taken");
        check(dut.ctrl_flow_target_o == (pc_before + 8u), "BEQ target mismatch");
        tick(&dut);
        check(dut.pc_o == (pc_before + 8u), "BEQ taken PC mismatch");

        // BNE not taken.
        pc_before = dut.pc_o;
        drive_instr(&dut, encode_b_type(8, 11u, 10u, 0x1u, 0x63u));
        check(dut.ctrl_flow_taken_o == 0, "BNE should not be taken");
        tick(&dut);
        check(dut.pc_o == (pc_before + 4u), "BNE not-taken PC mismatch");

        // BLT taken: -1 < 1
        pc_before = dut.pc_o;
        drive_instr(&dut, encode_b_type(8, 13u, 12u, 0x4u, 0x63u));
        check(dut.ctrl_flow_taken_o == 1, "BLT should be taken");
        tick(&dut);
        check(dut.pc_o == (pc_before + 8u), "BLT taken PC mismatch");

        // BGE not taken: -1 >= 1 is false
        pc_before = dut.pc_o;
        drive_instr(&dut, encode_b_type(8, 13u, 12u, 0x5u, 0x63u));
        check(dut.ctrl_flow_taken_o == 0, "BGE should not be taken");
        tick(&dut);
        check(dut.pc_o == (pc_before + 4u), "BGE not-taken PC mismatch");

        // BLTU not taken: 0xFFFF_FFFF < 1 is false
        pc_before = dut.pc_o;
        drive_instr(&dut, encode_b_type(8, 13u, 12u, 0x6u, 0x63u));
        check(dut.ctrl_flow_taken_o == 0, "BLTU should not be taken");
        tick(&dut);
        check(dut.pc_o == (pc_before + 4u), "BLTU not-taken PC mismatch");

        // BGEU taken: 0xFFFF_FFFF >= 1 is true
        pc_before = dut.pc_o;
        drive_instr(&dut, encode_b_type(8, 13u, 12u, 0x7u, 0x63u));
        check(dut.ctrl_flow_taken_o == 1, "BGEU should be taken");
        tick(&dut);
        check(dut.pc_o == (pc_before + 8u), "BGEU taken PC mismatch");

        // rd = x0 for JAL must suppress writeback.
        drive_instr(&dut, encode_j_type(8, 0u, 0x6Fu));
        check(dut.commit_rd_we_o == 0, "JAL rd=x0 must suppress writeback");
        tick(&dut);

        // Taken branch target misaligned must be detected.
        drive_instr(&dut, encode_b_type(2, 11u, 10u, 0x0u, 0x63u));
        check(dut.ctrl_flow_taken_o == 1, "Misaligned BEQ should still be logically taken");
        check(dut.instr_addr_misaligned_o == 1, "Taken misaligned branch must fault");
        check(dut.commit_valid_o == 0, "Misaligned branch must not commit");
        check(dut.commit_rd_we_o == 0, "Misaligned branch must not write back");
        tick(&dut);

        // Taken JAL target misaligned must be detected.
        drive_instr(&dut, encode_j_type(2, 7u, 0x6Fu));
        check(dut.ctrl_flow_taken_o == 1, "Misaligned JAL should still be logically taken");
        check(dut.instr_addr_misaligned_o == 1, "Taken misaligned JAL must fault");
        check(dut.commit_valid_o == 0, "Misaligned JAL must not commit");
        check(dut.commit_rd_we_o == 0, "Misaligned JAL must not write back");
        tick(&dut);

        // Taken JALR misaligned after bit[0]=0 adjustment.
        execute_instr(&dut, encode_i_type(0x100, 0u, 0x0u, 3u, 0x13u));  // x3 = 0x100
        drive_instr(&dut, encode_i_type(3, 3u, 0x0u, 8u, 0x67u));        // 0x100 + 3 => 0x103 -> 0x102
        check(dut.ctrl_flow_taken_o == 1, "JALR should redirect before misalign check");
        check(dut.ctrl_flow_target_o == 0x00000102u, "JALR adjusted target mismatch");
        check(dut.instr_addr_misaligned_o == 1, "Taken misaligned JALR must fault after bit[0]=0");
        check(dut.commit_valid_o == 0, "Misaligned JALR must not commit");
        check(dut.commit_rd_we_o == 0, "Misaligned JALR must not write back");
        tick(&dut);

        // Not-taken branch with misaligned candidate must not fault.
        drive_instr(&dut, encode_b_type(2, 0u, 10u, 0x0u, 0x63u));      // x10 != x0, BEQ not taken
        check(dut.ctrl_flow_taken_o == 0, "Branch should not be taken");
        check(dut.instr_addr_misaligned_o == 0, "Not-taken misaligned branch must not fault");
        tick(&dut);

        std::cout << "PASS: phase2 control-flow directed test" << std::endl;
        return EXIT_SUCCESS;
    } catch (const std::exception& ex) {
        std::cerr << "FAIL: " << ex.what() << std::endl;
        return EXIT_FAILURE;
    }
}
