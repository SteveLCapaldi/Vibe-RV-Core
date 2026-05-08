#ifndef RV_CORE_SIM_MEM_MODEL_H
#define RV_CORE_SIM_MEM_MODEL_H

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <unordered_set>
#include <vector>

struct MemResponse {
    bool ready;
    std::uint32_t rdata;
    bool err;
    bool write_committed;
    std::uint32_t write_addr;
    std::uint32_t write_data;
    std::uint8_t write_wmask;
};

class SplitMemoryModel {
  public:
    SplitMemoryModel(std::size_t imem_size, std::size_t dmem_size);

    void reset_ports();

    void set_imem_default_delay(unsigned cycles);
    void set_dmem_default_delay(unsigned cycles);
    void set_imem_delay(std::uint32_t addr, unsigned cycles);
    void set_dmem_delay(std::uint32_t addr, unsigned cycles);
    void set_imem_error(std::uint32_t addr, bool enable);
    void set_dmem_error(std::uint32_t addr, bool enable);

    void write_imem_word(std::uint32_t addr, std::uint32_t data);
    void write_dmem_word(std::uint32_t addr, std::uint32_t data);

    MemResponse step_imem(bool req, std::uint32_t addr);
    MemResponse step_dmem(bool req, bool wen, std::uint32_t addr,
                          std::uint32_t wdata, std::uint8_t wmask);

    std::uint32_t read_imem_word(std::uint32_t addr) const;
    std::uint32_t read_dmem_word(std::uint32_t addr) const;
    std::uint8_t read_dmem_byte(std::uint32_t addr) const;

  private:
    struct PendingRequest {
        bool valid;
        bool wen;
        std::uint32_t addr;
        std::uint32_t wdata;
        std::uint8_t wmask;
        unsigned countdown;
    };

    MemResponse step_port(PendingRequest* port, std::vector<std::uint8_t>* mem,
                          unsigned default_delay,
                          const std::unordered_map<std::uint32_t, unsigned>& delay_map,
                          const std::unordered_set<std::uint32_t>& error_addrs,
                          bool req, bool wen, std::uint32_t addr,
                          std::uint32_t wdata, std::uint8_t wmask);

    static std::uint32_t read_word_from(const std::vector<std::uint8_t>& mem, std::uint32_t addr);
    static void write_word_to(std::vector<std::uint8_t>* mem, std::uint32_t addr,
                              std::uint32_t data, std::uint8_t wmask);
    static bool same_request(const PendingRequest& req, bool wen, std::uint32_t addr,
                             std::uint32_t wdata, std::uint8_t wmask);
    unsigned delay_for(const std::unordered_map<std::uint32_t, unsigned>& delay_map,
                       unsigned default_delay, std::uint32_t addr) const;

    std::vector<std::uint8_t> imem_;
    std::vector<std::uint8_t> dmem_;
    unsigned imem_default_delay_;
    unsigned dmem_default_delay_;
    std::unordered_map<std::uint32_t, unsigned> imem_delay_map_;
    std::unordered_map<std::uint32_t, unsigned> dmem_delay_map_;
    std::unordered_set<std::uint32_t> imem_error_addrs_;
    std::unordered_set<std::uint32_t> dmem_error_addrs_;
    PendingRequest imem_port_;
    PendingRequest dmem_port_;
};

#endif
