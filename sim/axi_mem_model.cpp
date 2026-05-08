#include "axi_mem_model.h"

#include <stdexcept>

namespace {

constexpr std::uint8_t kAxiRespOkay = 0u;
constexpr std::uint8_t kAxiRespSlvErr = 2u;

}  // namespace

AxiMemoryModel::AxiMemoryModel(std::size_t size)
    : mem_(size, 0u),
      default_delay_(0u),
      read_txn_{false, 0u, 0u},
      write_txn_{false, false, false, 0u, 0u, 0u, 0u} {}

void AxiMemoryModel::reset() {
    read_txn_ = {false, 0u, 0u};
    write_txn_ = {false, false, false, 0u, 0u, 0u, 0u};
}

void AxiMemoryModel::set_default_delay(unsigned cycles) {
    default_delay_ = cycles;
}

void AxiMemoryModel::set_delay(std::uint32_t addr, unsigned cycles) {
    delay_map_[align_word_addr(addr)] = cycles;
}

void AxiMemoryModel::set_error(std::uint32_t addr, bool enable) {
    std::uint32_t word_addr = align_word_addr(addr);
    if (enable) {
        error_addrs_.insert(word_addr);
    } else {
        error_addrs_.erase(word_addr);
    }
}

void AxiMemoryModel::write_word(std::uint32_t addr, std::uint32_t data) {
    write_word_to(&mem_, addr, data, 0xFu);
}

std::uint32_t AxiMemoryModel::read_word(std::uint32_t addr) const {
    return read_word_from(mem_, addr);
}

std::uint8_t AxiMemoryModel::read_byte(std::uint32_t addr) const {
    if (addr >= mem_.size()) {
        throw std::out_of_range("AXI memory byte read out of range");
    }

    return mem_.at(addr);
}

AxiMemOutputs AxiMemoryModel::step(bool awvalid, std::uint32_t awaddr, std::uint8_t awlen,
                                   std::uint8_t awsize, std::uint8_t awburst,
                                   bool wvalid, std::uint32_t wdata, std::uint8_t wstrb,
                                   bool wlast, bool bready, bool arvalid,
                                   std::uint32_t araddr, std::uint8_t arlen,
                                   std::uint8_t arsize, std::uint8_t arburst,
                                   bool rready) {
    (void)awlen;
    (void)awsize;
    (void)awburst;
    (void)wlast;
    (void)arlen;
    (void)arsize;
    (void)arburst;

    AxiMemOutputs outputs{};
    outputs.awready = !write_txn_.b_pending && !write_txn_.aw_seen;
    outputs.wready  = !write_txn_.b_pending && !write_txn_.w_seen;
    outputs.bvalid  = write_txn_.b_pending && (write_txn_.countdown == 0u);
    outputs.bresp   = (error_addrs_.find(align_word_addr(write_txn_.addr)) != error_addrs_.end()) ?
                      kAxiRespSlvErr : kAxiRespOkay;
    outputs.arready = !read_txn_.valid;
    outputs.rvalid  = read_txn_.valid && (read_txn_.countdown == 0u);
    outputs.rdata   = outputs.rvalid ? read_word_from(mem_, read_txn_.addr) : 0u;
    outputs.rresp   = (outputs.rvalid &&
                      (error_addrs_.find(align_word_addr(read_txn_.addr)) != error_addrs_.end())) ?
                      kAxiRespSlvErr : kAxiRespOkay;
    outputs.rlast   = outputs.rvalid;

    if (outputs.bvalid && bready) {
        write_txn_.b_pending = false;
        write_txn_.aw_seen = false;
        write_txn_.w_seen = false;
        write_txn_.countdown = 0u;
    }

    if (outputs.rvalid && rready) {
        read_txn_.valid = false;
        read_txn_.countdown = 0u;
    }

    if (outputs.arready && arvalid) {
        read_txn_.valid = true;
        read_txn_.addr = araddr;
        read_txn_.countdown = delay_for(araddr);
    } else {
        if (read_txn_.valid && (read_txn_.countdown != 0u)) {
            read_txn_.countdown = read_txn_.countdown - 1u;
        }
    }

    if (outputs.awready && awvalid) {
        write_txn_.aw_seen = true;
        write_txn_.addr = awaddr;
    }

    if (outputs.wready && wvalid) {
        write_txn_.w_seen = true;
        write_txn_.wdata = wdata;
        write_txn_.wstrb = wstrb;
    }

    if (!write_txn_.b_pending && write_txn_.aw_seen && write_txn_.w_seen) {
        write_txn_.b_pending = true;
        write_txn_.countdown = delay_for(write_txn_.addr);

        if (write_txn_.countdown == 0u) {
            if (error_addrs_.find(align_word_addr(write_txn_.addr)) == error_addrs_.end()) {
                write_word_to(&mem_, write_txn_.addr, write_txn_.wdata, write_txn_.wstrb);
            }
        }
    } else {
        if (write_txn_.b_pending && (write_txn_.countdown != 0u)) {
            write_txn_.countdown = write_txn_.countdown - 1u;
            if ((write_txn_.countdown == 0u) &&
                (error_addrs_.find(align_word_addr(write_txn_.addr)) == error_addrs_.end())) {
                write_word_to(&mem_, write_txn_.addr, write_txn_.wdata, write_txn_.wstrb);
            }
        }
    }

    return outputs;
}

std::uint32_t AxiMemoryModel::align_word_addr(std::uint32_t addr) {
    return addr & ~0x3u;
}

std::uint32_t AxiMemoryModel::read_word_from(const std::vector<std::uint8_t>& mem, std::uint32_t addr) {
    std::uint32_t base = align_word_addr(addr);
    if ((base + 3u) >= mem.size()) {
        throw std::out_of_range("AXI memory word read out of range");
    }

    return static_cast<std::uint32_t>(mem.at(base + 0u)) |
           (static_cast<std::uint32_t>(mem.at(base + 1u)) << 8) |
           (static_cast<std::uint32_t>(mem.at(base + 2u)) << 16) |
           (static_cast<std::uint32_t>(mem.at(base + 3u)) << 24);
}

void AxiMemoryModel::write_word_to(std::vector<std::uint8_t>* mem, std::uint32_t addr,
                                   std::uint32_t data, std::uint8_t wmask) {
    std::uint32_t base = align_word_addr(addr);
    if ((base + 3u) >= mem->size()) {
        throw std::out_of_range("AXI memory word write out of range");
    }

    if ((wmask & 0x1u) != 0u) {
        mem->at(base + 0u) = static_cast<std::uint8_t>(data & 0xFFu);
    }

    if ((wmask & 0x2u) != 0u) {
        mem->at(base + 1u) = static_cast<std::uint8_t>((data >> 8) & 0xFFu);
    }

    if ((wmask & 0x4u) != 0u) {
        mem->at(base + 2u) = static_cast<std::uint8_t>((data >> 16) & 0xFFu);
    }

    if ((wmask & 0x8u) != 0u) {
        mem->at(base + 3u) = static_cast<std::uint8_t>((data >> 24) & 0xFFu);
    }
}

unsigned AxiMemoryModel::delay_for(std::uint32_t addr) const {
    auto it = delay_map_.find(align_word_addr(addr));
    if (it != delay_map_.end()) {
        return it->second;
    }

    return default_delay_;
}
