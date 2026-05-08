#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <stdexcept>

#include "Vtb_phase5_top.h"
#include "verilated.h"

namespace {

constexpr std::uint32_t kMtvecBase      = 0x00000100u;
constexpr std::uint32_t kDataBase       = 0x00000200u;
constexpr std::uint32_t kMstatusReset   = 0x00001880u;
constexpr std::uint32_t kMstatusNoMie   = 0x00001800u;
constexpr std::uint32_t kMstatusWithMie = 0x00001888u;
constexpr std::uint32_t kMstatusTrapIn  = 0x00001880u;

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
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

std::uint32_t encode_s_type(std::int32_t imm12, std::uint32_t rs2, std::uint32_t rs1,
                            std::uint32_t funct3, std::uint32_t opcode) {
    std::uint32_t imm_u = static_cast<std::uint32_t>(imm12) & 0xFFFu;
    return (((imm_u >> 5) & 0x7Fu) << 25) |
           ((rs2 & 0x1Fu) << 20) |
           ((rs1 & 0x1Fu) << 15) |
           ((funct3 & 0x7u) << 12) |
           ((imm_u & 0x1Fu) << 7) |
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

std::uint32_t encode_csr(std::uint32_t csr, std::uint32_t rs1_or_uimm,
                         std::uint32_t funct3, std::uint32_t rd) {
    return ((csr & 0xFFFu) << 20) |
           ((rs1_or_uimm & 0x1Fu) << 15) |
           ((funct3 & 0x7u) << 12) |
           ((rd & 0x1Fu) << 7) |
           0x73u;
}

struct DmemModel {
    std::array<std::uint8_t, 1024> mem{};

    std::uint32_t read_word(std::uint32_t addr) const {
        std::uint32_t base = addr & ~0x3u;
        return static_cast<std::uint32_t>(mem.at(base + 0u)) |
               (static_cast<std::uint32_t>(mem.at(base + 1u)) << 8) |
               (static_cast<std::uint32_t>(mem.at(base + 2u)) << 16) |
               (static_cast<std::uint32_t>(mem.at(base + 3u)) << 24);
    }

    void write_word(std::uint32_t addr, std::uint32_t wdata, std::uint8_t wmask) {
        std::uint32_t base = addr & ~0x3u;

        if ((wmask & 0x1u) != 0u) {
            mem.at(base + 0u) = static_cast<std::uint8_t>(wdata & 0xFFu);
        }
        if ((wmask & 0x2u) != 0u) {
            mem.at(base + 1u) = static_cast<std::uint8_t>((wdata >> 8) & 0xFFu);
        }
        if ((wmask & 0x4u) != 0u) {
            mem.at(base + 2u) = static_cast<std::uint8_t>((wdata >> 16) & 0xFFu);
        }
        if ((wmask & 0x8u) != 0u) {
            mem.at(base + 3u) = static_cast<std::uint8_t>((wdata >> 24) & 0xFFu);
        }
    }
};

void eval_mem_handshake(Vtb_phase5_top* dut, DmemModel* mem, bool ready, bool err) {
    dut->dmem_ready_i = ready ? 1 : 0;
    dut->dmem_err_i = err ? 1 : 0;

    if (ready) {
        dut->dmem_rdata_i = mem->read_word(dut->dmem_addr_o);
        if ((dut->dmem_req_o != 0) && (dut->dmem_wen_o != 0) && !err) {
            mem->write_word(dut->dmem_addr_o, dut->dmem_wdata_o, dut->dmem_wmask_o);
        }
    } else {
        dut->dmem_rdata_i = 0u;
    }

    dut->eval();
}

void tick(Vtb_phase5_top* dut, DmemModel* mem, bool ready, bool err) {
    dut->clk = 0;
    eval_mem_handshake(dut, mem, ready, err);

    dut->clk = 1;
    eval_mem_handshake(dut, mem, ready, err);

    dut->clk = 0;
    eval_mem_handshake(dut, mem, ready, err);
}

void reset_dut(Vtb_phase5_top* dut, DmemModel* mem) {
    dut->clk = 0;
    dut->rst_n = 0;
    dut->instr_i = 0u;
    dut->imem_err_i = 0;
    dut->dmem_ready_i = 0;
    dut->dmem_rdata_i = 0u;
    dut->dmem_err_i = 0;
    dut->soft_irq_i = 0;
    dut->timer_irq_i = 0;
    dut->ext_irq_i = 0;
    dut->eval();
    tick(dut, mem, false, false);
    dut->rst_n = 1;
    eval_mem_handshake(dut, mem, false, false);
}

void drive_instr(Vtb_phase5_top* dut, DmemModel* mem, std::uint32_t instr, bool imem_err) {
    dut->instr_i = instr;
    dut->imem_err_i = imem_err ? 1 : 0;
    eval_mem_handshake(dut, mem, false, false);
}

void execute_non_mem(Vtb_phase5_top* dut, DmemModel* mem, std::uint32_t instr, bool imem_err = false) {
    drive_instr(dut, mem, instr, imem_err);
    tick(dut, mem, false, false);
    dut->imem_err_i = 0;
    eval_mem_handshake(dut, mem, false, false);
}

void start_mem_instr(Vtb_phase5_top* dut, DmemModel* mem, std::uint32_t instr) {
    drive_instr(dut, mem, instr, false);
}

void finish_mem_instr(Vtb_phase5_top* dut, DmemModel* mem, bool err) {
    tick(dut, mem, true, err);
}

void check_trap_entry(Vtb_phase5_top* dut, std::uint32_t fault_pc, std::uint32_t cause,
                      std::uint32_t tval, std::uint32_t expected_mstatus) {
    check(dut->pc_o == kMtvecBase, "Trap must redirect PC to mtvec");
    check(dut->mepc_o == fault_pc, "mepc mismatch on trap entry");
    check(dut->mcause_o == cause, "mcause mismatch on trap entry");
    check(dut->mtval_o == tval, "mtval mismatch on trap entry");
    check(dut->mstatus_o == expected_mstatus, "mstatus mismatch on trap entry");
}

void do_mret(Vtb_phase5_top* dut, DmemModel* mem, std::uint32_t expected_pc,
             std::uint32_t expected_mstatus) {
    execute_non_mem(dut, mem, 0x30200073u);
    check(dut->mret_taken_o == 1, "MRET must request return redirect");
    check(dut->commit_valid_o == 1, "MRET must commit");
    check(dut->commit_rd_we_o == 0, "MRET must not write back GPR");
    check(dut->pc_o == expected_pc, "MRET target PC mismatch");
    check(dut->mstatus_o == expected_mstatus, "MRET mstatus update mismatch");
}

}  // namespace

int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);

    try {
        Vtb_phase5_top dut;
        DmemModel mem;

        mem.mem[kDataBase + 0u] = 0x44u;
        mem.mem[kDataBase + 1u] = 0x33u;
        mem.mem[kDataBase + 2u] = 0x22u;
        mem.mem[kDataBase + 3u] = 0x11u;
        mem.mem[kDataBase + 4u] = 0xAAu;
        mem.mem[kDataBase + 5u] = 0xBBu;
        mem.mem[kDataBase + 6u] = 0xCCu;
        mem.mem[kDataBase + 7u] = 0xDDu;

        reset_dut(&dut, &mem);

        check(dut.mstatus_o == kMstatusReset, "Reset mstatus mismatch");
        check(dut.mtvec_o == 0u, "Reset mtvec mismatch");

        execute_non_mem(&dut, &mem, encode_i_type(static_cast<std::int32_t>(kMtvecBase), 0u, 0x0u, 1u, 0x13u));
        execute_non_mem(&dut, &mem, encode_csr(0x305u, 1u, 0x1u, 0u));
        check(dut.mtvec_o == kMtvecBase, "mtvec setup mismatch");

        execute_non_mem(&dut, &mem, encode_csr(0x300u, 8u, 0x6u, 0u));
        check(dut.mstatus_o == kMstatusWithMie, "mstatus setup with MIE mismatch");

        execute_non_mem(&dut, &mem, encode_i_type(static_cast<std::int32_t>(kDataBase), 0u, 0x0u, 2u, 0x13u));
        check(dut.commit_rd_we_o == 1, "Base register setup should write back");

        std::uint32_t illegal_pc = dut.pc_o;
        drive_instr(&dut, &mem, 0xFFFFFFFFu, false);
        check(dut.trap_taken_o == 1, "Illegal instruction must raise trap");
        check(dut.trap_cause_o == 2u, "Illegal instruction cause mismatch");
        check(dut.trap_tval_o == 0xFFFFFFFFu, "Illegal instruction tval mismatch");
        check(dut.commit_valid_o == 0, "Illegal instruction must not commit");
        tick(&dut, &mem, false, false);
        check_trap_entry(&dut, illegal_pc, 2u, 0xFFFFFFFFu, kMstatusTrapIn);

        do_mret(&dut, &mem, illegal_pc, kMstatusWithMie);

        std::uint32_t ecall_pc = dut.pc_o;
        drive_instr(&dut, &mem, 0x00000073u, false);
        check(dut.trap_taken_o == 1, "ECALL must raise trap");
        check(dut.trap_cause_o == 11u, "ECALL cause mismatch");
        check(dut.trap_tval_o == 0u, "ECALL tval mismatch");
        tick(&dut, &mem, false, false);
        check_trap_entry(&dut, ecall_pc, 11u, 0u, kMstatusTrapIn);

        do_mret(&dut, &mem, ecall_pc, kMstatusWithMie);

        std::uint32_t ebreak_pc = dut.pc_o;
        drive_instr(&dut, &mem, 0x00100073u, false);
        check(dut.trap_taken_o == 1, "EBREAK must raise trap");
        check(dut.trap_cause_o == 3u, "EBREAK cause mismatch");
        check(dut.trap_tval_o == 0u, "EBREAK tval mismatch");
        tick(&dut, &mem, false, false);
        check_trap_entry(&dut, ebreak_pc, 3u, 0u, kMstatusTrapIn);

        do_mret(&dut, &mem, ebreak_pc, kMstatusWithMie);

        std::uint32_t branch_pc = dut.pc_o;
        drive_instr(&dut, &mem, encode_b_type(2, 0u, 0u, 0x0u, 0x63u), false);
        check(dut.trap_taken_o == 1, "Taken misaligned branch must trap");
        check(dut.trap_cause_o == 0u, "Branch misaligned cause mismatch");
        check(dut.trap_tval_o == (branch_pc + 2u), "Branch misaligned tval mismatch");
        check(dut.commit_valid_o == 0, "Misaligned branch must not commit");
        tick(&dut, &mem, false, false);
        check_trap_entry(&dut, branch_pc, 0u, branch_pc + 2u, kMstatusTrapIn);

        do_mret(&dut, &mem, branch_pc, kMstatusWithMie);

        std::uint32_t jal_pc = dut.pc_o;
        drive_instr(&dut, &mem, encode_j_type(2, 5u, 0x6Fu), false);
        check(dut.trap_taken_o == 1, "Taken misaligned JAL must trap");
        check(dut.trap_cause_o == 0u, "JAL misaligned cause mismatch");
        check(dut.trap_tval_o == (jal_pc + 2u), "JAL misaligned tval mismatch");
        check(dut.commit_valid_o == 0, "Misaligned JAL must not commit");
        tick(&dut, &mem, false, false);
        check_trap_entry(&dut, jal_pc, 0u, jal_pc + 2u, kMstatusTrapIn);

        do_mret(&dut, &mem, jal_pc, kMstatusWithMie);

        execute_non_mem(&dut, &mem, encode_i_type(2, 2u, 0x0u, 3u, 0x13u));
        std::uint32_t jalr_pc = dut.pc_o;
        drive_instr(&dut, &mem, encode_i_type(1, 3u, 0x0u, 6u, 0x67u), false);
        check(dut.trap_taken_o == 1, "Taken misaligned JALR must trap");
        check(dut.trap_cause_o == 0u, "JALR misaligned cause mismatch");
        check(dut.trap_tval_o == (kDataBase + 2u), "JALR misaligned tval mismatch");
        check(dut.commit_valid_o == 0, "Misaligned JALR must not commit");
        tick(&dut, &mem, false, false);
        check_trap_entry(&dut, jalr_pc, 0u, kDataBase + 2u, kMstatusTrapIn);

        do_mret(&dut, &mem, jalr_pc, kMstatusWithMie);

        std::uint32_t load_misaligned_pc = dut.pc_o;
        start_mem_instr(&dut, &mem, encode_i_type(2, 2u, 0x2u, 7u, 0x03u));
        check(dut.trap_taken_o == 1, "Misaligned load must trap");
        check(dut.trap_cause_o == 4u, "Misaligned load cause mismatch");
        check(dut.trap_tval_o == (kDataBase + 2u), "Misaligned load tval mismatch");
        check(dut.dmem_req_o == 0, "Misaligned load must not issue DMEM request");
        tick(&dut, &mem, false, false);
        check_trap_entry(&dut, load_misaligned_pc, 4u, kDataBase + 2u, kMstatusTrapIn);

        do_mret(&dut, &mem, load_misaligned_pc, kMstatusWithMie);

        execute_non_mem(&dut, &mem, encode_i_type(0x055, 0u, 0x0u, 4u, 0x13u));
        std::uint32_t store_misaligned_pc = dut.pc_o;
        start_mem_instr(&dut, &mem, encode_s_type(2, 4u, 2u, 0x2u, 0x23u));
        check(dut.trap_taken_o == 1, "Misaligned store must trap");
        check(dut.trap_cause_o == 6u, "Misaligned store cause mismatch");
        check(dut.trap_tval_o == (kDataBase + 2u), "Misaligned store tval mismatch");
        check(dut.dmem_req_o == 0, "Misaligned store must not issue DMEM request");
        tick(&dut, &mem, false, false);
        check_trap_entry(&dut, store_misaligned_pc, 6u, kDataBase + 2u, kMstatusTrapIn);

        do_mret(&dut, &mem, store_misaligned_pc, kMstatusWithMie);

        std::uint32_t ifault_pc = dut.pc_o;
        drive_instr(&dut, &mem, encode_i_type(1, 0u, 0x0u, 8u, 0x13u), true);
        check(dut.trap_taken_o == 1, "Instruction access fault must trap");
        check(dut.trap_cause_o == 1u, "Instruction access fault cause mismatch");
        check(dut.trap_tval_o == ifault_pc, "Instruction access fault tval mismatch");
        check(dut.commit_valid_o == 0, "Instruction access fault must not commit");
        tick(&dut, &mem, false, false);
        check_trap_entry(&dut, ifault_pc, 1u, ifault_pc, kMstatusTrapIn);

        do_mret(&dut, &mem, ifault_pc, kMstatusWithMie);

        std::uint32_t load_fault_pc = dut.pc_o;
        start_mem_instr(&dut, &mem, encode_i_type(0, 2u, 0x2u, 9u, 0x03u));
        check(dut.dmem_req_o == 1, "Load access fault test must issue request");
        finish_mem_instr(&dut, &mem, true);
        check(dut.trap_taken_o == 1, "Load access fault must trap");
        check(dut.trap_cause_o == 5u, "Load access fault cause mismatch");
        check(dut.trap_tval_o == kDataBase, "Load access fault tval mismatch");
        check(dut.commit_valid_o == 0, "Load access fault must not commit");
        check(dut.commit_rd_we_o == 0, "Load access fault must not write back");
        tick(&dut, &mem, false, false);
        check_trap_entry(&dut, load_fault_pc, 5u, kDataBase, kMstatusTrapIn);

        do_mret(&dut, &mem, load_fault_pc, kMstatusWithMie);

        std::uint32_t store_before = mem.read_word(kDataBase);
        std::uint32_t store_fault_pc = dut.pc_o;
        start_mem_instr(&dut, &mem, encode_s_type(0, 4u, 2u, 0x2u, 0x23u));
        check(dut.dmem_req_o == 1, "Store access fault test must issue request");
        finish_mem_instr(&dut, &mem, true);
        check(dut.trap_taken_o == 1, "Store access fault must trap");
        check(dut.trap_cause_o == 7u, "Store access fault cause mismatch");
        check(dut.trap_tval_o == kDataBase, "Store access fault tval mismatch");
        check(dut.commit_valid_o == 0, "Store access fault must not commit");
        check(mem.read_word(kDataBase) == store_before, "Faulting store must not update memory");
        tick(&dut, &mem, false, false);
        check_trap_entry(&dut, store_fault_pc, 7u, kDataBase, kMstatusTrapIn);

        do_mret(&dut, &mem, store_fault_pc, kMstatusWithMie);

        std::cout << "PASS: phase5 trap/mret directed test" << std::endl;
        return EXIT_SUCCESS;
    } catch (const std::exception& ex) {
        std::cerr << "FAIL: " << ex.what() << std::endl;
        return EXIT_FAILURE;
    }
}
