#ifndef RV_CORE_SIM_DIFFTEST_REF_H
#define RV_CORE_SIM_DIFFTEST_REF_H

#include <array>
#include <cstdint>

#include "mem_model.h"

struct RefInterruptLines {
    bool soft_irq;
    bool timer_irq;
    bool ext_irq;
};

struct RefEvent {
    bool commit_valid;
    std::uint32_t commit_pc;
    std::uint32_t commit_instr;
    bool commit_rd_we;
    std::uint8_t commit_rd_idx;
    std::uint32_t commit_rd_data;
    bool trap_taken;
    std::uint32_t trap_mcause;
};

class DiffTestRef {
  public:
    DiffTestRef();

    void reset();
    RefEvent step(const RefInterruptLines& irqs, SplitMemoryModel* mem);

    std::uint32_t pc() const;
    std::uint32_t gpr(unsigned idx) const;
    std::uint32_t mstatus() const;
    std::uint32_t mie() const;
    std::uint32_t mip(const RefInterruptLines& irqs) const;
    std::uint32_t mtvec() const;
    std::uint32_t mepc() const;
    std::uint32_t mcause() const;
    std::uint32_t mtval() const;
    std::uint32_t mscratch() const;
    std::uint64_t time() const;

    bool idle() const;

  private:
    struct ExecResult {
        bool normal_commit;
        bool exception_trap;
        std::uint32_t exception_cause;
        std::uint32_t exception_tval;
        bool rd_we;
        std::uint8_t rd_idx;
        std::uint32_t rd_data;
        bool csr_write;
        std::uint16_t csr_addr;
        std::uint32_t csr_write_data;
        bool mret;
        bool ctrl_flow_taken;
        std::uint32_t ctrl_flow_target;
        bool dmem_wait;
    };

    ExecResult execute_instr(std::uint32_t pc, std::uint32_t instr,
                             const RefInterruptLines& irqs,
                             SplitMemoryModel* mem) const;
    std::uint32_t read_csr(std::uint16_t addr, const RefInterruptLines& irqs) const;
    bool csr_supported(std::uint16_t addr) const;
    bool csr_write_illegal(std::uint16_t addr, bool write_intent) const;
    std::uint32_t sanitize_csr_write(std::uint16_t addr, std::uint32_t value) const;
    void apply_csr_write(std::uint16_t addr, std::uint32_t value);
    bool interrupt_taken(const RefInterruptLines& irqs, std::uint32_t* cause) const;

    static std::int32_t sign_extend(std::uint32_t value, unsigned bits);
    static std::uint32_t decode_imm_i(std::uint32_t instr);
    static std::uint32_t decode_imm_s(std::uint32_t instr);
    static std::uint32_t decode_imm_b(std::uint32_t instr);
    static std::uint32_t decode_imm_u(std::uint32_t instr);
    static std::uint32_t decode_imm_j(std::uint32_t instr);

    std::array<std::uint32_t, 32> gpr_;
    std::uint32_t pc_;
    std::uint32_t mstatus_;
    std::uint32_t mie_;
    std::uint32_t mtvec_;
    std::uint32_t mepc_;
    std::uint32_t mcause_;
    std::uint32_t mtval_;
    std::uint32_t mscratch_;
    std::uint64_t time_;
    bool held_valid_;
    std::uint32_t held_instr_;
};

#endif
