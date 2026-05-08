#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <stdexcept>

#include "Vtb_phase6_top.h"
#include "verilated.h"

namespace {

constexpr std::uint32_t kMtvecBase      = 0x00000100u;
constexpr std::uint32_t kDataBase       = 0x00000200u;
constexpr std::uint32_t kMstatusReset   = 0x00001880u;
constexpr std::uint32_t kMstatusWithMie = 0x00001888u;
constexpr std::uint32_t kMstatusTrapIn  = 0x00001880u;
constexpr std::uint32_t kMieMtiMei      = 0x00000880u;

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
};

void eval_mem_handshake(Vtb_phase6_top* dut, DmemModel* mem, bool dmem_ready, bool dmem_err) {
    dut->dmem_ready_i = dmem_ready ? 1 : 0;
    dut->dmem_err_i = dmem_err ? 1 : 0;

    if (dmem_ready) {
        dut->dmem_rdata_i = mem->read_word(dut->dmem_addr_o);
    } else {
        dut->dmem_rdata_i = 0u;
    }

    dut->eval();
}

void tick(Vtb_phase6_top* dut, DmemModel* mem, bool dmem_ready, bool dmem_err) {
    dut->clk = 0;
    eval_mem_handshake(dut, mem, dmem_ready, dmem_err);

    dut->clk = 1;
    eval_mem_handshake(dut, mem, dmem_ready, dmem_err);

    dut->clk = 0;
    eval_mem_handshake(dut, mem, dmem_ready, dmem_err);
}

void reset_dut(Vtb_phase6_top* dut, DmemModel* mem) {
    dut->clk = 0;
    dut->rst_n = 0;
    dut->imem_ready_i = 1;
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

void drive_instr(Vtb_phase6_top* dut, DmemModel* mem, std::uint32_t instr,
                 bool imem_ready, bool imem_err) {
    dut->instr_i = instr;
    dut->imem_ready_i = imem_ready ? 1 : 0;
    dut->imem_err_i = imem_err ? 1 : 0;
    eval_mem_handshake(dut, mem, false, false);
}

void execute_non_mem(Vtb_phase6_top* dut, DmemModel* mem, std::uint32_t instr) {
    drive_instr(dut, mem, instr, true, false);
    tick(dut, mem, false, false);
}

void do_mret(Vtb_phase6_top* dut, DmemModel* mem, std::uint32_t expected_pc,
             std::uint32_t expected_mstatus) {
    execute_non_mem(dut, mem, 0x30200073u);
    check(dut->pc_o == expected_pc, "MRET target mismatch");
    check(dut->mstatus_o == expected_mstatus, "MRET mstatus mismatch");
}

void check_interrupt_entry(Vtb_phase6_top* dut, std::uint32_t expected_mepc,
                           std::uint32_t expected_cause) {
    check(dut->pc_o == kMtvecBase, "Interrupt must redirect to mtvec");
    check(dut->mepc_o == expected_mepc, "Interrupt mepc mismatch");
    check(dut->mcause_o == (0x80000000u | expected_cause), "Interrupt mcause mismatch");
    check(dut->mtval_o == 0u, "Interrupt mtval must be zero");
    check(dut->mstatus_o == kMstatusTrapIn, "Interrupt mstatus mismatch");
}

}  // namespace

int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);

    try {
        Vtb_phase6_top dut;
        DmemModel mem;

        mem.mem[kDataBase + 0u] = 0x44u;
        mem.mem[kDataBase + 1u] = 0x33u;
        mem.mem[kDataBase + 2u] = 0x22u;
        mem.mem[kDataBase + 3u] = 0x11u;

        reset_dut(&dut, &mem);

        execute_non_mem(&dut, &mem, encode_i_type(static_cast<std::int32_t>(kMtvecBase), 0u, 0x0u, 1u, 0x13u));
        execute_non_mem(&dut, &mem, encode_csr(0x305u, 1u, 0x1u, 0u));
        check(dut.mtvec_o == kMtvecBase, "mtvec setup mismatch");

        execute_non_mem(&dut, &mem, encode_i_type(static_cast<std::int32_t>(kDataBase), 0u, 0x0u, 2u, 0x13u));
        execute_non_mem(&dut, &mem, encode_i_type(0x880, 0u, 0x0u, 3u, 0x13u));
        execute_non_mem(&dut, &mem, encode_csr(0x304u, 3u, 0x1u, 0u));
        check(dut.mie_o == kMieMtiMei, "mie setup mismatch");

        dut.ext_irq_i = 1;
        drive_instr(&dut, &mem, encode_i_type(1, 0u, 0x0u, 4u, 0x13u), true, false);
        check(dut.interrupt_taken_o == 0, "Interrupt must be masked when MIE=0");
        tick(&dut, &mem, false, false);
        check(dut.pc_o != kMtvecBase, "Masked interrupt must not redirect");
        dut.ext_irq_i = 0;

        execute_non_mem(&dut, &mem, encode_csr(0x300u, 8u, 0x6u, 0u));
        check(dut.mstatus_o == kMstatusWithMie, "mstatus MIE enable mismatch");

        execute_non_mem(&dut, &mem, encode_i_type(0x800, 0u, 0x0u, 5u, 0x13u));
        execute_non_mem(&dut, &mem, encode_csr(0x304u, 5u, 0x1u, 0u));
        check(dut.mie_o == 0x00000800u, "mie external-only setup mismatch");

        dut.timer_irq_i = 1;
        drive_instr(&dut, &mem, encode_i_type(1, 0u, 0x0u, 6u, 0x13u), true, false);
        check(dut.interrupt_taken_o == 0, "Interrupt must be masked when mie bit is zero");
        tick(&dut, &mem, false, false);
        dut.timer_irq_i = 0;

        execute_non_mem(&dut, &mem, encode_i_type(0x880, 0u, 0x0u, 7u, 0x13u));
        execute_non_mem(&dut, &mem, encode_csr(0x304u, 7u, 0x1u, 0u));
        check(dut.mie_o == kMieMtiMei, "mie full enable setup mismatch");

        std::uint32_t mei_pc = dut.pc_o;
        dut.ext_irq_i = 1;
        drive_instr(&dut, &mem, encode_i_type(7, 0u, 0x0u, 8u, 0x13u), true, false);
        check(dut.interrupt_taken_o == 1, "MEI should be taken");
        check(dut.interrupt_cause_o == 11u, "MEI cause select mismatch");
        check(dut.commit_valid_o == 1, "Interrupted ALU instruction should still commit");
        tick(&dut, &mem, false, false);
        check_interrupt_entry(&dut, mei_pc + 4u, 11u);
        dut.ext_irq_i = 0;

        do_mret(&dut, &mem, mei_pc + 4u, kMstatusWithMie);

        std::uint32_t mti_pc = dut.pc_o;
        dut.timer_irq_i = 1;
        drive_instr(&dut, &mem, encode_i_type(3, 0u, 0x0u, 9u, 0x13u), true, false);
        check(dut.interrupt_taken_o == 1, "MTI should be taken");
        check(dut.interrupt_cause_o == 7u, "MTI cause select mismatch");
        tick(&dut, &mem, false, false);
        check_interrupt_entry(&dut, mti_pc + 4u, 7u);
        dut.timer_irq_i = 0;

        do_mret(&dut, &mem, mti_pc + 4u, kMstatusWithMie);

        dut.soft_irq_i = 1;
        drive_instr(&dut, &mem, encode_i_type(1, 0u, 0x0u, 10u, 0x13u), true, false);
        check((dut.mip_o & 0x8u) == 0u, "MSIP should stay tied off");
        check(dut.interrupt_taken_o == 0, "Tied-off MSI must not trigger");
        tick(&dut, &mem, false, false);
        dut.soft_irq_i = 0;

        std::uint32_t priority_pc = dut.pc_o;
        dut.ext_irq_i = 1;
        dut.timer_irq_i = 1;
        drive_instr(&dut, &mem, encode_i_type(2, 0u, 0x0u, 11u, 0x13u), true, false);
        check(dut.interrupt_taken_o == 1, "Priority test must take an interrupt");
        check(dut.interrupt_cause_o == 11u, "Priority must prefer MEI over MTI");
        tick(&dut, &mem, false, false);
        check_interrupt_entry(&dut, priority_pc + 4u, 11u);
        dut.ext_irq_i = 0;
        dut.timer_irq_i = 0;

        do_mret(&dut, &mem, priority_pc + 4u, kMstatusWithMie);

        std::uint32_t dmem_wait_pc = dut.pc_o;
        drive_instr(&dut, &mem, encode_i_type(0, 2u, 0x2u, 12u, 0x03u), true, false);
        check(dut.dmem_req_o == 1, "Load wait test must issue DMEM request");
        check(dut.interrupt_sample_o == 0, "Load wait must not be an interrupt sampling point");
        dut.ext_irq_i = 1;
        tick(&dut, &mem, false, false);
        check(dut.pc_o == dmem_wait_pc, "PC must hold during load wait");
        check(dut.trap_taken_o == 0, "Interrupt must not preempt waiting load");
        eval_mem_handshake(&dut, &mem, true, false);
        check(dut.commit_valid_o == 1, "Load should commit when ready arrives");
        check(dut.interrupt_taken_o == 1, "Interrupt should be taken after load completes");
        tick(&dut, &mem, true, false);
        check_interrupt_entry(&dut, dmem_wait_pc + 4u, 11u);
        dut.ext_irq_i = 0;

        do_mret(&dut, &mem, dmem_wait_pc + 4u, kMstatusWithMie);

        std::uint32_t imem_wait_pc = dut.pc_o;
        dut.ext_irq_i = 1;
        drive_instr(&dut, &mem, 0u, false, false);
        check(dut.imem_wait_o == 1, "IMEM wait should be visible");
        check(dut.interrupt_sample_o == 1, "Pure IMEM wait should allow interrupt sampling");
        check(dut.interrupt_taken_o == 1, "Interrupt should be taken during pure IMEM wait");
        check(dut.commit_valid_o == 0, "No instruction should commit during IMEM wait interrupt");
        tick(&dut, &mem, false, false);
        check_interrupt_entry(&dut, imem_wait_pc, 11u);
        dut.ext_irq_i = 0;

        do_mret(&dut, &mem, imem_wait_pc, kMstatusWithMie);

        std::cout << "PASS: phase6 interrupt directed test" << std::endl;
        return EXIT_SUCCESS;
    } catch (const std::exception& ex) {
        std::cerr << "FAIL: " << ex.what() << std::endl;
        return EXIT_FAILURE;
    }
}
