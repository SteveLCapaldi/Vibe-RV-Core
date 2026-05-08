#include "difftest_ref.h"

#include <stdexcept>

namespace {

constexpr std::uint32_t kResetPc = 0x00000000u;
constexpr std::uint32_t kMstatusReset = 0x00001880u;

constexpr std::uint32_t kOpcodeLui    = 0x37u;
constexpr std::uint32_t kOpcodeAuipc  = 0x17u;
constexpr std::uint32_t kOpcodeJal    = 0x6Fu;
constexpr std::uint32_t kOpcodeJalr   = 0x67u;
constexpr std::uint32_t kOpcodeBranch = 0x63u;
constexpr std::uint32_t kOpcodeLoad   = 0x03u;
constexpr std::uint32_t kOpcodeStore  = 0x23u;
constexpr std::uint32_t kOpcodeMiscMem = 0x0Fu;
constexpr std::uint32_t kOpcodeOpImm  = 0x13u;
constexpr std::uint32_t kOpcodeOp     = 0x33u;
constexpr std::uint32_t kOpcodeSystem = 0x73u;

constexpr std::uint32_t kFunct7Base   = 0x00u;
constexpr std::uint32_t kFunct7SubSra = 0x20u;

constexpr std::uint32_t kCsrMstatus  = 0x300u;
constexpr std::uint32_t kCsrMisa     = 0x301u;
constexpr std::uint32_t kCsrMie      = 0x304u;
constexpr std::uint32_t kCsrMtvec    = 0x305u;
constexpr std::uint32_t kCsrMscratch = 0x340u;
constexpr std::uint32_t kCsrMepc     = 0x341u;
constexpr std::uint32_t kCsrMcause   = 0x342u;
constexpr std::uint32_t kCsrMtval    = 0x343u;
constexpr std::uint32_t kCsrMip      = 0x344u;

constexpr std::uint32_t kMstatusMieBit  = 3u;
constexpr std::uint32_t kMstatusMpieBit = 7u;
constexpr std::uint32_t kMstatusMppLsb  = 11u;

constexpr std::uint32_t kMieMsieBit = 3u;
constexpr std::uint32_t kMieMtieBit = 7u;
constexpr std::uint32_t kMieMeieBit = 11u;

constexpr std::uint32_t kMipMsipBit = 3u;
constexpr std::uint32_t kMipMtipBit = 7u;
constexpr std::uint32_t kMipMeipBit = 11u;

constexpr std::uint32_t kExcInstAddrMisaligned  = 0u;
constexpr std::uint32_t kExcInstAccessFault     = 1u;
constexpr std::uint32_t kExcIllegalInstr        = 2u;
constexpr std::uint32_t kExcBreakpoint          = 3u;
constexpr std::uint32_t kExcLoadAddrMisaligned  = 4u;
constexpr std::uint32_t kExcLoadAccessFault     = 5u;
constexpr std::uint32_t kExcStoreAddrMisaligned = 6u;
constexpr std::uint32_t kExcStoreAccessFault    = 7u;
constexpr std::uint32_t kExcEcallMmode          = 11u;

constexpr std::uint32_t kIrqMSoft  = 3u;
constexpr std::uint32_t kIrqMTimer = 7u;
constexpr std::uint32_t kIrqMExt   = 11u;

constexpr std::uint32_t kSystemImmEcall  = 0x000u;
constexpr std::uint32_t kSystemImmEbreak = 0x001u;
constexpr std::uint32_t kSystemImmMret   = 0x302u;

std::uint32_t bit_mask(std::uint32_t bit) {
    return (1u << bit);
}

}  // namespace

DiffTestRef::DiffTestRef() {
    reset();
}

void DiffTestRef::reset() {
    gpr_.fill(0u);
    pc_ = kResetPc;
    mstatus_ = kMstatusReset;
    mie_ = 0u;
    mtvec_ = 0u;
    mepc_ = 0u;
    mcause_ = 0u;
    mtval_ = 0u;
    mscratch_ = 0u;
    time_ = 0u;
    held_valid_ = false;
    held_instr_ = 0u;
}

RefEvent DiffTestRef::step(const RefInterruptLines& irqs, SplitMemoryModel* mem) {
    RefEvent event{};
    event.commit_valid = false;
    event.commit_pc = 0u;
    event.commit_instr = 0u;
    event.commit_rd_we = false;
    event.commit_rd_idx = 0u;
    event.commit_rd_data = 0u;
    event.trap_taken = false;
    event.trap_mcause = 0u;

    std::uint32_t current_pc = pc_;
    std::uint32_t instr = 0u;
    bool instr_active = false;
    bool imem_fault = false;

    if (held_valid_) {
        mem->step_imem(false, 0u);
        instr = held_instr_;
        instr_active = true;
    } else {
        MemResponse imem = mem->step_imem(true, pc_);
        if (imem.ready) {
            if (imem.err) {
                imem_fault = true;
            } else {
                instr = imem.rdata;
                instr_active = true;
            }
        } else {
            std::uint32_t irq_cause = 0u;
            if (interrupt_taken(irqs, &irq_cause)) {
                event.trap_taken = true;
                event.trap_mcause = 0x80000000u | irq_cause;
                mepc_ = pc_ & ~0x3u;
                mcause_ = event.trap_mcause;
                mtval_ = 0u;
                mstatus_ = (mstatus_ & ~bit_mask(kMstatusMieBit)) |
                           (((mstatus_ >> kMstatusMieBit) & 0x1u) << kMstatusMpieBit) |
                           (0x3u << kMstatusMppLsb);
                pc_ = mtvec_ & ~0x3u;
            }
            return event;
        }
    }

    if (imem_fault) {
        event.trap_taken = true;
        event.trap_mcause = kExcInstAccessFault;
        mepc_ = current_pc & ~0x3u;
        mcause_ = kExcInstAccessFault;
        mtval_ = current_pc;
        mstatus_ = (mstatus_ & ~bit_mask(kMstatusMieBit)) |
                   (((mstatus_ >> kMstatusMieBit) & 0x1u) << kMstatusMpieBit) |
                   (0x3u << kMstatusMppLsb);
        pc_ = mtvec_ & ~0x3u;
        return event;
    }

    ExecResult exec = execute_instr(current_pc, instr, irqs, mem);

    if (exec.dmem_wait) {
        held_valid_ = true;
        held_instr_ = instr;
        return event;
    }

    held_valid_ = false;

    if (exec.exception_trap) {
        event.trap_taken = true;
        event.trap_mcause = exec.exception_cause;
        mepc_ = current_pc & ~0x3u;
        mcause_ = exec.exception_cause;
        mtval_ = exec.exception_tval;
        mstatus_ = (mstatus_ & ~bit_mask(kMstatusMieBit)) |
                   (((mstatus_ >> kMstatusMieBit) & 0x1u) << kMstatusMpieBit) |
                   (0x3u << kMstatusMppLsb);
        pc_ = mtvec_ & ~0x3u;
        return event;
    }

    if (exec.normal_commit) {
        event.commit_valid = true;
        event.commit_pc = current_pc;
        event.commit_instr = instr;
        event.commit_rd_we = exec.rd_we;
        event.commit_rd_idx = exec.rd_idx;
        event.commit_rd_data = exec.rd_data;

        if (exec.rd_we && (exec.rd_idx != 0u)) {
            gpr_.at(exec.rd_idx) = exec.rd_data;
        }
        gpr_.at(0u) = 0u;

        if (exec.csr_write) {
            apply_csr_write(exec.csr_addr, exec.csr_write_data);
        }

        if (exec.mret) {
            std::uint32_t mie = (mstatus_ >> kMstatusMieBit) & 0x1u;
            std::uint32_t mpie = (mstatus_ >> kMstatusMpieBit) & 0x1u;
            (void)mie;
            mstatus_ &= ~bit_mask(kMstatusMieBit);
            mstatus_ |= (mpie << kMstatusMieBit);
            mstatus_ |= bit_mask(kMstatusMpieBit);
            mstatus_ &= ~(0x3u << kMstatusMppLsb);
            mstatus_ |= (0x3u << kMstatusMppLsb);
            pc_ = mepc_ & ~0x3u;
        } else {
            if (exec.ctrl_flow_taken) {
                pc_ = exec.ctrl_flow_target;
            } else {
                pc_ = current_pc + 4u;
            }
        }

        std::uint32_t irq_cause = 0u;
        if (interrupt_taken(irqs, &irq_cause)) {
            event.trap_taken = true;
            event.trap_mcause = 0x80000000u | irq_cause;
            mepc_ = pc_ & ~0x3u;
            mcause_ = event.trap_mcause;
            mtval_ = 0u;
            mstatus_ = (mstatus_ & ~bit_mask(kMstatusMieBit)) |
                       (((mstatus_ >> kMstatusMieBit) & 0x1u) << kMstatusMpieBit) |
                       (0x3u << kMstatusMppLsb);
            pc_ = mtvec_ & ~0x3u;
        }
    }

    gpr_.at(0u) = 0u;
    return event;
}

std::uint32_t DiffTestRef::pc() const {
    return pc_;
}

std::uint32_t DiffTestRef::gpr(unsigned idx) const {
    return gpr_.at(idx);
}

std::uint32_t DiffTestRef::mstatus() const {
    return mstatus_;
}

std::uint32_t DiffTestRef::mie() const {
    return mie_;
}

std::uint32_t DiffTestRef::mip(const RefInterruptLines& irqs) const {
    std::uint32_t value = 0u;
    if (irqs.timer_irq) {
        value |= bit_mask(kMipMtipBit);
    }
    if (irqs.ext_irq) {
        value |= bit_mask(kMipMeipBit);
    }
    return value;
}

std::uint32_t DiffTestRef::mtvec() const {
    return mtvec_;
}

std::uint32_t DiffTestRef::mepc() const {
    return mepc_;
}

std::uint32_t DiffTestRef::mcause() const {
    return mcause_;
}

std::uint32_t DiffTestRef::mtval() const {
    return mtval_;
}

std::uint32_t DiffTestRef::mscratch() const {
    return mscratch_;
}

std::uint64_t DiffTestRef::time() const {
    return time_;
}

bool DiffTestRef::idle() const {
    return !held_valid_;
}

DiffTestRef::ExecResult DiffTestRef::execute_instr(std::uint32_t pc, std::uint32_t instr,
                                                   const RefInterruptLines& irqs,
                                                   SplitMemoryModel* mem) const {
    ExecResult result{};
    result.normal_commit = false;
    result.exception_trap = false;
    result.exception_cause = 0u;
    result.exception_tval = 0u;
    result.rd_we = false;
    result.rd_idx = 0u;
    result.rd_data = 0u;
    result.csr_write = false;
    result.csr_addr = 0u;
    result.csr_write_data = 0u;
    result.mret = false;
    result.ctrl_flow_taken = false;
    result.ctrl_flow_target = 0u;
    result.dmem_wait = false;

    std::uint32_t opcode = instr & 0x7Fu;
    std::uint32_t rd = (instr >> 7) & 0x1Fu;
    std::uint32_t funct3 = (instr >> 12) & 0x7u;
    std::uint32_t rs1 = (instr >> 15) & 0x1Fu;
    std::uint32_t rs2 = (instr >> 20) & 0x1Fu;
    std::uint32_t funct7 = (instr >> 25) & 0x7Fu;

    std::uint32_t rs1_data = gpr_.at(rs1);
    std::uint32_t rs2_data = gpr_.at(rs2);
    std::uint32_t seq_pc = pc + 4u;

    switch (opcode) {
        case kOpcodeLui: {
            result.normal_commit = true;
            result.rd_we = (rd != 0u);
            result.rd_idx = static_cast<std::uint8_t>(rd);
            result.rd_data = decode_imm_u(instr);
            return result;
        }

        case kOpcodeAuipc: {
            result.normal_commit = true;
            result.rd_we = (rd != 0u);
            result.rd_idx = static_cast<std::uint8_t>(rd);
            result.rd_data = pc + decode_imm_u(instr);
            return result;
        }

        case kOpcodeOpImm: {
            std::uint32_t alu_result = 0u;
            bool legal = true;

            switch (funct3) {
                case 0x0u: {
                    alu_result = rs1_data + decode_imm_i(instr);
                    break;
                }

                case 0x2u: {
                    alu_result = (static_cast<std::int32_t>(rs1_data) <
                                  static_cast<std::int32_t>(decode_imm_i(instr))) ? 1u : 0u;
                    break;
                }

                case 0x3u: {
                    alu_result = (rs1_data < decode_imm_i(instr)) ? 1u : 0u;
                    break;
                }

                case 0x4u: {
                    alu_result = rs1_data ^ decode_imm_i(instr);
                    break;
                }

                case 0x6u: {
                    alu_result = rs1_data | decode_imm_i(instr);
                    break;
                }

                case 0x7u: {
                    alu_result = rs1_data & decode_imm_i(instr);
                    break;
                }

                case 0x1u: {
                    legal = (((instr >> 25) & 0x7Fu) == kFunct7Base);
                    alu_result = rs1_data << (rs2 & 0x1Fu);
                    break;
                }

                case 0x5u: {
                    if (((instr >> 25) & 0x7Fu) == kFunct7Base) {
                        alu_result = rs1_data >> (rs2 & 0x1Fu);
                    } else {
                        if (((instr >> 25) & 0x7Fu) == kFunct7SubSra) {
                            alu_result = static_cast<std::uint32_t>(
                                static_cast<std::int32_t>(rs1_data) >> (rs2 & 0x1Fu));
                        } else {
                            legal = false;
                        }
                    }
                    break;
                }

                default: {
                    legal = false;
                    break;
                }
            }

            if (!legal) {
                result.exception_trap = true;
                result.exception_cause = kExcIllegalInstr;
                result.exception_tval = instr;
            } else {
                result.normal_commit = true;
                result.rd_we = (rd != 0u);
                result.rd_idx = static_cast<std::uint8_t>(rd);
                result.rd_data = alu_result;
            }
            return result;
        }

        case kOpcodeMiscMem: {
            if (funct3 == 0x0u) {
                result.normal_commit = true;
            } else {
                result.exception_trap = true;
                result.exception_cause = kExcIllegalInstr;
                result.exception_tval = instr;
            }
            return result;
        }

        case kOpcodeOp: {
            std::uint32_t alu_result = 0u;
            bool legal = true;

            switch (funct3) {
                case 0x0u: {
                    if (funct7 == kFunct7Base) {
                        alu_result = rs1_data + rs2_data;
                    } else {
                        if (funct7 == kFunct7SubSra) {
                            alu_result = rs1_data - rs2_data;
                        } else {
                            legal = false;
                        }
                    }
                    break;
                }

                case 0x7u: {
                    legal = (funct7 == kFunct7Base);
                    alu_result = rs1_data & rs2_data;
                    break;
                }

                case 0x6u: {
                    legal = (funct7 == kFunct7Base);
                    alu_result = rs1_data | rs2_data;
                    break;
                }

                case 0x4u: {
                    legal = (funct7 == kFunct7Base);
                    alu_result = rs1_data ^ rs2_data;
                    break;
                }

                case 0x2u: {
                    legal = (funct7 == kFunct7Base);
                    alu_result = (static_cast<std::int32_t>(rs1_data) < static_cast<std::int32_t>(rs2_data)) ? 1u : 0u;
                    break;
                }

                case 0x3u: {
                    legal = (funct7 == kFunct7Base);
                    alu_result = (rs1_data < rs2_data) ? 1u : 0u;
                    break;
                }

                case 0x1u: {
                    legal = (funct7 == kFunct7Base);
                    alu_result = rs1_data << (rs2_data & 0x1Fu);
                    break;
                }

                case 0x5u: {
                    if (funct7 == kFunct7Base) {
                        alu_result = rs1_data >> (rs2_data & 0x1Fu);
                    } else {
                        if (funct7 == kFunct7SubSra) {
                            alu_result = static_cast<std::uint32_t>(static_cast<std::int32_t>(rs1_data) >> (rs2_data & 0x1Fu));
                        } else {
                            legal = false;
                        }
                    }
                    break;
                }

                default: {
                    legal = false;
                    break;
                }
            }

            if (!legal) {
                result.exception_trap = true;
                result.exception_cause = kExcIllegalInstr;
                result.exception_tval = instr;
            } else {
                result.normal_commit = true;
                result.rd_we = (rd != 0u);
                result.rd_idx = static_cast<std::uint8_t>(rd);
                result.rd_data = alu_result;
            }
            return result;
        }

        case kOpcodeJal: {
            std::uint32_t target = pc + decode_imm_j(instr);
            if ((target & 0x3u) != 0u) {
                result.exception_trap = true;
                result.exception_cause = kExcInstAddrMisaligned;
                result.exception_tval = target;
            } else {
                result.normal_commit = true;
                result.rd_we = (rd != 0u);
                result.rd_idx = static_cast<std::uint8_t>(rd);
                result.rd_data = seq_pc;
                result.ctrl_flow_taken = true;
                result.ctrl_flow_target = target;
            }
            return result;
        }

        case kOpcodeJalr: {
            if (funct3 != 0x0u) {
                result.exception_trap = true;
                result.exception_cause = kExcIllegalInstr;
                result.exception_tval = instr;
            } else {
                std::uint32_t target = (rs1_data + decode_imm_i(instr)) & ~1u;
                if ((target & 0x3u) != 0u) {
                    result.exception_trap = true;
                    result.exception_cause = kExcInstAddrMisaligned;
                    result.exception_tval = target;
                } else {
                    result.normal_commit = true;
                    result.rd_we = (rd != 0u);
                    result.rd_idx = static_cast<std::uint8_t>(rd);
                    result.rd_data = seq_pc;
                    result.ctrl_flow_taken = true;
                    result.ctrl_flow_target = target;
                }
            }
            return result;
        }

        case kOpcodeBranch: {
            bool taken = false;
            bool legal = true;
            switch (funct3) {
                case 0x0u: {
                    taken = (rs1_data == rs2_data);
                    break;
                }

                case 0x1u: {
                    taken = (rs1_data != rs2_data);
                    break;
                }

                case 0x4u: {
                    taken = (static_cast<std::int32_t>(rs1_data) < static_cast<std::int32_t>(rs2_data));
                    break;
                }

                case 0x5u: {
                    taken = !(static_cast<std::int32_t>(rs1_data) < static_cast<std::int32_t>(rs2_data));
                    break;
                }

                case 0x6u: {
                    taken = (rs1_data < rs2_data);
                    break;
                }

                case 0x7u: {
                    taken = !(rs1_data < rs2_data);
                    break;
                }

                default: {
                    legal = false;
                    break;
                }
            }

            if (!legal) {
                result.exception_trap = true;
                result.exception_cause = kExcIllegalInstr;
                result.exception_tval = instr;
            } else {
                std::uint32_t target = pc + decode_imm_b(instr);
                if (taken && ((target & 0x3u) != 0u)) {
                    result.exception_trap = true;
                    result.exception_cause = kExcInstAddrMisaligned;
                    result.exception_tval = target;
                } else {
                    result.normal_commit = true;
                    result.ctrl_flow_taken = taken;
                    result.ctrl_flow_target = target;
                }
            }
            return result;
        }

        case kOpcodeLoad: {
            std::uint32_t imm = decode_imm_i(instr);
            std::uint32_t addr = rs1_data + imm;
            bool misaligned = false;
            std::uint32_t size = 0u;
            bool load_unsigned = false;

            switch (funct3) {
                case 0x0u: {
                    size = 0u;
                    break;
                }

                case 0x1u: {
                    size = 1u;
                    misaligned = ((addr & 0x1u) != 0u);
                    break;
                }

                case 0x2u: {
                    size = 2u;
                    load_unsigned = true;
                    misaligned = ((addr & 0x3u) != 0u);
                    break;
                }

                case 0x4u: {
                    size = 0u;
                    load_unsigned = true;
                    break;
                }

                case 0x5u: {
                    size = 1u;
                    load_unsigned = true;
                    misaligned = ((addr & 0x1u) != 0u);
                    break;
                }

                default: {
                    result.exception_trap = true;
                    result.exception_cause = kExcIllegalInstr;
                    result.exception_tval = instr;
                    return result;
                }
            }

            if (misaligned) {
                result.exception_trap = true;
                result.exception_cause = (size == 2u) ? kExcLoadAddrMisaligned : kExcLoadAddrMisaligned;
                result.exception_tval = addr;
                return result;
            }

            MemResponse resp = mem->step_dmem(true, false, addr, 0u, 0u);
            if (!resp.ready) {
                result.dmem_wait = true;
                return result;
            }

            if (resp.err) {
                result.exception_trap = true;
                result.exception_cause = kExcLoadAccessFault;
                result.exception_tval = addr;
                return result;
            }

            std::uint32_t load_data = 0u;
            std::uint32_t shift = (addr & 0x3u) * 8u;
            if (size == 0u) {
                std::uint32_t byte_value = (resp.rdata >> shift) & 0xFFu;
                load_data = load_unsigned ? byte_value :
                            static_cast<std::uint32_t>(sign_extend(byte_value, 8u));
            } else {
                if (size == 1u) {
                    std::uint32_t half_value = (resp.rdata >> ((addr & 0x2u) * 8u)) & 0xFFFFu;
                    load_data = load_unsigned ? half_value :
                                static_cast<std::uint32_t>(sign_extend(half_value, 16u));
                } else {
                    load_data = resp.rdata;
                }
            }

            result.normal_commit = true;
            result.rd_we = (rd != 0u);
            result.rd_idx = static_cast<std::uint8_t>(rd);
            result.rd_data = load_data;
            return result;
        }

        case kOpcodeStore: {
            std::uint32_t imm = decode_imm_s(instr);
            std::uint32_t addr = rs1_data + imm;
            std::uint32_t wdata = 0u;
            std::uint8_t wmask = 0u;
            bool misaligned = false;

            switch (funct3) {
                case 0x0u: {
                    wmask = static_cast<std::uint8_t>(1u << (addr & 0x3u));
                    wdata = (rs2_data & 0xFFu) << ((addr & 0x3u) * 8u);
                    break;
                }

                case 0x1u: {
                    misaligned = ((addr & 0x1u) != 0u);
                    wmask = ((addr & 0x2u) == 0u) ? 0x3u : 0xCu;
                    wdata = ((addr & 0x2u) == 0u) ? (rs2_data & 0xFFFFu) :
                            ((rs2_data & 0xFFFFu) << 16);
                    break;
                }

                case 0x2u: {
                    misaligned = ((addr & 0x3u) != 0u);
                    wmask = 0xFu;
                    wdata = rs2_data;
                    break;
                }

                default: {
                    result.exception_trap = true;
                    result.exception_cause = kExcIllegalInstr;
                    result.exception_tval = instr;
                    return result;
                }
            }

            if (misaligned) {
                result.exception_trap = true;
                result.exception_cause = kExcStoreAddrMisaligned;
                result.exception_tval = addr;
                return result;
            }

            MemResponse resp = mem->step_dmem(true, true, addr, wdata, wmask);
            if (!resp.ready) {
                result.dmem_wait = true;
                return result;
            }

            if (resp.err) {
                result.exception_trap = true;
                result.exception_cause = kExcStoreAccessFault;
                result.exception_tval = addr;
                return result;
            }

            result.normal_commit = true;
            return result;
        }

        case kOpcodeSystem: {
            if (funct3 == 0x0u) {
                std::uint32_t imm12 = (instr >> 20) & 0xFFFu;
                if (imm12 == kSystemImmEcall) {
                    result.exception_trap = true;
                    result.exception_cause = kExcEcallMmode;
                    result.exception_tval = 0u;
                } else {
                    if (imm12 == kSystemImmEbreak) {
                        result.exception_trap = true;
                        result.exception_cause = kExcBreakpoint;
                        result.exception_tval = 0u;
                    } else {
                        if (imm12 == kSystemImmMret) {
                            result.normal_commit = true;
                            result.mret = true;
                        } else {
                            result.exception_trap = true;
                            result.exception_cause = kExcIllegalInstr;
                            result.exception_tval = instr;
                        }
                    }
                }
                return result;
            }

            std::uint16_t csr_addr = static_cast<std::uint16_t>((instr >> 20) & 0xFFFu);
            bool csr_imm = ((funct3 & 0x4u) != 0u);
            std::uint32_t csr_old = read_csr(csr_addr, irqs);
            std::uint32_t csr_write_src = csr_imm ? rs1 : rs1_data;
            bool write_intent = false;
            std::uint32_t csr_new = csr_old;

            switch (funct3) {
                case 0x1u:
                case 0x5u: {
                    write_intent = true;
                    csr_new = csr_write_src;
                    break;
                }

                case 0x2u:
                case 0x6u: {
                    write_intent = (csr_imm ? (rs1 != 0u) : (rs1 != 0u));
                    csr_new = csr_old | csr_write_src;
                    break;
                }

                case 0x3u:
                case 0x7u: {
                    write_intent = (csr_imm ? (rs1 != 0u) : (rs1 != 0u));
                    csr_new = csr_old & ~csr_write_src;
                    break;
                }

                default: {
                    result.exception_trap = true;
                    result.exception_cause = kExcIllegalInstr;
                    result.exception_tval = instr;
                    return result;
                }
            }

            if (!csr_supported(csr_addr) || csr_write_illegal(csr_addr, write_intent)) {
                result.exception_trap = true;
                result.exception_cause = kExcIllegalInstr;
                result.exception_tval = instr;
                return result;
            }

            result.normal_commit = true;
            result.rd_we = (rd != 0u);
            result.rd_idx = static_cast<std::uint8_t>(rd);
            result.rd_data = csr_old;
            result.csr_write = write_intent;
            result.csr_addr = csr_addr;
            result.csr_write_data = sanitize_csr_write(csr_addr, csr_new);
            return result;
        }

        default: {
            result.exception_trap = true;
            result.exception_cause = kExcIllegalInstr;
            result.exception_tval = instr;
            return result;
        }
    }
}

std::uint32_t DiffTestRef::read_csr(std::uint16_t addr, const RefInterruptLines& irqs) const {
    switch (addr) {
        case kCsrMstatus: {
            return mstatus_;
        }

        case kCsrMisa: {
            return 0u;
        }

        case kCsrMie: {
            return mie_;
        }

        case kCsrMtvec: {
            return mtvec_;
        }

        case kCsrMscratch: {
            return mscratch_;
        }

        case kCsrMepc: {
            return mepc_;
        }

        case kCsrMcause: {
            return mcause_;
        }

        case kCsrMtval: {
            return mtval_;
        }

        case kCsrMip: {
            return mip(irqs);
        }

        default: {
            return 0u;
        }
    }
}

bool DiffTestRef::csr_supported(std::uint16_t addr) const {
    return (addr == kCsrMstatus) ||
           (addr == kCsrMisa) ||
           (addr == kCsrMie) ||
           (addr == kCsrMtvec) ||
           (addr == kCsrMscratch) ||
           (addr == kCsrMepc) ||
           (addr == kCsrMcause) ||
           (addr == kCsrMtval) ||
           (addr == kCsrMip);
}

bool DiffTestRef::csr_write_illegal(std::uint16_t addr, bool write_intent) const {
    return (addr == kCsrMisa) && write_intent;
}

std::uint32_t DiffTestRef::sanitize_csr_write(std::uint16_t addr, std::uint32_t value) const {
    switch (addr) {
        case kCsrMstatus: {
            std::uint32_t sanitized = 0u;
            sanitized |= (value & bit_mask(kMstatusMieBit));
            sanitized |= (value & bit_mask(kMstatusMpieBit));
            sanitized |= (0x3u << kMstatusMppLsb);
            return sanitized;
        }

        case kCsrMie: {
            std::uint32_t sanitized = 0u;
            sanitized |= (value & bit_mask(kMieMtieBit));
            sanitized |= (value & bit_mask(kMieMeieBit));
            return sanitized;
        }

        case kCsrMtvec:
        case kCsrMepc: {
            return (value & ~0x3u);
        }

        default: {
            return value;
        }
    }
}

void DiffTestRef::apply_csr_write(std::uint16_t addr, std::uint32_t value) {
    switch (addr) {
        case kCsrMstatus: {
            mstatus_ = value;
            break;
        }

        case kCsrMie: {
            mie_ = value;
            break;
        }

        case kCsrMtvec: {
            mtvec_ = value;
            break;
        }

        case kCsrMscratch: {
            mscratch_ = value;
            break;
        }

        case kCsrMepc: {
            mepc_ = value;
            break;
        }

        case kCsrMcause: {
            mcause_ = value;
            break;
        }

        case kCsrMtval: {
            mtval_ = value;
            break;
        }

        default: {
            break;
        }
    }
}

bool DiffTestRef::interrupt_taken(const RefInterruptLines& irqs, std::uint32_t* cause) const {
    if ((mstatus_ & bit_mask(kMstatusMieBit)) == 0u) {
        return false;
    }

    if (irqs.ext_irq && ((mie_ & bit_mask(kMieMeieBit)) != 0u)) {
        *cause = kIrqMExt;
        return true;
    }

    if (irqs.timer_irq && ((mie_ & bit_mask(kMieMtieBit)) != 0u)) {
        *cause = kIrqMTimer;
        return true;
    }

    return false;
}

std::int32_t DiffTestRef::sign_extend(std::uint32_t value, unsigned bits) {
    std::uint32_t shift = 32u - bits;
    return static_cast<std::int32_t>(value << shift) >> shift;
}

std::uint32_t DiffTestRef::decode_imm_i(std::uint32_t instr) {
    return static_cast<std::uint32_t>(sign_extend((instr >> 20) & 0xFFFu, 12u));
}

std::uint32_t DiffTestRef::decode_imm_s(std::uint32_t instr) {
    std::uint32_t imm = ((instr >> 25) << 5) | ((instr >> 7) & 0x1Fu);
    return static_cast<std::uint32_t>(sign_extend(imm, 12u));
}

std::uint32_t DiffTestRef::decode_imm_b(std::uint32_t instr) {
    std::uint32_t imm = (((instr >> 31) & 0x1u) << 12) |
                        (((instr >> 7) & 0x1u) << 11) |
                        (((instr >> 25) & 0x3Fu) << 5) |
                        (((instr >> 8) & 0xFu) << 1);
    return static_cast<std::uint32_t>(sign_extend(imm, 13u));
}

std::uint32_t DiffTestRef::decode_imm_u(std::uint32_t instr) {
    return instr & 0xFFFFF000u;
}

std::uint32_t DiffTestRef::decode_imm_j(std::uint32_t instr) {
    std::uint32_t imm = (((instr >> 31) & 0x1u) << 20) |
                        (((instr >> 12) & 0xFFu) << 12) |
                        (((instr >> 20) & 0x1u) << 11) |
                        (((instr >> 21) & 0x3FFu) << 1);
    return static_cast<std::uint32_t>(sign_extend(imm, 21u));
}
