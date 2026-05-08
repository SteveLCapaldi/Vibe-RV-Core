#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <stdexcept>

#include "Vcore_top.h"
#include "difftest_ref.h"
#include "mem_model.h"
#include "verilated.h"

namespace {

constexpr std::uint32_t kMtvecBase = 0x00000100u;
constexpr std::uint32_t kDataBase  = 0x00000200u;
constexpr std::uint32_t kProgramEndPc = 0x00000074u;

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

std::string hex32(std::uint32_t value) {
    std::ostringstream oss;
    oss << "0x" << std::hex << std::uppercase << value;
    return oss.str();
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

void load_program(SplitMemoryModel* mem) {
    mem->write_imem_word(0x00000000u, encode_i_type(static_cast<std::int32_t>(kMtvecBase), 0u, 0x0u, 1u, 0x13u));
    mem->write_imem_word(0x00000004u, encode_csr(0x305u, 1u, 0x1u, 0u));
    mem->write_imem_word(0x00000008u, encode_i_type(static_cast<std::int32_t>(kDataBase), 0u, 0x0u, 2u, 0x13u));
    mem->write_imem_word(0x0000000Cu, encode_i_type(5, 0u, 0x0u, 3u, 0x13u));
    mem->write_imem_word(0x00000010u, encode_i_type(6, 0u, 0x0u, 4u, 0x13u));
    mem->write_imem_word(0x00000014u, encode_r_type(0x00u, 4u, 3u, 0x0u, 5u, 0x33u));
    mem->write_imem_word(0x00000018u, encode_s_type(0, 5u, 2u, 0x2u, 0x23u));
    mem->write_imem_word(0x0000001Cu, encode_i_type(0, 2u, 0x2u, 6u, 0x03u));
    mem->write_imem_word(0x00000020u, encode_b_type(8, 6u, 5u, 0x0u, 0x63u));
    mem->write_imem_word(0x00000024u, encode_i_type(1, 0u, 0x0u, 7u, 0x13u));
    mem->write_imem_word(0x00000028u, encode_j_type(8, 8u, 0x6Fu));
    mem->write_imem_word(0x0000002Cu, encode_i_type(2, 0u, 0x0u, 9u, 0x13u));
    mem->write_imem_word(0x00000030u, encode_i_type(0x880, 0u, 0x0u, 11u, 0x13u));
    mem->write_imem_word(0x00000034u, encode_csr(0x304u, 11u, 0x1u, 0u));
    mem->write_imem_word(0x00000038u, encode_csr(0x300u, 8u, 0x6u, 0u));
    mem->write_imem_word(0x0000003Cu, encode_i_type(1, 0u, 0x0u, 12u, 0x13u));
    mem->write_imem_word(0x00000040u, encode_i_type(2, 0u, 0x0u, 13u, 0x13u));
    mem->write_imem_word(0x00000044u, 0x00100073u);
    mem->write_imem_word(0x00000048u, 0x00000073u);
    mem->write_imem_word(0x0000004Cu, 0xFFFFFFFFu);
    mem->write_imem_word(0x00000050u, encode_i_type(3, 0u, 0x0u, 14u, 0x13u));
    mem->write_imem_word(0x00000054u, encode_i_type(4, 0u, 0x0u, 15u, 0x13u));
    mem->write_imem_word(0x00000058u, encode_i_type(5, 0u, 0x0u, 16u, 0x13u));
    mem->write_imem_word(0x0000005Cu, encode_s_type(4, 16u, 2u, 0x2u, 0x23u));
    mem->write_imem_word(0x00000060u, encode_i_type(4, 2u, 0x2u, 17u, 0x03u));
    mem->write_imem_word(0x00000064u, encode_b_type(8, 17u, 16u, 0x0u, 0x63u));
    mem->write_imem_word(0x00000068u, encode_i_type(9, 0u, 0x0u, 18u, 0x13u));
    mem->write_imem_word(0x0000006Cu, encode_i_type(7, 0u, 0x0u, 19u, 0x13u));
    mem->write_imem_word(0x00000070u, encode_i_type(0, 0u, 0x0u, 20u, 0x13u));

    mem->write_imem_word(0x00000100u, encode_csr(0x342u, 0u, 0x2u, 20u));
    mem->write_imem_word(0x00000104u, encode_i_type(31, 0u, 0x0u, 22u, 0x13u));
    mem->write_imem_word(0x00000108u, encode_r_type(0x00u, 22u, 20u, 0x5u, 23u, 0x33u));
    mem->write_imem_word(0x0000010Cu, encode_b_type(8, 0u, 23u, 0x0u, 0x63u));
    mem->write_imem_word(0x00000110u, 0x30200073u);
    mem->write_imem_word(0x00000114u, encode_csr(0x341u, 0u, 0x2u, 21u));
    mem->write_imem_word(0x00000118u, encode_i_type(4, 21u, 0x0u, 21u, 0x13u));
    mem->write_imem_word(0x0000011Cu, encode_csr(0x341u, 21u, 0x1u, 0u));
    mem->write_imem_word(0x00000120u, 0x30200073u);
}

struct DutInputs {
    bool ext_irq;
    bool timer_irq;
    bool soft_irq;
    MemResponse imem;
    MemResponse dmem;
};

void settle_dut(Vcore_top* dut, SplitMemoryModel* dut_mem, const RefInterruptLines& irqs) {
    dut->ext_irq_i = irqs.ext_irq ? 1 : 0;
    dut->timer_irq_i = irqs.timer_irq ? 1 : 0;
    dut->soft_irq_i = irqs.soft_irq ? 1 : 0;
    dut->time_i = 0ull;
    dut->eval();

    MemResponse imem = dut_mem->step_imem(dut->imem_req_o != 0, dut->imem_addr_o);

    dut->imem_ready_i = imem.ready ? 1 : 0;
    dut->imem_rdata_i = imem.rdata;
    dut->imem_err_i = imem.err ? 1 : 0;
    dut->eval();

    MemResponse dmem = dut_mem->step_dmem(dut->dmem_req_o != 0, dut->dmem_wen_o != 0,
                                          dut->dmem_addr_o, dut->dmem_wdata_o,
                                          static_cast<std::uint8_t>(dut->dmem_wmask_o));

    dut->dmem_ready_i = dmem.ready ? 1 : 0;
    dut->dmem_rdata_i = dmem.rdata;
    dut->dmem_err_i = dmem.err ? 1 : 0;
    dut->eval();
}

RefInterruptLines compute_irqs(const DiffTestRef& ref, bool* ext_fired, bool* timer_fired) {
    RefInterruptLines irqs{};
    irqs.soft_irq = false;
    irqs.timer_irq = false;
    irqs.ext_irq = false;

    if (!(*ext_fired) && (ref.pc() == 0x0000003Cu)) {
        irqs.ext_irq = true;
    }

    if (!(*timer_fired) && (ref.pc() == 0x00000054u)) {
        irqs.timer_irq = true;
    }

    return irqs;
}

std::uint32_t compute_dut_mip(const RefInterruptLines& irqs) {
    std::uint32_t value = 0u;

    if (irqs.timer_irq) {
        value |= (1u << 7);
    }

    if (irqs.ext_irq) {
        value |= (1u << 11);
    }

    return value;
}

void compare_state(const Vcore_top& dut, const DiffTestRef& ref, const RefInterruptLines& irqs) {
    check(dut.core_top__DOT__u_ifu__DOT__pc_r == ref.pc(), "PC state mismatch");

    for (unsigned idx = 0; idx < 32u; ++idx) {
        if (dut.core_top__DOT__u_regfile__DOT__gpr_q[idx] != ref.gpr(idx)) {
            std::ostringstream oss;
            oss << "GPR x" << idx << " mismatch: dut="
                << hex32(dut.core_top__DOT__u_regfile__DOT__gpr_q[idx])
                << " ref=" << hex32(ref.gpr(idx));
            throw std::runtime_error(oss.str());
        }
    }

    check(dut.core_top__DOT__u_csr_trap__DOT__mstatus_r == ref.mstatus(), "mstatus mismatch");
    check(dut.core_top__DOT__u_csr_trap__DOT__mie_r == ref.mie(), "mie mismatch");
    check(compute_dut_mip(irqs) == ref.mip(irqs), "mip mismatch");
    check(dut.core_top__DOT__u_csr_trap__DOT__mtvec_r == ref.mtvec(), "mtvec mismatch");
    check(dut.core_top__DOT__u_csr_trap__DOT__mepc_r == ref.mepc(), "mepc mismatch");
    check(dut.core_top__DOT__u_csr_trap__DOT__mcause_r == ref.mcause(), "mcause mismatch");
    check(dut.core_top__DOT__u_csr_trap__DOT__mtval_r == ref.mtval(), "mtval mismatch");
    check(dut.core_top__DOT__u_csr_trap__DOT__mscratch_r == ref.mscratch(), "mscratch mismatch");
}

void compare_memory(const SplitMemoryModel& dut_mem, const SplitMemoryModel& ref_mem) {
    for (std::uint32_t addr = kDataBase; addr < (kDataBase + 8u); ++addr) {
        if (dut_mem.read_dmem_byte(addr) != ref_mem.read_dmem_byte(addr)) {
            std::ostringstream oss;
            oss << "DMEM byte mismatch at " << hex32(addr);
            throw std::runtime_error(oss.str());
        }
    }
}

void compare_event(const Vcore_top& dut, const RefEvent& event) {
    if ((dut.commit_valid_o != 0) != event.commit_valid) {
        std::ostringstream oss;
        oss << "commit_valid mismatch: dut=" << (dut.commit_valid_o != 0)
            << " ref=" << event.commit_valid
            << " dut_pc=" << hex32(dut.commit_pc_o)
            << " ref_pc=" << hex32(event.commit_pc)
            << " ifu_pc=" << hex32(dut.core_top__DOT__u_ifu__DOT__pc_r)
            << " instr_valid=" << static_cast<unsigned>(dut.core_top__DOT__instr_valid_r)
            << " instr_exec=" << hex32(dut.core_top__DOT__instr_exec_w)
            << " lsu_stall=" << static_cast<unsigned>(dut.core_top__DOT__lsu_stall_w)
            << " lsu_resp_valid=" << static_cast<unsigned>(dut.core_top__DOT__lsu_resp_valid_w)
            << " dmem_req=" << static_cast<unsigned>(dut.dmem_req_o)
            << " dmem_ready=" << static_cast<unsigned>(dut.dmem_ready_i);
        throw std::runtime_error(oss.str());
    }

    if (event.commit_valid) {
        if (dut.commit_pc_o != event.commit_pc) {
            std::ostringstream oss;
            oss << "commit_pc mismatch: dut=" << hex32(dut.commit_pc_o)
                << " ref=" << hex32(event.commit_pc);
            throw std::runtime_error(oss.str());
        }

        if (dut.commit_instr_o != event.commit_instr) {
            std::ostringstream oss;
            oss << "commit_instr mismatch: dut=" << hex32(dut.commit_instr_o)
                << " ref=" << hex32(event.commit_instr)
                << " pc=" << hex32(event.commit_pc);
            throw std::runtime_error(oss.str());
        }

        if ((dut.commit_rd_we_o != 0) != event.commit_rd_we) {
            std::ostringstream oss;
            oss << "commit_rd_we mismatch: dut=" << (dut.commit_rd_we_o != 0)
                << " ref=" << event.commit_rd_we
                << " pc=" << hex32(event.commit_pc);
            throw std::runtime_error(oss.str());
        }

        if (event.commit_rd_we) {
            if (dut.commit_rd_idx_o != event.commit_rd_idx) {
                std::ostringstream oss;
                oss << "commit_rd_idx mismatch: dut=" << static_cast<unsigned>(dut.commit_rd_idx_o)
                    << " ref=" << static_cast<unsigned>(event.commit_rd_idx)
                    << " pc=" << hex32(event.commit_pc);
                throw std::runtime_error(oss.str());
            }

            if (dut.commit_rd_data_o != event.commit_rd_data) {
                std::ostringstream oss;
                oss << "commit_rd_data mismatch: dut=" << hex32(dut.commit_rd_data_o)
                    << " ref=" << hex32(event.commit_rd_data)
                    << " pc=" << hex32(event.commit_pc)
                    << " instr=" << hex32(event.commit_instr)
                    << " rd=x" << static_cast<unsigned>(event.commit_rd_idx);
                throw std::runtime_error(oss.str());
            }
        }
    }

    if ((dut.trap_taken_o != 0) != event.trap_taken) {
        std::ostringstream oss;
        oss << "trap_taken mismatch: dut=" << (dut.trap_taken_o != 0)
            << " ref=" << event.trap_taken
            << " dut_mcause=" << hex32(dut.trap_mcause_o)
            << " ref_mcause=" << hex32(event.trap_mcause);
        throw std::runtime_error(oss.str());
    }

    if (event.trap_taken) {
        if (dut.trap_mcause_o != event.trap_mcause) {
            std::ostringstream oss;
            oss << "trap_mcause mismatch: dut=" << hex32(dut.trap_mcause_o)
                << " ref=" << hex32(event.trap_mcause);
            throw std::runtime_error(oss.str());
        }
    }
}

}  // namespace

int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);

    try {
        Vcore_top dut;
        SplitMemoryModel dut_mem(4096u, 4096u);
        SplitMemoryModel ref_mem(4096u, 4096u);
        DiffTestRef ref;

        load_program(&dut_mem);
        load_program(&ref_mem);
        dut_mem.set_dmem_default_delay(1u);
        ref_mem.set_dmem_default_delay(1u);
        dut_mem.set_imem_delay(0x00000044u, 1u);
        ref_mem.set_imem_delay(0x00000044u, 1u);

        dut.clk = 0;
        dut.rst_n = 0;
        dut.ext_irq_i = 0;
        dut.timer_irq_i = 0;
        dut.soft_irq_i = 0;
        dut.time_i = 0ull;
        dut.imem_ready_i = 0;
        dut.imem_rdata_i = 0u;
        dut.imem_err_i = 0;
        dut.dmem_ready_i = 0;
        dut.dmem_rdata_i = 0u;
        dut.dmem_err_i = 0;
        dut.eval();

        dut.clk = 1;
        dut.eval();
        dut.clk = 0;
        dut.rst_n = 1;
        dut.eval();

        ref.reset();
        dut_mem.reset_ports();
        ref_mem.reset_ports();

        bool ext_irq_fired = false;
        bool timer_irq_fired = false;
        unsigned event_count = 0u;

        for (unsigned cycle = 0; cycle < 400u; ++cycle) {
            RefInterruptLines irqs = compute_irqs(ref, &ext_irq_fired, &timer_irq_fired);
            settle_dut(&dut, &dut_mem, irqs);

            RefEvent expected = ref.step(irqs, &ref_mem);
            compare_event(dut, expected);

            dut.clk = 1;
            dut.eval();
            dut.clk = 0;
            dut.eval();

            if (expected.trap_taken && ((expected.trap_mcause & 0x80000000u) != 0u)) {
                if ((expected.trap_mcause & 0x1Fu) == 11u) {
                    ext_irq_fired = true;
                }
                if ((expected.trap_mcause & 0x1Fu) == 7u) {
                    timer_irq_fired = true;
                }
            }

            if (expected.commit_valid || expected.trap_taken) {
                compare_state(dut, ref, irqs);
                compare_memory(dut_mem, ref_mem);
                event_count = event_count + 1u;
            }

            if ((ref.pc() == kProgramEndPc) && ref.idle()) {
                check(event_count > 0u, "No architectural events observed");
                std::cout << "PASS: phase7 difftest directed run" << std::endl;
                return EXIT_SUCCESS;
            }
        }

        throw std::runtime_error("Phase 7 run timed out before reaching program end");
    } catch (const std::exception& ex) {
        std::cerr << "FAIL: " << ex.what() << std::endl;
        return EXIT_FAILURE;
    }
}
