#ifndef RV_CORE_SIM_AXI_MEM_MODEL_H
#define RV_CORE_SIM_AXI_MEM_MODEL_H

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <unordered_set>
#include <vector>

struct AxiMemOutputs {
    bool awready;
    bool wready;
    bool bvalid;
    std::uint8_t bresp;
    bool arready;
    bool rvalid;
    std::uint32_t rdata;
    std::uint8_t rresp;
    bool rlast;
};

class AxiMemoryModel {
  public:
    explicit AxiMemoryModel(std::size_t size);

    void reset();
    void set_default_delay(unsigned cycles);
    void set_delay(std::uint32_t addr, unsigned cycles);
    void set_error(std::uint32_t addr, bool enable);

    void write_word(std::uint32_t addr, std::uint32_t data);
    std::uint32_t read_word(std::uint32_t addr) const;
    std::uint8_t read_byte(std::uint32_t addr) const;

    AxiMemOutputs step(bool awvalid, std::uint32_t awaddr, std::uint8_t awlen,
                       std::uint8_t awsize, std::uint8_t awburst,
                       bool wvalid, std::uint32_t wdata, std::uint8_t wstrb,
                       bool wlast, bool bready, bool arvalid,
                       std::uint32_t araddr, std::uint8_t arlen,
                       std::uint8_t arsize, std::uint8_t arburst,
                       bool rready);

  private:
    struct ReadTxn {
        bool valid;
        std::uint32_t addr;
        unsigned countdown;
    };

    struct WriteTxn {
        bool aw_seen;
        bool w_seen;
        bool b_pending;
        std::uint32_t addr;
        std::uint32_t wdata;
        std::uint8_t wstrb;
        unsigned countdown;
    };

    static std::uint32_t align_word_addr(std::uint32_t addr);
    static std::uint32_t read_word_from(const std::vector<std::uint8_t>& mem, std::uint32_t addr);
    static void write_word_to(std::vector<std::uint8_t>* mem, std::uint32_t addr,
                              std::uint32_t data, std::uint8_t wmask);
    unsigned delay_for(std::uint32_t addr) const;

    std::vector<std::uint8_t> mem_;
    unsigned default_delay_;
    std::unordered_map<std::uint32_t, unsigned> delay_map_;
    std::unordered_set<std::uint32_t> error_addrs_;
    ReadTxn read_txn_;
    WriteTxn write_txn_;
};

#endif
