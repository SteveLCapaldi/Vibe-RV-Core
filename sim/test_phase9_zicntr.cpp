#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <vector>

#include "Vtb_phase9_top.h"
#include "mem_model.h"
#include "verilated.h"

namespace {

constexpr std::uint32_t kMtvecBase = 0x00000100u;
constexpr std::uint32_t kDataBase  = 0x00000200u;

constexpr std::uint32_t kTrapIllegalInstr = 0x00000002u;
constexpr std::uint32_t kTrapEcallMmode   = 0x0000000Bu;
constexpr std::uint32_t kTrapMExtIrq      = 0x8000000Bu;

struct Snapshot {
    bool commit_valid;
    std::uint32_t commit_pc;
    std::uint32_t commit_instr;
    bool commit_rd_we;
    std::uint8_t commit_rd_idx;
    std::uint32_t commit_rd_data;
    bool trap_taken;
    std::uint32_t trap_mcause;
    std::uint32_t pc;
    bool imem_wait;
    bool dmem_wait;
    std::uint64_t cycle;
    std::uint64_t time_sample;
    std::uint64_t instret;
    std::uint32_t mcountinhibit;
    std::uint32_t mstatus;
    std::uint32_t mie;
    std::uint32_t mip;
    std::uint32_t mtvec;
    std::uint32_t mepc;
    std::uint32_t mcause;
    std::uint32_t mtval;
    std::uint32_t mscratch;
};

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

std::uint32_t low32(std::uint64_t value) {
    return static_cast<std::uint32_t>(value & 0xFFFF'FFFFull);
}

std::uint32_t high32(std::uint64_t value) {
    return static_cast<std::uint32_t>(value >> 32);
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

std::uint32_t encode_csr(std::uint32_t csr, std::uint32_t rs1_or_uimm,
                         std::uint32_t funct3, std::uint32_t rd) {
    return ((csr & 0xFFFu) << 20) |
           ((rs1_or_uimm & 0x1Fu) << 15) |
           ((funct3 & 0x7u) << 12) |
           ((rd & 0x1Fu) << 7) |
           0x73u;
}

std::uint32_t encode_ecall() {
    return 0x00000073u;
}

std::uint32_t encode_mret() {
    return 0x30200073u;
}

void write_imem_word(SplitMemoryModel* mem, std::uint32_t addr, std::uint32_t data) {
    mem->write_imem_word(addr, data);
}

void write_dmem_word(SplitMemoryModel* mem, std::uint32_t addr, std::uint32_t data) {
    mem->write_dmem_word(addr, data);
}

void settle_dut(Vtb_phase9_top* dut, SplitMemoryModel* mem, std::uint64_t time_value,
                bool ext_irq, bool timer_irq, bool soft_irq) {
    dut->ext_irq_i = ext_irq ? 1 : 0;
    dut->timer_irq_i = timer_irq ? 1 : 0;
    dut->soft_irq_i = soft_irq ? 1 : 0;
    dut->time_i = time_value;
    dut->eval();

    MemResponse imem = mem->step_imem(dut->imem_req_o != 0, dut->imem_addr_o);
    dut->imem_ready_i = imem.ready ? 1 : 0;
    dut->imem_rdata_i = imem.rdata;
    dut->imem_err_i = imem.err ? 1 : 0;
    dut->eval();

    MemResponse dmem = mem->step_dmem(dut->dmem_req_o != 0, dut->dmem_wen_o != 0,
                                      dut->dmem_addr_o, dut->dmem_wdata_o,
                                      static_cast<std::uint8_t>(dut->dmem_wmask_o));
    dut->dmem_ready_i = dmem.ready ? 1 : 0;
    dut->dmem_rdata_i = dmem.rdata;
    dut->dmem_err_i = dmem.err ? 1 : 0;
    dut->eval();
}

void tick(Vtb_phase9_top* dut) {
    dut->clk = 1;
    dut->eval();
    dut->clk = 0;
    dut->eval();
}

void reset_dut(Vtb_phase9_top* dut, SplitMemoryModel* mem, std::uint64_t time_value) {
    dut->clk = 0;
    dut->rst_n = 0;
    dut->ext_irq_i = 0;
    dut->timer_irq_i = 0;
    dut->soft_irq_i = 0;
    dut->time_i = time_value;
    dut->imem_ready_i = 0;
    dut->imem_rdata_i = 0u;
    dut->imem_err_i = 0;
    dut->dmem_ready_i = 0;
    dut->dmem_rdata_i = 0u;
    dut->dmem_err_i = 0;
    dut->eval();
    tick(dut);
    dut->rst_n = 1;
    dut->eval();
    mem->reset_ports();
}

Snapshot capture(const Vtb_phase9_top& dut) {
    Snapshot snapshot{};
    snapshot.commit_valid = (dut.commit_valid_o != 0);
    snapshot.commit_pc = dut.commit_pc_o;
    snapshot.commit_instr = dut.commit_instr_o;
    snapshot.commit_rd_we = (dut.commit_rd_we_o != 0);
    snapshot.commit_rd_idx = static_cast<std::uint8_t>(dut.commit_rd_idx_o);
    snapshot.commit_rd_data = dut.commit_rd_data_o;
    snapshot.trap_taken = (dut.trap_taken_o != 0);
    snapshot.trap_mcause = dut.trap_mcause_o;
    snapshot.pc = dut.pc_o;
    snapshot.imem_wait = (dut.imem_wait_o != 0);
    snapshot.dmem_wait = (dut.dmem_wait_o != 0);
    snapshot.cycle = dut.cycle_o;
    snapshot.time_sample = dut.time_sample_o;
    snapshot.instret = dut.instret_o;
    snapshot.mcountinhibit = dut.mcountinhibit_o;
    snapshot.mstatus = dut.mstatus_o;
    snapshot.mie = dut.mie_o;
    snapshot.mip = dut.mip_o;
    snapshot.mtvec = dut.mtvec_o;
    snapshot.mepc = dut.mepc_o;
    snapshot.mcause = dut.mcause_o;
    snapshot.mtval = dut.mtval_o;
    snapshot.mscratch = dut.mscratch_o;
    return snapshot;
}

void expect_commit(const Snapshot& snapshot, std::uint32_t pc, std::uint8_t rd,
                   std::uint32_t data, const char* context) {
    if (!snapshot.commit_valid) {
        throw std::runtime_error(std::string(context) + ": expected commit");
    }

    if (snapshot.commit_pc != pc) {
        throw std::runtime_error(std::string(context) + ": commit_pc mismatch");
    }

    if (!snapshot.commit_rd_we) {
        throw std::runtime_error(std::string(context) + ": expected rd write-back");
    }

    if (snapshot.commit_rd_idx != rd) {
        throw std::runtime_error(std::string(context) + ": commit_rd_idx mismatch");
    }

    if (snapshot.commit_rd_data != data) {
        std::ostringstream oss;
        oss << context << ": commit_rd_data mismatch dut=" << hex32(snapshot.commit_rd_data)
            << " ref=" << hex32(data);
        throw std::runtime_error(oss.str());
    }
}

void load_snapshot_program(SplitMemoryModel* mem) {
    write_imem_word(mem, 0x00000000u, encode_i_type(7, 0u, 0x0u, 1u, 0x13u));
    write_imem_word(mem, 0x00000004u, encode_csr(0x320u, 1u, 0x1u, 0u));
    write_imem_word(mem, 0x00000008u, encode_csr(0x320u, 0u, 0x2u, 10u));
    write_imem_word(mem, 0x0000000Cu, encode_csr(0xC80u, 0u, 0x2u, 11u));
    write_imem_word(mem, 0x00000010u, encode_csr(0xC00u, 0u, 0x2u, 12u));
    write_imem_word(mem, 0x00000014u, encode_csr(0xC80u, 0u, 0x2u, 13u));
    write_imem_word(mem, 0x00000018u, encode_csr(0xC81u, 0u, 0x2u, 14u));
    write_imem_word(mem, 0x0000001Cu, encode_csr(0xC01u, 0u, 0x2u, 15u));
    write_imem_word(mem, 0x00000020u, encode_csr(0xC81u, 0u, 0x2u, 16u));
    write_imem_word(mem, 0x00000024u, encode_csr(0xC82u, 0u, 0x2u, 17u));
    write_imem_word(mem, 0x00000028u, encode_csr(0xC02u, 0u, 0x2u, 18u));
    write_imem_word(mem, 0x0000002Cu, encode_csr(0xC82u, 0u, 0x2u, 19u));
}

void load_simple_inhibit_program(SplitMemoryModel* mem, std::uint32_t inhibit_value) {
    write_imem_word(mem, 0x00000000u, encode_i_type(static_cast<std::int32_t>(inhibit_value), 0u, 0x0u, 1u, 0x13u));
    write_imem_word(mem, 0x00000004u, encode_csr(0x320u, 1u, 0x1u, 0u));
    write_imem_word(mem, 0x00000008u, encode_i_type(1, 0u, 0x0u, 2u, 0x13u));
}

void load_ro_illegal_program(SplitMemoryModel* mem, std::uint32_t csr_addr) {
    write_imem_word(mem, 0x00000000u, encode_i_type(1, 0u, 0x0u, 1u, 0x13u));
    write_imem_word(mem, 0x00000004u, encode_csr(csr_addr, 1u, 0x5u, 0u));
}

void load_stall_program(SplitMemoryModel* mem) {
    write_imem_word(mem, 0x00000000u, encode_i_type(static_cast<std::int32_t>(kDataBase), 0u, 0x0u, 1u, 0x13u));
    write_imem_word(mem, 0x00000004u, encode_i_type(0, 1u, 0x2u, 2u, 0x03u));
    write_imem_word(mem, 0x00000008u, encode_i_type(1, 0u, 0x0u, 3u, 0x13u));
}

void load_ir_inhibit_program(SplitMemoryModel* mem) {
    write_imem_word(mem, 0x00000000u, encode_i_type(4, 0u, 0x0u, 1u, 0x13u));
    write_imem_word(mem, 0x00000004u, encode_csr(0x320u, 1u, 0x1u, 0u));
    write_imem_word(mem, 0x00000008u, encode_i_type(1, 0u, 0x0u, 2u, 0x13u));
    write_imem_word(mem, 0x0000000Cu, encode_csr(0xC02u, 0u, 0x2u, 3u));
}

void load_ecall_mret_program(SplitMemoryModel* mem) {
    write_imem_word(mem, 0x00000000u, encode_i_type(static_cast<std::int32_t>(kMtvecBase), 0u, 0x0u, 1u, 0x13u));
    write_imem_word(mem, 0x00000004u, encode_csr(0x305u, 1u, 0x1u, 0u));
    write_imem_word(mem, 0x00000008u, encode_ecall());
    write_imem_word(mem, 0x0000000Cu, encode_i_type(1, 0u, 0x0u, 4u, 0x13u));
    write_imem_word(mem, 0x00000010u, encode_i_type(2, 0u, 0x0u, 5u, 0x13u));

    write_imem_word(mem, 0x00000100u, encode_csr(0x341u, 0u, 0x2u, 6u));
    write_imem_word(mem, 0x00000104u, encode_i_type(4, 6u, 0x0u, 6u, 0x13u));
    write_imem_word(mem, 0x00000108u, encode_csr(0x341u, 6u, 0x1u, 0u));
    write_imem_word(mem, 0x0000010Cu, encode_mret());
}

void load_interrupt_program(SplitMemoryModel* mem) {
    write_imem_word(mem, 0x00000000u, encode_i_type(static_cast<std::int32_t>(kMtvecBase), 0u, 0x0u, 1u, 0x13u));
    write_imem_word(mem, 0x00000004u, encode_csr(0x305u, 1u, 0x1u, 0u));
    write_imem_word(mem, 0x00000008u, encode_i_type(-2048, 0u, 0x0u, 2u, 0x13u));
    write_imem_word(mem, 0x0000000Cu, encode_csr(0x304u, 2u, 0x1u, 0u));
    write_imem_word(mem, 0x00000010u, encode_csr(0x300u, 8u, 0x6u, 0u));
    write_imem_word(mem, 0x00000014u, encode_i_type(1, 0u, 0x0u, 3u, 0x13u));
    write_imem_word(mem, 0x00000018u, encode_i_type(2, 0u, 0x0u, 4u, 0x13u));

    write_imem_word(mem, 0x00000100u, encode_mret());
}

void test_counter_snapshot_and_time_reads() {
    constexpr std::uint64_t kTimeValue = 0x123456789ABCDEF0ull;

    Vtb_phase9_top dut;
    SplitMemoryModel mem(4096u, 4096u);
    load_snapshot_program(&mem);
    reset_dut(&dut, &mem, kTimeValue);

    bool frozen_seen = false;
    std::uint64_t frozen_cycle = 0ull;
    std::uint64_t frozen_instret = 0ull;
    bool done = false;

    for (unsigned cycle = 0; cycle < 128u; ++cycle) {
        settle_dut(&dut, &mem, kTimeValue, false, false, false);
        Snapshot snapshot = capture(dut);

        if (!frozen_seen && (snapshot.mcountinhibit == 0x00000005u)) {
            frozen_seen = true;
            frozen_cycle = snapshot.cycle;
            frozen_instret = snapshot.instret;
            check(snapshot.time_sample == kTimeValue, "time sample should mirror stable time_i");
            check(frozen_instret == 2ull, "instret should freeze at two committed instructions");
        }

        if (frozen_seen) {
            check(snapshot.cycle == frozen_cycle, "cycle should stay frozen after CY inhibit");
            check(snapshot.instret == frozen_instret, "instret should stay frozen after IR inhibit");
        }

        if (snapshot.commit_valid) {
            switch (snapshot.commit_pc) {
                case 0x00000008u: {
                    expect_commit(snapshot, 0x00000008u, 10u, 0x00000005u,
                                  "mcountinhibit readback");
                    break;
                }

                case 0x0000000Cu: {
                    expect_commit(snapshot, 0x0000000Cu, 11u, high32(frozen_cycle),
                                  "cycleh first read");
                    break;
                }

                case 0x00000010u: {
                    expect_commit(snapshot, 0x00000010u, 12u, low32(frozen_cycle),
                                  "cycle low read");
                    break;
                }

                case 0x00000014u: {
                    expect_commit(snapshot, 0x00000014u, 13u, high32(frozen_cycle),
                                  "cycleh second read");
                    break;
                }

                case 0x00000018u: {
                    expect_commit(snapshot, 0x00000018u, 14u, high32(kTimeValue),
                                  "timeh first read");
                    break;
                }

                case 0x0000001Cu: {
                    expect_commit(snapshot, 0x0000001Cu, 15u, low32(kTimeValue),
                                  "time low read");
                    break;
                }

                case 0x00000020u: {
                    expect_commit(snapshot, 0x00000020u, 16u, high32(kTimeValue),
                                  "timeh second read");
                    break;
                }

                case 0x00000024u: {
                    expect_commit(snapshot, 0x00000024u, 17u, high32(frozen_instret),
                                  "instreth first read");
                    break;
                }

                case 0x00000028u: {
                    expect_commit(snapshot, 0x00000028u, 18u, low32(frozen_instret),
                                  "instret low read");
                    break;
                }

                case 0x0000002Cu: {
                    expect_commit(snapshot, 0x0000002Cu, 19u, high32(frozen_instret),
                                  "instreth second read");
                    done = true;
                    break;
                }

                default: {
                    break;
                }
            }
        }

        tick(&dut);

        if (done) {
            return;
        }
    }

    throw std::runtime_error("counter snapshot scenario timed out");
}

void test_time_tracking_ignores_inhibit() {
    Vtb_phase9_top dut;
    SplitMemoryModel mem(4096u, 4096u);
    load_simple_inhibit_program(&mem, 5u);
    reset_dut(&dut, &mem, 0ull);

    bool inhibit_seen = false;
    std::uint64_t frozen_cycle = 0ull;
    std::uint64_t frozen_instret = 0ull;

    for (unsigned cycle = 0; cycle < 32u; ++cycle) {
        settle_dut(&dut, &mem, 0ull, false, false, false);
        Snapshot snapshot = capture(dut);
        if (snapshot.mcountinhibit == 0x00000005u) {
            inhibit_seen = true;
            frozen_cycle = snapshot.cycle;
            frozen_instret = snapshot.instret;
            break;
        }
        tick(&dut);
    }

    check(inhibit_seen, "mcountinhibit=5 should become visible");

    std::array<std::uint64_t, 3u> time_values = {
        0x0000000000000010ull,
        0x0000000000000020ull,
        0x0000000100000010ull
    };

    for (std::uint64_t time_value : time_values) {
        settle_dut(&dut, &mem, time_value, false, false, false);
        tick(&dut);
        settle_dut(&dut, &mem, time_value, false, false, false);
        Snapshot snapshot = capture(dut);
        check(snapshot.time_sample == time_value, "time sample should follow time_i");
        check(snapshot.cycle == frozen_cycle, "cycle must remain inhibited while time changes");
        check(snapshot.instret == frozen_instret, "instret must remain inhibited while time changes");
    }
}

void test_ro_counter_illegal_writes() {
    constexpr std::array<std::uint32_t, 6u> kReadonlyCsrs = {
        0xC00u, 0xC01u, 0xC02u, 0xC80u, 0xC81u, 0xC82u
    };

    for (std::uint32_t csr_addr : kReadonlyCsrs) {
        Vtb_phase9_top dut;
        SplitMemoryModel mem(4096u, 4096u);
        load_ro_illegal_program(&mem, csr_addr);
        reset_dut(&dut, &mem, 0ull);

        bool trap_seen = false;
        std::uint32_t illegal_instr = encode_csr(csr_addr, 1u, 0x5u, 0u);

        for (unsigned cycle = 0; cycle < 32u; ++cycle) {
            settle_dut(&dut, &mem, 0ull, false, false, false);
            Snapshot snapshot = capture(dut);

            if (snapshot.trap_taken) {
                trap_seen = true;
                check(!snapshot.commit_valid, "illegal counter write must not commit");
                check(snapshot.trap_mcause == kTrapIllegalInstr, "illegal counter write cause mismatch");
                tick(&dut);
                settle_dut(&dut, &mem, 0ull, false, false, false);
                Snapshot post_trap = capture(dut);
                check(post_trap.mepc == 0x00000004u, "illegal counter write mepc mismatch");
                check(post_trap.mcause == kTrapIllegalInstr, "illegal counter write mcause mismatch");
                check(post_trap.mtval == illegal_instr, "illegal counter write mtval mismatch");
                check(post_trap.instret == 1ull, "faulting counter write must not increment instret");
                break;
            }

            tick(&dut);
        }

        if (!trap_seen) {
            std::ostringstream oss;
            oss << "read-only CSR write trap not observed for CSR " << hex32(csr_addr);
            throw std::runtime_error(oss.str());
        }
    }
}

void test_cycle_stall_progress() {
    Vtb_phase9_top dut;
    SplitMemoryModel mem(4096u, 4096u);
    load_stall_program(&mem);
    write_dmem_word(&mem, kDataBase, 0x11223344u);
    mem.set_dmem_delay(kDataBase, 3u);
    reset_dut(&dut, &mem, 0ull);

    bool wait_seen = false;
    bool checked_wait_increment = false;
    std::uint64_t previous_wait_cycle = 0ull;

    for (unsigned cycle = 0; cycle < 64u; ++cycle) {
        settle_dut(&dut, &mem, 0ull, false, false, false);
        Snapshot snapshot = capture(dut);

        if (snapshot.dmem_wait) {
            if (!wait_seen) {
                wait_seen = true;
                previous_wait_cycle = snapshot.cycle;
            } else {
                check(snapshot.cycle == (previous_wait_cycle + 1ull),
                      "cycle should increment during DMEM stall");
                previous_wait_cycle = snapshot.cycle;
                checked_wait_increment = true;
            }
        }

        if (snapshot.commit_valid && (snapshot.commit_pc == 0x00000008u)) {
            check(wait_seen, "DMEM wait should have been observed before load completes");
            check(checked_wait_increment, "cycle increment during stall was not observed");
            return;
        }

        tick(&dut);
    }

    throw std::runtime_error("cycle stall scenario timed out");
}

void test_cycle_inhibit() {
    Vtb_phase9_top dut;
    SplitMemoryModel mem(4096u, 4096u);
    load_simple_inhibit_program(&mem, 1u);
    reset_dut(&dut, &mem, 0ull);

    bool inhibit_seen = false;
    std::uint64_t frozen_cycle = 0ull;

    for (unsigned cycle = 0; cycle < 32u; ++cycle) {
        settle_dut(&dut, &mem, 0ull, false, false, false);
        Snapshot snapshot = capture(dut);

        if ((snapshot.mcountinhibit == 0x00000001u) && !inhibit_seen) {
            inhibit_seen = true;
            frozen_cycle = snapshot.cycle;
        }

        if (inhibit_seen) {
            check(snapshot.cycle == frozen_cycle, "cycle must stop once CY inhibit is active");
        }

        if (snapshot.commit_valid && (snapshot.commit_pc == 0x00000008u)) {
            check(inhibit_seen, "CY inhibit should activate before the trailing ADDI");
            tick(&dut);
            settle_dut(&dut, &mem, 0ull, false, false, false);
            Snapshot final_snapshot = capture(dut);
            check(final_snapshot.cycle == frozen_cycle, "cycle must remain frozen after later commits");
            return;
        }

        tick(&dut);
    }

    throw std::runtime_error("cycle inhibit scenario timed out");
}

void test_instret_inhibit() {
    Vtb_phase9_top dut;
    SplitMemoryModel mem(4096u, 4096u);
    load_ir_inhibit_program(&mem);
    reset_dut(&dut, &mem, 0ull);

    for (unsigned cycle = 0; cycle < 64u; ++cycle) {
        settle_dut(&dut, &mem, 0ull, false, false, false);
        Snapshot snapshot = capture(dut);

        if (snapshot.commit_valid && (snapshot.commit_pc == 0x0000000Cu)) {
            expect_commit(snapshot, 0x0000000Cu, 3u, 2u, "instret read after IR inhibit");
            check(snapshot.instret == 2ull, "instret should already be frozen before readback");
            tick(&dut);
            settle_dut(&dut, &mem, 0ull, false, false, false);
            Snapshot final_snapshot = capture(dut);
            check(final_snapshot.instret == 2ull, "instret must remain frozen after readback");
            return;
        }

        tick(&dut);
    }

    throw std::runtime_error("instret inhibit scenario timed out");
}

void test_fault_and_mret_instret_behavior() {
    Vtb_phase9_top dut;
    SplitMemoryModel mem(4096u, 4096u);
    load_ecall_mret_program(&mem);
    reset_dut(&dut, &mem, 0ull);

    bool trap_seen = false;
    bool mret_commit_seen = false;

    for (unsigned cycle = 0; cycle < 128u; ++cycle) {
        settle_dut(&dut, &mem, 0ull, false, false, false);
        Snapshot snapshot = capture(dut);

        if (snapshot.trap_taken && (snapshot.trap_mcause == kTrapEcallMmode)) {
            trap_seen = true;
            check(!snapshot.commit_valid, "ECALL trap must not commit");
            check(snapshot.instret == 2ull, "faulting ECALL must not increment instret");
            tick(&dut);
            settle_dut(&dut, &mem, 0ull, false, false, false);
            Snapshot post_trap = capture(dut);
            check(post_trap.mepc == 0x00000008u, "ECALL mepc mismatch");
            check(post_trap.mcause == kTrapEcallMmode, "ECALL mcause mismatch");
            check(post_trap.mtval == 0u, "ECALL mtval must be zero");
            continue;
        }

        if (snapshot.commit_valid && (snapshot.commit_pc == 0x0000010Cu)) {
            mret_commit_seen = true;
            check(snapshot.instret == 5ull, "instret before MRET commit mismatch");
            tick(&dut);
            settle_dut(&dut, &mem, 0ull, false, false, false);
            Snapshot post_mret = capture(dut);
            check(post_mret.instret == 6ull, "successful MRET must increment instret");
            continue;
        }

        if (snapshot.commit_valid && (snapshot.commit_pc == 0x0000000Cu)) {
            check(trap_seen, "ECALL trap should occur before returning to normal code");
            check(mret_commit_seen, "MRET commit should occur before resumed ADDI");
            tick(&dut);
            settle_dut(&dut, &mem, 0ull, false, false, false);
            Snapshot final_snapshot = capture(dut);
            check(final_snapshot.instret == 7ull, "final instret after ECALL/MRET flow mismatch");
            return;
        }

        tick(&dut);
    }

    throw std::runtime_error("ECALL/MRET instret scenario timed out");
}

void test_interrupt_boundary_instret_behavior() {
    Vtb_phase9_top dut;
    SplitMemoryModel mem(4096u, 4096u);
    load_interrupt_program(&mem);
    mem.set_imem_delay(0x00000018u, 2u);
    reset_dut(&dut, &mem, 0ull);

    bool ext_irq = false;
    bool interrupt_seen = false;
    bool mret_seen = false;

    for (unsigned cycle = 0; cycle < 128u; ++cycle) {
        settle_dut(&dut, &mem, 0ull, ext_irq, false, false);
        Snapshot snapshot = capture(dut);

        if (!interrupt_seen && !ext_irq && snapshot.imem_wait && (snapshot.pc == 0x00000018u)) {
            ext_irq = true;
        }

        if (snapshot.trap_taken && (snapshot.trap_mcause == kTrapMExtIrq)) {
            interrupt_seen = true;
            ext_irq = false;
            check(!snapshot.commit_valid, "interrupt entry must not commit an instruction");
            check(snapshot.instret == 6ull, "interrupt entry must not add to instret");
            tick(&dut);
            settle_dut(&dut, &mem, 0ull, ext_irq, false, false);
            Snapshot post_irq = capture(dut);
            check(post_irq.mepc == 0x00000018u, "interrupt mepc must record next architectural PC");
            check(post_irq.mcause == kTrapMExtIrq, "interrupt mcause mismatch");
            check(post_irq.mtval == 0u, "interrupt mtval must be zero");
            continue;
        }

        if (snapshot.commit_valid && (snapshot.commit_pc == 0x00000100u)) {
            mret_seen = true;
            check(snapshot.instret == 6ull, "instret before interrupt MRET commit mismatch");
            tick(&dut);
            settle_dut(&dut, &mem, 0ull, ext_irq, false, false);
            Snapshot post_mret = capture(dut);
            check(post_mret.instret == 7ull, "interrupt-return MRET must increment instret");
            continue;
        }

        if (snapshot.commit_valid && (snapshot.commit_pc == 0x00000018u)) {
            check(interrupt_seen, "interrupt trap should occur before resumed ADDI");
            check(mret_seen, "interrupt handler must execute MRET before resumed ADDI");
            tick(&dut);
            settle_dut(&dut, &mem, 0ull, false, false, false);
            Snapshot final_snapshot = capture(dut);
            check(final_snapshot.instret == 8ull, "interrupt flow final instret mismatch");
            return;
        }

        tick(&dut);
    }

    throw std::runtime_error("interrupt instret scenario timed out");
}

}  // namespace

int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);

    try {
        test_counter_snapshot_and_time_reads();
        test_time_tracking_ignores_inhibit();
        test_ro_counter_illegal_writes();
        test_cycle_stall_progress();
        test_cycle_inhibit();
        test_instret_inhibit();
        test_fault_and_mret_instret_behavior();
        test_interrupt_boundary_instret_behavior();
        std::cout << "PASS: phase9 Zicntr directed test" << std::endl;
        return EXIT_SUCCESS;
    } catch (const std::exception& ex) {
        std::cerr << "FAIL: " << ex.what() << std::endl;
        return EXIT_FAILURE;
    }
}
