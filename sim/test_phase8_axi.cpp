#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <vector>

#include "Vtb_phase8_top.h"
#include "Vtb_phase8_top_core_top.h"
#include "axi_mem_model.h"
#include "mem_model.h"
#include "verilated.h"

namespace {

constexpr std::uint32_t kMtvecBase = 0x00000100u;
constexpr std::uint32_t kDataBase = 0x00000200u;
constexpr std::uint32_t kPhase7EndPc = 0x00000074u;
constexpr std::uint32_t kFaultEndPc = 0x0000002Cu;

struct ArchEvent {
    bool commit_valid;
    std::uint32_t commit_pc;
    std::uint32_t commit_instr;
    bool commit_rd_we;
    std::uint8_t commit_rd_idx;
    std::uint32_t commit_rd_data;
    bool trap_taken;
    std::uint32_t trap_mcause;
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

bool operator==(const ArchEvent& lhs, const ArchEvent& rhs) {
    return (lhs.commit_valid == rhs.commit_valid) &&
           (lhs.commit_pc == rhs.commit_pc) &&
           (lhs.commit_instr == rhs.commit_instr) &&
           (lhs.commit_rd_we == rhs.commit_rd_we) &&
           (lhs.commit_rd_idx == rhs.commit_rd_idx) &&
           (lhs.commit_rd_data == rhs.commit_rd_data) &&
           (lhs.trap_taken == rhs.trap_taken) &&
           (lhs.trap_mcause == rhs.trap_mcause);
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

void write_imem_word(SplitMemoryModel* mem, std::uint32_t addr, std::uint32_t data) {
    mem->write_imem_word(addr, data);
}

void write_imem_word(AxiMemoryModel* mem, std::uint32_t addr, std::uint32_t data) {
    mem->write_word(addr, data);
}

template <typename TMem>
void load_phase7_program(TMem* mem) {
    write_imem_word(mem, 0x00000000u, encode_i_type(static_cast<std::int32_t>(kMtvecBase), 0u, 0x0u, 1u, 0x13u));
    write_imem_word(mem, 0x00000004u, encode_csr(0x305u, 1u, 0x1u, 0u));
    write_imem_word(mem, 0x00000008u, encode_i_type(static_cast<std::int32_t>(kDataBase), 0u, 0x0u, 2u, 0x13u));
    write_imem_word(mem, 0x0000000Cu, encode_i_type(5, 0u, 0x0u, 3u, 0x13u));
    write_imem_word(mem, 0x00000010u, encode_i_type(6, 0u, 0x0u, 4u, 0x13u));
    write_imem_word(mem, 0x00000014u, encode_r_type(0x00u, 4u, 3u, 0x0u, 5u, 0x33u));
    write_imem_word(mem, 0x00000018u, encode_s_type(0, 5u, 2u, 0x2u, 0x23u));
    write_imem_word(mem, 0x0000001Cu, encode_i_type(0, 2u, 0x2u, 6u, 0x03u));
    write_imem_word(mem, 0x00000020u, encode_b_type(8, 6u, 5u, 0x0u, 0x63u));
    write_imem_word(mem, 0x00000024u, encode_i_type(1, 0u, 0x0u, 7u, 0x13u));
    write_imem_word(mem, 0x00000028u, encode_j_type(8, 8u, 0x6Fu));
    write_imem_word(mem, 0x0000002Cu, encode_i_type(2, 0u, 0x0u, 9u, 0x13u));
    write_imem_word(mem, 0x00000030u, encode_i_type(0x880, 0u, 0x0u, 11u, 0x13u));
    write_imem_word(mem, 0x00000034u, encode_csr(0x304u, 11u, 0x1u, 0u));
    write_imem_word(mem, 0x00000038u, encode_csr(0x300u, 8u, 0x6u, 0u));
    write_imem_word(mem, 0x0000003Cu, encode_i_type(1, 0u, 0x0u, 12u, 0x13u));
    write_imem_word(mem, 0x00000040u, encode_i_type(2, 0u, 0x0u, 13u, 0x13u));
    write_imem_word(mem, 0x00000044u, 0x00100073u);
    write_imem_word(mem, 0x00000048u, 0x00000073u);
    write_imem_word(mem, 0x0000004Cu, 0xFFFFFFFFu);
    write_imem_word(mem, 0x00000050u, encode_i_type(3, 0u, 0x0u, 14u, 0x13u));
    write_imem_word(mem, 0x00000054u, encode_i_type(4, 0u, 0x0u, 15u, 0x13u));
    write_imem_word(mem, 0x00000058u, encode_i_type(5, 0u, 0x0u, 16u, 0x13u));
    write_imem_word(mem, 0x0000005Cu, encode_s_type(4, 16u, 2u, 0x2u, 0x23u));
    write_imem_word(mem, 0x00000060u, encode_i_type(4, 2u, 0x2u, 17u, 0x03u));
    write_imem_word(mem, 0x00000064u, encode_b_type(8, 17u, 16u, 0x0u, 0x63u));
    write_imem_word(mem, 0x00000068u, encode_i_type(9, 0u, 0x0u, 18u, 0x13u));
    write_imem_word(mem, 0x0000006Cu, encode_i_type(7, 0u, 0x0u, 19u, 0x13u));
    write_imem_word(mem, 0x00000070u, encode_i_type(0, 0u, 0x0u, 20u, 0x13u));

    write_imem_word(mem, 0x00000100u, encode_csr(0x342u, 0u, 0x2u, 20u));
    write_imem_word(mem, 0x00000104u, encode_i_type(31, 0u, 0x0u, 22u, 0x13u));
    write_imem_word(mem, 0x00000108u, encode_r_type(0x00u, 22u, 20u, 0x5u, 23u, 0x33u));
    write_imem_word(mem, 0x0000010Cu, encode_b_type(8, 0u, 23u, 0x0u, 0x63u));
    write_imem_word(mem, 0x00000110u, 0x30200073u);
    write_imem_word(mem, 0x00000114u, encode_csr(0x341u, 0u, 0x2u, 21u));
    write_imem_word(mem, 0x00000118u, encode_i_type(4, 21u, 0x0u, 21u, 0x13u));
    write_imem_word(mem, 0x0000011Cu, encode_csr(0x341u, 21u, 0x1u, 0u));
    write_imem_word(mem, 0x00000120u, 0x30200073u);
}

template <typename TMem>
void load_fault_program(TMem* mem) {
    write_imem_word(mem, 0x00000000u, encode_i_type(static_cast<std::int32_t>(kMtvecBase), 0u, 0x0u, 1u, 0x13u));
    write_imem_word(mem, 0x00000004u, encode_csr(0x305u, 1u, 0x1u, 0u));
    write_imem_word(mem, 0x00000008u, encode_i_type(static_cast<std::int32_t>(kDataBase), 0u, 0x0u, 2u, 0x13u));
    write_imem_word(mem, 0x0000000Cu, encode_i_type(0, 2u, 0x2u, 3u, 0x03u));
    write_imem_word(mem, 0x00000010u, encode_i_type(1, 0u, 0x0u, 4u, 0x13u));
    write_imem_word(mem, 0x00000014u, encode_s_type(4, 4u, 2u, 0x2u, 0x23u));
    write_imem_word(mem, 0x00000018u, encode_i_type(2, 0u, 0x0u, 5u, 0x13u));
    write_imem_word(mem, 0x0000001Cu, encode_i_type(3, 0u, 0x0u, 6u, 0x13u));
    write_imem_word(mem, 0x00000020u, encode_i_type(4, 0u, 0x0u, 7u, 0x13u));
    write_imem_word(mem, 0x00000024u, encode_i_type(5, 0u, 0x0u, 8u, 0x13u));
    write_imem_word(mem, 0x00000028u, encode_i_type(0, 0u, 0x0u, 9u, 0x13u));

    write_imem_word(mem, 0x00000100u, encode_csr(0x341u, 0u, 0x2u, 10u));
    write_imem_word(mem, 0x00000104u, encode_i_type(4, 10u, 0x0u, 10u, 0x13u));
    write_imem_word(mem, 0x00000108u, encode_csr(0x341u, 10u, 0x1u, 0u));
    write_imem_word(mem, 0x0000010Cu, 0x30200073u);
}

void settle_wrapper(Vtb_phase8_top* dut, SplitMemoryModel* local_mem,
                    AxiMemoryModel* axi_imem, AxiMemoryModel* axi_dmem,
                    bool ext_irq, bool timer_irq, bool soft_irq,
                    bool freeze_local, bool freeze_axi) {
    dut->ext_irq_i = ext_irq ? 1 : 0;
    dut->timer_irq_i = timer_irq ? 1 : 0;
    dut->soft_irq_i = soft_irq ? 1 : 0;
    dut->time_i = 0ull;
    dut->eval();

    if (freeze_local) {
        dut->local_imem_ready_i = 0;
        dut->local_imem_rdata_i = 0u;
        dut->local_imem_err_i = 0;
    } else {
        MemResponse local_imem = local_mem->step_imem(dut->local_imem_req_o != 0, dut->local_imem_addr_o);
        dut->local_imem_ready_i = local_imem.ready ? 1 : 0;
        dut->local_imem_rdata_i = local_imem.rdata;
        dut->local_imem_err_i = local_imem.err ? 1 : 0;
    }
    dut->eval();

    if (freeze_local) {
        dut->local_dmem_ready_i = 0;
        dut->local_dmem_rdata_i = 0u;
        dut->local_dmem_err_i = 0;
    } else {
        MemResponse local_dmem = local_mem->step_dmem(dut->local_dmem_req_o != 0, dut->local_dmem_wen_o != 0,
                                                      dut->local_dmem_addr_o, dut->local_dmem_wdata_o,
                                                      static_cast<std::uint8_t>(dut->local_dmem_wmask_o));
        dut->local_dmem_ready_i = local_dmem.ready ? 1 : 0;
        dut->local_dmem_rdata_i = local_dmem.rdata;
        dut->local_dmem_err_i = local_dmem.err ? 1 : 0;
    }

    if (freeze_axi) {
        dut->imem_axi_awready_i = 0;
        dut->imem_axi_wready_i = 0;
        dut->imem_axi_bvalid_i = 0;
        dut->imem_axi_bresp_i = 0u;
        dut->imem_axi_arready_i = 0;
        dut->imem_axi_rvalid_i = 0;
        dut->imem_axi_rdata_i = 0u;
        dut->imem_axi_rresp_i = 0u;
        dut->imem_axi_rlast_i = 0;
        dut->dmem_axi_awready_i = 0;
        dut->dmem_axi_wready_i = 0;
        dut->dmem_axi_bvalid_i = 0;
        dut->dmem_axi_bresp_i = 0u;
        dut->dmem_axi_arready_i = 0;
        dut->dmem_axi_rvalid_i = 0;
        dut->dmem_axi_rdata_i = 0u;
        dut->dmem_axi_rresp_i = 0u;
        dut->dmem_axi_rlast_i = 0;
    } else {
        AxiMemOutputs axi_imem_out = axi_imem->step(
            dut->imem_axi_awvalid_o != 0, dut->imem_axi_awaddr_o, static_cast<std::uint8_t>(dut->imem_axi_awlen_o),
            static_cast<std::uint8_t>(dut->imem_axi_awsize_o), static_cast<std::uint8_t>(dut->imem_axi_awburst_o),
            dut->imem_axi_wvalid_o != 0, dut->imem_axi_wdata_o, static_cast<std::uint8_t>(dut->imem_axi_wstrb_o),
            dut->imem_axi_wlast_o != 0, dut->imem_axi_bready_o != 0, dut->imem_axi_arvalid_o != 0,
            dut->imem_axi_araddr_o, static_cast<std::uint8_t>(dut->imem_axi_arlen_o),
            static_cast<std::uint8_t>(dut->imem_axi_arsize_o), static_cast<std::uint8_t>(dut->imem_axi_arburst_o),
            dut->imem_axi_rready_o != 0);
        AxiMemOutputs axi_dmem_out = axi_dmem->step(
            dut->dmem_axi_awvalid_o != 0, dut->dmem_axi_awaddr_o, static_cast<std::uint8_t>(dut->dmem_axi_awlen_o),
            static_cast<std::uint8_t>(dut->dmem_axi_awsize_o), static_cast<std::uint8_t>(dut->dmem_axi_awburst_o),
            dut->dmem_axi_wvalid_o != 0, dut->dmem_axi_wdata_o, static_cast<std::uint8_t>(dut->dmem_axi_wstrb_o),
            dut->dmem_axi_wlast_o != 0, dut->dmem_axi_bready_o != 0, dut->dmem_axi_arvalid_o != 0,
            dut->dmem_axi_araddr_o, static_cast<std::uint8_t>(dut->dmem_axi_arlen_o),
            static_cast<std::uint8_t>(dut->dmem_axi_arsize_o), static_cast<std::uint8_t>(dut->dmem_axi_arburst_o),
            dut->dmem_axi_rready_o != 0);

        dut->imem_axi_awready_i = axi_imem_out.awready ? 1 : 0;
        dut->imem_axi_wready_i = axi_imem_out.wready ? 1 : 0;
        dut->imem_axi_bvalid_i = axi_imem_out.bvalid ? 1 : 0;
        dut->imem_axi_bresp_i = axi_imem_out.bresp;
        dut->imem_axi_arready_i = axi_imem_out.arready ? 1 : 0;
        dut->imem_axi_rvalid_i = axi_imem_out.rvalid ? 1 : 0;
        dut->imem_axi_rdata_i = axi_imem_out.rdata;
        dut->imem_axi_rresp_i = axi_imem_out.rresp;
        dut->imem_axi_rlast_i = axi_imem_out.rlast ? 1 : 0;

        dut->dmem_axi_awready_i = axi_dmem_out.awready ? 1 : 0;
        dut->dmem_axi_wready_i = axi_dmem_out.wready ? 1 : 0;
        dut->dmem_axi_bvalid_i = axi_dmem_out.bvalid ? 1 : 0;
        dut->dmem_axi_bresp_i = axi_dmem_out.bresp;
        dut->dmem_axi_arready_i = axi_dmem_out.arready ? 1 : 0;
        dut->dmem_axi_rvalid_i = axi_dmem_out.rvalid ? 1 : 0;
        dut->dmem_axi_rdata_i = axi_dmem_out.rdata;
        dut->dmem_axi_rresp_i = axi_dmem_out.rresp;
        dut->dmem_axi_rlast_i = axi_dmem_out.rlast ? 1 : 0;
    }
    dut->eval();
}

ArchEvent capture_local_event(const Vtb_phase8_top& dut) {
    ArchEvent event{};
    event.commit_valid = (dut.local_commit_valid_o != 0);
    event.commit_pc = dut.local_commit_pc_o;
    event.commit_instr = dut.local_commit_instr_o;
    event.commit_rd_we = (dut.local_commit_rd_we_o != 0);
    event.commit_rd_idx = static_cast<std::uint8_t>(dut.local_commit_rd_idx_o);
    event.commit_rd_data = dut.local_commit_rd_data_o;
    event.trap_taken = (dut.local_trap_taken_o != 0);
    event.trap_mcause = dut.local_trap_mcause_o;
    return event;
}

ArchEvent capture_axi_event(const Vtb_phase8_top& dut) {
    ArchEvent event{};
    event.commit_valid = (dut.axi_commit_valid_o != 0);
    event.commit_pc = dut.axi_commit_pc_o;
    event.commit_instr = dut.axi_commit_instr_o;
    event.commit_rd_we = (dut.axi_commit_rd_we_o != 0);
    event.commit_rd_idx = static_cast<std::uint8_t>(dut.axi_commit_rd_idx_o);
    event.commit_rd_data = dut.axi_commit_rd_data_o;
    event.trap_taken = (dut.axi_trap_taken_o != 0);
    event.trap_mcause = dut.axi_trap_mcause_o;
    return event;
}

bool event_valid(const ArchEvent& event) {
    return event.commit_valid || event.trap_taken;
}

void compare_event_vectors(const std::vector<ArchEvent>& local_events,
                           const std::vector<ArchEvent>& axi_events,
                           const char* tag) {
    if (local_events.size() != axi_events.size()) {
        std::ostringstream oss;
        oss << tag << ": event count mismatch local=" << local_events.size()
            << " axi=" << axi_events.size();
        throw std::runtime_error(oss.str());
    }

    for (std::size_t idx = 0; idx < local_events.size(); ++idx) {
        if (!(local_events[idx] == axi_events[idx])) {
            std::ostringstream oss;
            oss << tag << ": event mismatch at index " << idx;
            throw std::runtime_error(oss.str());
        }
    }
}

void compare_final_state(const Vtb_phase8_top& dut, const char* tag) {
    const Vtb_phase8_top_core_top* local_core = dut.__PVT__tb_phase8_top__DOT__u_local_core;
    const Vtb_phase8_top_core_top* axi_core = dut.__PVT__tb_phase8_top__DOT__u_axi_core__DOT__u_core;

    if (local_core->__PVT__u_ifu__DOT__pc_r != axi_core->__PVT__u_ifu__DOT__pc_r) {
        std::ostringstream oss;
        oss << tag << ": final PC mismatch";
        throw std::runtime_error(oss.str());
    }

    for (unsigned idx = 0; idx < 32u; ++idx) {
        if (local_core->__PVT__u_regfile__DOT__gpr_q[idx] !=
            axi_core->__PVT__u_regfile__DOT__gpr_q[idx]) {
            std::ostringstream oss;
            oss << tag << ": GPR mismatch at x" << idx;
            throw std::runtime_error(oss.str());
        }
    }

    check(local_core->__PVT__u_csr_trap__DOT__mstatus_r ==
          axi_core->__PVT__u_csr_trap__DOT__mstatus_r,
          "final mstatus mismatch");
    check(local_core->__PVT__u_csr_trap__DOT__mie_r ==
          axi_core->__PVT__u_csr_trap__DOT__mie_r,
          "final mie mismatch");
    check(local_core->__PVT__u_csr_trap__DOT__mtvec_r ==
          axi_core->__PVT__u_csr_trap__DOT__mtvec_r,
          "final mtvec mismatch");
    check(local_core->__PVT__u_csr_trap__DOT__mepc_r ==
          axi_core->__PVT__u_csr_trap__DOT__mepc_r,
          "final mepc mismatch");
    check(local_core->__PVT__u_csr_trap__DOT__mcause_r ==
          axi_core->__PVT__u_csr_trap__DOT__mcause_r,
          "final mcause mismatch");
    check(local_core->__PVT__u_csr_trap__DOT__mtval_r ==
          axi_core->__PVT__u_csr_trap__DOT__mtval_r,
          "final mtval mismatch");
    check(local_core->__PVT__u_csr_trap__DOT__mscratch_r ==
          axi_core->__PVT__u_csr_trap__DOT__mscratch_r,
          "final mscratch mismatch");
}

void compare_memory(const SplitMemoryModel& local_mem, const AxiMemoryModel& axi_mem,
                    std::uint32_t base_addr, std::uint32_t length, const char* tag) {
    for (std::uint32_t offset = 0; offset < length; ++offset) {
        std::uint32_t addr = base_addr + offset;
        if (local_mem.read_dmem_byte(addr) != axi_mem.read_byte(addr)) {
            std::ostringstream oss;
            oss << tag << ": memory mismatch at " << hex32(addr);
            throw std::runtime_error(oss.str());
        }
    }
}

void reset_dut(Vtb_phase8_top* dut, SplitMemoryModel* local_mem,
               AxiMemoryModel* axi_imem, AxiMemoryModel* axi_dmem) {
    dut->clk = 0;
    dut->rst_n = 0;
    dut->ext_irq_i = 0;
    dut->timer_irq_i = 0;
    dut->soft_irq_i = 0;
    dut->time_i = 0ull;
    dut->local_imem_ready_i = 0;
    dut->local_imem_rdata_i = 0u;
    dut->local_imem_err_i = 0;
    dut->local_dmem_ready_i = 0;
    dut->local_dmem_rdata_i = 0u;
    dut->local_dmem_err_i = 0;
    dut->imem_axi_awready_i = 0;
    dut->imem_axi_wready_i = 0;
    dut->imem_axi_bvalid_i = 0;
    dut->imem_axi_bresp_i = 0u;
    dut->imem_axi_arready_i = 0;
    dut->imem_axi_rvalid_i = 0;
    dut->imem_axi_rdata_i = 0u;
    dut->imem_axi_rresp_i = 0u;
    dut->imem_axi_rlast_i = 0;
    dut->dmem_axi_awready_i = 0;
    dut->dmem_axi_wready_i = 0;
    dut->dmem_axi_bvalid_i = 0;
    dut->dmem_axi_bresp_i = 0u;
    dut->dmem_axi_arready_i = 0;
    dut->dmem_axi_rvalid_i = 0;
    dut->dmem_axi_rdata_i = 0u;
    dut->dmem_axi_rresp_i = 0u;
    dut->dmem_axi_rlast_i = 0;
    dut->eval();

    local_mem->reset_ports();
    axi_imem->reset();
    axi_dmem->reset();

    dut->clk = 1;
    dut->eval();
    dut->clk = 0;
    dut->rst_n = 1;
    dut->eval();
}

void run_main_consistency(Vtb_phase8_top* dut) {
    SplitMemoryModel local_mem(4096u, 4096u);
    AxiMemoryModel axi_imem(4096u);
    AxiMemoryModel axi_dmem(4096u);

    load_phase7_program(&local_mem);
    load_phase7_program(&axi_imem);

    local_mem.set_dmem_default_delay(1u);
    local_mem.set_imem_delay(0x00000044u, 1u);
    axi_imem.set_default_delay(1u);
    axi_imem.set_delay(0x00000044u, 2u);
    axi_dmem.set_default_delay(2u);

    reset_dut(dut, &local_mem, &axi_imem, &axi_dmem);

    std::vector<ArchEvent> local_events;
    std::vector<ArchEvent> axi_events;
    bool local_done_seen = false;
    bool axi_done_seen = false;

    for (unsigned cycle = 0; cycle < 800u; ++cycle) {
        settle_wrapper(dut, &local_mem, &axi_imem, &axi_dmem, false, false, false,
                       local_done_seen, axi_done_seen);

        ArchEvent local_event = capture_local_event(*dut);
        ArchEvent axi_event = capture_axi_event(*dut);
        if (event_valid(local_event)) {
            local_events.push_back(local_event);
            if (local_event.commit_valid && !local_event.trap_taken &&
                (local_event.commit_pc == 0x00000070u)) {
                local_done_seen = true;
            }
        }
        if (event_valid(axi_event)) {
            axi_events.push_back(axi_event);
            if (axi_event.commit_valid && !axi_event.trap_taken &&
                (axi_event.commit_pc == 0x00000070u)) {
                axi_done_seen = true;
            }
        }

        dut->clk = 1;
        dut->eval();
        dut->clk = 0;
        dut->eval();

        if (local_done_seen && axi_done_seen) {
            compare_event_vectors(local_events, axi_events, "phase8 main");
            compare_final_state(*dut, "phase8 main");
            compare_memory(local_mem, axi_dmem, kDataBase, 8u, "phase8 main");
            return;
        }
    }

    {
        const Vtb_phase8_top_core_top* local_core = dut->__PVT__tb_phase8_top__DOT__u_local_core;
        const Vtb_phase8_top_core_top* axi_core = dut->__PVT__tb_phase8_top__DOT__u_axi_core__DOT__u_core;
        std::ostringstream oss;
        oss << "phase8 main scenario timed out"
            << " local_pc=" << hex32(local_core->__PVT__u_ifu__DOT__pc_r)
            << " axi_pc=" << hex32(axi_core->__PVT__u_ifu__DOT__pc_r)
            << " local_instr_valid=" << static_cast<unsigned>(local_core->__PVT__instr_valid_r)
            << " axi_instr_valid=" << static_cast<unsigned>(axi_core->__PVT__instr_valid_r)
            << " local_events=" << local_events.size()
            << " axi_events=" << axi_events.size();
        throw std::runtime_error(oss.str());
    }
}

void run_fault_consistency(Vtb_phase8_top* dut) {
    SplitMemoryModel local_mem(4096u, 4096u);
    AxiMemoryModel axi_imem(4096u);
    AxiMemoryModel axi_dmem(4096u);

    load_fault_program(&local_mem);
    load_fault_program(&axi_imem);

    local_mem.set_dmem_error(0x00000200u, true);
    local_mem.set_dmem_error(0x00000204u, true);
    local_mem.set_imem_error(0x00000020u, true);

    axi_dmem.set_error(0x00000200u, true);
    axi_dmem.set_error(0x00000204u, true);
    axi_imem.set_error(0x00000020u, true);

    axi_imem.set_default_delay(1u);
    axi_dmem.set_default_delay(1u);

    reset_dut(dut, &local_mem, &axi_imem, &axi_dmem);

    std::vector<ArchEvent> local_events;
    std::vector<ArchEvent> axi_events;
    bool local_done_seen = false;
    bool axi_done_seen = false;

    for (unsigned cycle = 0; cycle < 500u; ++cycle) {
        settle_wrapper(dut, &local_mem, &axi_imem, &axi_dmem, false, false, false,
                       local_done_seen, axi_done_seen);

        ArchEvent local_event = capture_local_event(*dut);
        ArchEvent axi_event = capture_axi_event(*dut);
        if (event_valid(local_event)) {
            local_events.push_back(local_event);
            if (local_event.commit_valid && !local_event.trap_taken &&
                (local_event.commit_pc == 0x00000028u)) {
                local_done_seen = true;
            }
        }
        if (event_valid(axi_event)) {
            axi_events.push_back(axi_event);
            if (axi_event.commit_valid && !axi_event.trap_taken &&
                (axi_event.commit_pc == 0x00000028u)) {
                axi_done_seen = true;
            }
        }

        dut->clk = 1;
        dut->eval();
        dut->clk = 0;
        dut->eval();

        if (local_done_seen && axi_done_seen) {
            compare_event_vectors(local_events, axi_events, "phase8 fault");
            compare_final_state(*dut, "phase8 fault");
            compare_memory(local_mem, axi_dmem, kDataBase, 8u, "phase8 fault");
            return;
        }
    }

    {
        const Vtb_phase8_top_core_top* local_core = dut->__PVT__tb_phase8_top__DOT__u_local_core;
        const Vtb_phase8_top_core_top* axi_core = dut->__PVT__tb_phase8_top__DOT__u_axi_core__DOT__u_core;
        std::ostringstream oss;
        oss << "phase8 fault scenario timed out"
            << " local_pc=" << hex32(local_core->__PVT__u_ifu__DOT__pc_r)
            << " axi_pc=" << hex32(axi_core->__PVT__u_ifu__DOT__pc_r)
            << " local_instr_valid=" << static_cast<unsigned>(local_core->__PVT__instr_valid_r)
            << " axi_instr_valid=" << static_cast<unsigned>(axi_core->__PVT__instr_valid_r)
            << " local_events=" << local_events.size()
            << " axi_events=" << axi_events.size();
        throw std::runtime_error(oss.str());
    }
}

}  // namespace

int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);

    try {
        Vtb_phase8_top dut;
        run_main_consistency(&dut);
        run_fault_consistency(&dut);
        std::cout << "PASS: phase8 AXI consistency test" << std::endl;
        return EXIT_SUCCESS;
    } catch (const std::exception& ex) {
        std::cerr << "FAIL: " << ex.what() << std::endl;
        return EXIT_FAILURE;
    }
}
