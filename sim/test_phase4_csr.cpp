#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <stdexcept>

#include "Vtb_phase4_top.h"
#include "verilated.h"

namespace {

constexpr std::uint32_t kMstatusReset   = 0x00001880u;
constexpr std::uint32_t kMstatusNoMie   = 0x00001800u;
constexpr std::uint32_t kMstatusWithMie = 0x00001808u;

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void tick(Vtb_phase4_top* dut) {
    dut->clk = 0;
    dut->eval();

    dut->clk = 1;
    dut->eval();

    dut->clk = 0;
    dut->eval();
}

void reset_dut(Vtb_phase4_top* dut) {
    dut->clk = 0;
    dut->rst_n = 0;
    dut->pc_i = 0u;
    dut->instr_i = 0u;
    dut->soft_irq_i = 0;
    dut->timer_irq_i = 0;
    dut->ext_irq_i = 0;
    dut->eval();
    tick(dut);
    dut->rst_n = 1;
    dut->eval();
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

std::uint32_t encode_csr(std::uint32_t csr, std::uint32_t rs1_or_uimm,
                         std::uint32_t funct3, std::uint32_t rd) {
    return ((csr & 0xFFFu) << 20) |
           ((rs1_or_uimm & 0x1Fu) << 15) |
           ((funct3 & 0x7u) << 12) |
           ((rd & 0x1Fu) << 7) |
           0x73u;
}

void drive_instr(Vtb_phase4_top* dut, std::uint32_t pc, std::uint32_t instr) {
    dut->pc_i = pc;
    dut->instr_i = instr;
    dut->eval();
}

void execute_instr(Vtb_phase4_top* dut, std::uint32_t pc, std::uint32_t instr) {
    drive_instr(dut, pc, instr);
    tick(dut);
}

}  // namespace

int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);

    try {
        Vtb_phase4_top dut;
        reset_dut(&dut);

        check(dut.mstatus_o == kMstatusReset, "mstatus reset value mismatch");
        check(dut.misa_o == 0u, "misa reset constant mismatch");
        check(dut.mie_o == 0u, "mie reset value mismatch");
        check(dut.mip_o == 0u, "mip reset reflection mismatch");

        execute_instr(&dut, 0u, encode_i_type(8, 0u, 0x0u, 1u, 0x13u));
        execute_instr(&dut, 4u, encode_u_type(0x1u, 3u, 0x37u));
        execute_instr(&dut, 8u, encode_i_type(-1912, 3u, 0x0u, 3u, 0x13u));
        check(dut.commit_rd_we_o == 1, "ALU setup should still write back");

        drive_instr(&dut, 12u, encode_csr(0x300u, 0u, 0x5u, 4u));
        check(dut.csr_valid_o == 1, "CSRRWI must decode as CSR");
        check(dut.csr_illegal_o == 0, "CSRRWI mstatus must be legal");
        check(dut.commit_valid_o == 1, "CSRRWI should commit");
        check(dut.commit_rd_we_o == 1, "CSRRWI should write old CSR value");
        check(dut.commit_rd_idx_o == 4u, "CSRRWI rd mismatch");
        check(dut.commit_rd_data_o == kMstatusReset, "CSRRWI old mstatus read mismatch");
        tick(&dut);
        check(dut.mstatus_o == kMstatusNoMie, "CSRRWI should clear writable mstatus bits");

        drive_instr(&dut, 16u, encode_csr(0x300u, 8u, 0x6u, 5u));
        check(dut.commit_rd_data_o == kMstatusNoMie, "CSRRSI old mstatus read mismatch");
        tick(&dut);
        check(dut.mstatus_o == kMstatusWithMie, "CSRRSI should set MIE");

        drive_instr(&dut, 20u, encode_csr(0x300u, 8u, 0x7u, 6u));
        check(dut.commit_rd_data_o == kMstatusWithMie, "CSRRCI old mstatus read mismatch");
        tick(&dut);
        check(dut.mstatus_o == kMstatusNoMie, "CSRRCI should clear MIE");

        drive_instr(&dut, 24u, encode_csr(0x304u, 3u, 0x1u, 7u));
        check(dut.commit_rd_data_o == 0u, "CSRRW old mie read mismatch");
        tick(&dut);
        check(dut.mie_o == 0x00000880u, "CSRRW should write only implemented mie bits");

        drive_instr(&dut, 28u, encode_csr(0x304u, 0u, 0x3u, 8u));
        check(dut.commit_rd_data_o == 0x00000880u, "CSRRC rs1=x0 should still read old mie");
        tick(&dut);
        check(dut.mie_o == 0x00000880u, "CSRRC rs1=x0 must not modify mie");

        drive_instr(&dut, 32u, encode_csr(0x300u, 0u, 0x6u, 9u));
        check(dut.commit_rd_data_o == kMstatusNoMie, "CSRRSI uimm=0 old read mismatch");
        tick(&dut);
        check(dut.mstatus_o == kMstatusNoMie, "CSRRSI uimm=0 must not modify mstatus");

        drive_instr(&dut, 36u, encode_csr(0x300u, 0u, 0x7u, 10u));
        check(dut.commit_rd_data_o == kMstatusNoMie, "CSRRCI uimm=0 old read mismatch");
        tick(&dut);
        check(dut.mstatus_o == kMstatusNoMie, "CSRRCI uimm=0 must not modify mstatus");

        execute_instr(&dut, 40u, encode_i_type(0x105, 0u, 0x0u, 11u, 0x13u));
        drive_instr(&dut, 44u, encode_csr(0x305u, 11u, 0x1u, 12u));
        check(dut.commit_rd_data_o == 0u, "mtvec old read mismatch");
        tick(&dut);
        check(dut.mtvec_o == 0x00000104u, "mtvec low bits must be forced to zero");

        execute_instr(&dut, 48u, encode_i_type(0x123, 0u, 0x0u, 13u, 0x13u));
        drive_instr(&dut, 52u, encode_csr(0x341u, 13u, 0x1u, 14u));
        check(dut.commit_rd_data_o == 0u, "mepc old read mismatch");
        tick(&dut);
        check(dut.mepc_o == 0x00000120u, "mepc low bits must be forced to zero");

        execute_instr(&dut, 56u, encode_i_type(9, 0u, 0x0u, 15u, 0x13u));
        drive_instr(&dut, 60u, encode_csr(0x342u, 15u, 0x1u, 16u));
        tick(&dut);
        check(dut.mcause_o == 9u, "mcause write mismatch");

        execute_instr(&dut, 64u, encode_i_type(10, 0u, 0x0u, 17u, 0x13u));
        drive_instr(&dut, 68u, encode_csr(0x343u, 17u, 0x1u, 18u));
        tick(&dut);
        check(dut.mtval_o == 10u, "mtval write mismatch");

        execute_instr(&dut, 72u, encode_i_type(11, 0u, 0x0u, 19u, 0x13u));
        drive_instr(&dut, 76u, encode_csr(0x340u, 19u, 0x1u, 20u));
        tick(&dut);
        check(dut.mscratch_o == 11u, "mscratch write mismatch");

        drive_instr(&dut, 80u, encode_csr(0x340u, 0u, 0x2u, 21u));
        check(dut.commit_rd_data_o == 11u, "CSRRS rs1=x0 old mscratch read mismatch");
        tick(&dut);
        check(dut.mscratch_o == 11u, "CSRRS rs1=x0 must not modify mscratch");

        dut.soft_irq_i = 0;
        dut.timer_irq_i = 1;
        dut.ext_irq_i = 1;
        dut.eval();
        drive_instr(&dut, 84u, encode_csr(0x344u, 0u, 0x2u, 22u));
        check(dut.commit_rd_data_o == 0x00000880u, "mip should reflect external pending inputs");
        tick(&dut);
        check(dut.mip_o == 0x00000880u, "mip output reflection mismatch");

        drive_instr(&dut, 88u, encode_csr(0x344u, 3u, 0x1u, 23u));
        check(dut.csr_illegal_o == 0, "mip write should be ignored, not illegal");
        check(dut.commit_rd_data_o == 0x00000880u, "mip write should still return old value");
        tick(&dut);
        check(dut.mip_o == 0x00000880u, "mip write must not change reflected pending bits");

        drive_instr(&dut, 92u, encode_csr(0x301u, 0u, 0x2u, 24u));
        check(dut.commit_rd_data_o == 0u, "misa read constant mismatch");
        tick(&dut);
        check(dut.misa_o == 0u, "misa constant must remain zero");

        drive_instr(&dut, 96u, encode_csr(0x301u, 1u, 0x1u, 25u));
        check(dut.csr_illegal_o == 1, "misa write must be illegal");
        check(dut.illegal_instr_o == 1, "misa write must raise illegal instruction");
        check(dut.commit_valid_o == 0, "misa write must not commit");
        check(dut.commit_rd_we_o == 0, "misa write must not write rd");
        tick(&dut);
        check(dut.misa_o == 0u, "misa write must not change constant value");

        drive_instr(&dut, 100u, encode_csr(0x302u, 0u, 0x2u, 26u));
        check(dut.csr_illegal_o == 1, "Unimplemented CSR access must be illegal");
        check(dut.commit_valid_o == 0, "Unimplemented CSR access must not commit");
        tick(&dut);

        drive_instr(&dut, 104u, encode_csr(0x340u, 1u, 0x1u, 0u));
        check(dut.commit_valid_o == 1, "rd=x0 CSR write should still commit");
        check(dut.commit_rd_we_o == 0, "rd=x0 CSR write must suppress GPR write-back");
        tick(&dut);
        check(dut.mscratch_o == 8u, "rd=x0 CSR write must still update CSR");

        std::cout << "PASS: phase4 CSR/Zicsr directed test" << std::endl;
        return EXIT_SUCCESS;
    } catch (const std::exception& ex) {
        std::cerr << "FAIL: " << ex.what() << std::endl;
        return EXIT_FAILURE;
    }
}
