#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <stdexcept>

#include "Vtb_phase3_top.h"
#include "verilated.h"

namespace {

constexpr std::uint32_t kDataBase = 0x00000100u;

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

struct DmemModel {
    std::array<std::uint8_t, 512> mem{};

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

void eval_mem_handshake(Vtb_phase3_top* dut, DmemModel* mem, bool ready, bool err) {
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

void tick(Vtb_phase3_top* dut, DmemModel* mem, bool ready, bool err) {
    dut->clk = 0;
    eval_mem_handshake(dut, mem, ready, err);

    dut->clk = 1;
    eval_mem_handshake(dut, mem, ready, err);

    dut->clk = 0;
    eval_mem_handshake(dut, mem, ready, err);
}

void reset_dut(Vtb_phase3_top* dut, DmemModel* mem) {
    dut->clk = 0;
    dut->rst_n = 0;
    dut->instr_i = 0u;
    dut->dmem_ready_i = 0;
    dut->dmem_rdata_i = 0u;
    dut->dmem_err_i = 0;
    dut->eval();

    tick(dut, mem, false, false);

    dut->rst_n = 1;
    eval_mem_handshake(dut, mem, false, false);
}

void execute_immediate(Vtb_phase3_top* dut, DmemModel* mem, std::uint32_t instr) {
    dut->instr_i = instr;
    eval_mem_handshake(dut, mem, false, false);
    check(dut->mem_valid_o == 0, "ADDI setup must not become memory op");
    tick(dut, mem, false, false);
}

void start_mem_instr(Vtb_phase3_top* dut, DmemModel* mem, std::uint32_t instr) {
    dut->instr_i = instr;
    eval_mem_handshake(dut, mem, false, false);
}

void finish_mem_instr(Vtb_phase3_top* dut, DmemModel* mem, bool err) {
    tick(dut, mem, true, err);
}

}  // namespace

int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);

    try {
        Vtb_phase3_top dut;
        DmemModel mem;

        mem.mem[kDataBase + 0u] = 0x80u;
        mem.mem[kDataBase + 1u] = 0x7Fu;
        mem.mem[kDataBase + 2u] = 0xCDu;
        mem.mem[kDataBase + 3u] = 0xABu;
        mem.mem[kDataBase + 4u] = 0x44u;
        mem.mem[kDataBase + 5u] = 0x33u;
        mem.mem[kDataBase + 6u] = 0x22u;
        mem.mem[kDataBase + 7u] = 0x11u;

        reset_dut(&dut, &mem);

        execute_immediate(&dut, &mem, encode_i_type(static_cast<std::int32_t>(kDataBase), 0u, 0x0u, 1u, 0x13u));
        check(dut.pc_o == 0x00000004u, "PC should advance after base register setup");

        start_mem_instr(&dut, &mem, encode_i_type(0, 1u, 0x0u, 2u, 0x03u));
        check(dut.dmem_req_o == 1, "LB must issue a DMEM request");
        check(dut.dmem_wen_o == 0, "LB must be a read");
        check(dut.dmem_addr_o == kDataBase, "LB address mismatch");
        finish_mem_instr(&dut, &mem, false);
        check(dut.commit_valid_o == 1, "LB should commit on successful response");
        check(dut.commit_rd_we_o == 1, "LB should write back");
        check(dut.commit_rd_idx_o == 2u, "LB rd mismatch");
        check(dut.commit_rd_data_o == 0xFFFFFF80u, "LB sign-extension mismatch");

        start_mem_instr(&dut, &mem, encode_i_type(0, 1u, 0x4u, 3u, 0x03u));
        finish_mem_instr(&dut, &mem, false);
        check(dut.commit_rd_data_o == 0x00000080u, "LBU zero-extension mismatch");

        start_mem_instr(&dut, &mem, encode_i_type(2, 1u, 0x1u, 4u, 0x03u));
        finish_mem_instr(&dut, &mem, false);
        check(dut.commit_rd_data_o == 0xFFFFABCDu, "LH sign-extension mismatch");

        start_mem_instr(&dut, &mem, encode_i_type(2, 1u, 0x5u, 5u, 0x03u));
        finish_mem_instr(&dut, &mem, false);
        check(dut.commit_rd_data_o == 0x0000ABCDu, "LHU zero-extension mismatch");

        start_mem_instr(&dut, &mem, encode_i_type(4, 1u, 0x2u, 6u, 0x03u));
        finish_mem_instr(&dut, &mem, false);
        check(dut.commit_rd_data_o == 0x11223344u, "LW result mismatch");

        execute_immediate(&dut, &mem, encode_i_type(0x055, 0u, 0x0u, 10u, 0x13u));
        start_mem_instr(&dut, &mem, encode_s_type(1, 10u, 1u, 0x0u, 0x23u));
        check(dut.dmem_wen_o == 1, "SB must be a write");
        check(dut.dmem_wmask_o == 0x2u, "SB byte mask mismatch");
        check(dut.dmem_wdata_o == 0x00005500u, "SB write data lane placement mismatch");
        finish_mem_instr(&dut, &mem, false);
        check(mem.mem[kDataBase + 1u] == 0x55u, "SB memory update mismatch");
        check(dut.commit_rd_we_o == 0, "Store must not write back");

        execute_immediate(&dut, &mem, encode_i_type(0x266, 0u, 0x0u, 11u, 0x13u));
        start_mem_instr(&dut, &mem, encode_s_type(2, 11u, 1u, 0x1u, 0x23u));
        check(dut.dmem_wmask_o == 0xCu, "SH byte mask mismatch");
        check(dut.dmem_wdata_o == 0x02660000u, "SH write data lane placement mismatch");
        finish_mem_instr(&dut, &mem, false);
        check(mem.mem[kDataBase + 2u] == 0x66u, "SH low byte update mismatch");
        check(mem.mem[kDataBase + 3u] == 0x02u, "SH high byte update mismatch");

        execute_immediate(&dut, &mem, encode_i_type(0x077, 0u, 0x0u, 12u, 0x13u));
        start_mem_instr(&dut, &mem, encode_s_type(4, 12u, 1u, 0x2u, 0x23u));
        check(dut.dmem_wmask_o == 0xFu, "SW byte mask mismatch");
        finish_mem_instr(&dut, &mem, false);
        check(mem.read_word(kDataBase + 4u) == 0x00000077u, "SW little-endian update mismatch");

        std::uint32_t stalled_pc = dut.pc_o;
        start_mem_instr(&dut, &mem, encode_i_type(0, 1u, 0x2u, 13u, 0x03u));
        check(dut.lsu_stall_o == 1, "Load with dmem_ready=0 must stall");
        check(dut.dmem_req_o == 1, "Stalled load must keep request asserted");
        check(dut.pc_o == stalled_pc, "PC before stalled load mismatch");
        tick(&dut, &mem, false, false);
        check(dut.pc_o == stalled_pc, "PC must hold while load stalls");
        check(dut.lsu_stall_o == 1, "Load stall must persist while ready stays low");
        finish_mem_instr(&dut, &mem, false);
        check(dut.commit_valid_o == 1, "Stalled load should commit once ready arrives");

        start_mem_instr(&dut, &mem, encode_i_type(1, 1u, 0x1u, 14u, 0x03u));
        check(dut.load_addr_misaligned_o == 1, "Misaligned LH must be flagged");
        check(dut.dmem_req_o == 0, "Misaligned load must not issue DMEM request");
        check(dut.fault_addr_o == (kDataBase + 1u), "Misaligned load fault address mismatch");
        tick(&dut, &mem, false, false);
        check(dut.commit_valid_o == 0, "Misaligned load must not commit");

        start_mem_instr(&dut, &mem, encode_s_type(2, 12u, 1u, 0x2u, 0x23u));
        check(dut.store_addr_misaligned_o == 1, "Misaligned SW must be flagged");
        check(dut.dmem_req_o == 0, "Misaligned store must not issue DMEM request");
        check(dut.fault_addr_o == (kDataBase + 2u), "Misaligned store fault address mismatch");
        tick(&dut, &mem, false, false);
        check(dut.commit_valid_o == 0, "Misaligned store must not commit");

        start_mem_instr(&dut, &mem, encode_i_type(0, 1u, 0x0u, 0u, 0x03u));
        check(dut.dmem_req_o == 1, "rd=x0 load must still issue memory request");
        finish_mem_instr(&dut, &mem, false);
        check(dut.commit_valid_o == 1, "rd=x0 load should still commit architecturally");
        check(dut.commit_rd_we_o == 0, "rd=x0 load must suppress write-back");

        start_mem_instr(&dut, &mem, encode_i_type(0, 1u, 0x2u, 15u, 0x03u));
        finish_mem_instr(&dut, &mem, true);
        check(dut.load_access_fault_o == 1, "Load access fault must be reported");
        check(dut.commit_valid_o == 0, "Load access fault must not commit");
        check(dut.commit_rd_we_o == 0, "Load access fault must not write back");
        check(dut.fault_addr_o == kDataBase, "Load access fault address mismatch");

        start_mem_instr(&dut, &mem, encode_i_type(0, 1u, 0x0u, 0u, 0x03u));
        finish_mem_instr(&dut, &mem, true);
        check(dut.dmem_req_o == 1, "rd=x0 faulting load must still issue request");
        check(dut.load_access_fault_o == 1, "rd=x0 faulting load must still report fault");
        check(dut.commit_valid_o == 0, "rd=x0 faulting load must not commit");

        start_mem_instr(&dut, &mem, encode_s_type(4, 12u, 1u, 0x2u, 0x23u));
        finish_mem_instr(&dut, &mem, true);
        check(dut.store_access_fault_o == 1, "Store access fault must be reported");
        check(dut.commit_valid_o == 0, "Store access fault must not commit");
        check(dut.commit_rd_we_o == 0, "Store access fault must not write back");

        std::cout << "PASS: phase3 LSU directed test" << std::endl;
        return EXIT_SUCCESS;
    } catch (const std::exception& ex) {
        std::cerr << "FAIL: " << ex.what() << std::endl;
        return EXIT_FAILURE;
    }
}
