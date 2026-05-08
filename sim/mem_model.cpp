#include "mem_model.h"

#include <stdexcept>

namespace {

std::uint32_t align_word_addr(std::uint32_t addr) {
    return addr & ~0x3u;
}

}  // namespace

SplitMemoryModel::SplitMemoryModel(std::size_t imem_size, std::size_t dmem_size)
    : imem_(imem_size, 0u),
      dmem_(dmem_size, 0u),
      imem_default_delay_(0u),
      dmem_default_delay_(0u),
      imem_port_{false, false, 0u, 0u, 0u, 0u},
      dmem_port_{false, false, 0u, 0u, 0u, 0u} {}

void SplitMemoryModel::reset_ports() {
    imem_port_ = {false, false, 0u, 0u, 0u, 0u};
    dmem_port_ = {false, false, 0u, 0u, 0u, 0u};
}

void SplitMemoryModel::set_imem_default_delay(unsigned cycles) {
    imem_default_delay_ = cycles;
}

void SplitMemoryModel::set_dmem_default_delay(unsigned cycles) {
    dmem_default_delay_ = cycles;
}

void SplitMemoryModel::set_imem_delay(std::uint32_t addr, unsigned cycles) {
    imem_delay_map_[align_word_addr(addr)] = cycles;
}

void SplitMemoryModel::set_dmem_delay(std::uint32_t addr, unsigned cycles) {
    dmem_delay_map_[align_word_addr(addr)] = cycles;
}

void SplitMemoryModel::set_imem_error(std::uint32_t addr, bool enable) {
    std::uint32_t word_addr = align_word_addr(addr);
    if (enable) {
        imem_error_addrs_.insert(word_addr);
    } else {
        imem_error_addrs_.erase(word_addr);
    }
}

void SplitMemoryModel::set_dmem_error(std::uint32_t addr, bool enable) {
    std::uint32_t word_addr = align_word_addr(addr);
    if (enable) {
        dmem_error_addrs_.insert(word_addr);
    } else {
        dmem_error_addrs_.erase(word_addr);
    }
}

void SplitMemoryModel::write_imem_word(std::uint32_t addr, std::uint32_t data) {
    write_word_to(&imem_, addr, data, 0xFu);
}

void SplitMemoryModel::write_dmem_word(std::uint32_t addr, std::uint32_t data) {
    write_word_to(&dmem_, addr, data, 0xFu);
}

MemResponse SplitMemoryModel::step_imem(bool req, std::uint32_t addr) {
    return step_port(&imem_port_, &imem_, imem_default_delay_, imem_delay_map_,
                     imem_error_addrs_, req, false, addr, 0u, 0u);
}

MemResponse SplitMemoryModel::step_dmem(bool req, bool wen, std::uint32_t addr,
                                        std::uint32_t wdata, std::uint8_t wmask) {
    return step_port(&dmem_port_, &dmem_, dmem_default_delay_, dmem_delay_map_,
                     dmem_error_addrs_, req, wen, addr, wdata, wmask);
}

std::uint32_t SplitMemoryModel::read_imem_word(std::uint32_t addr) const {
    return read_word_from(imem_, addr);
}

std::uint32_t SplitMemoryModel::read_dmem_word(std::uint32_t addr) const {
    return read_word_from(dmem_, addr);
}

std::uint8_t SplitMemoryModel::read_dmem_byte(std::uint32_t addr) const {
    if (addr >= dmem_.size()) {
        throw std::out_of_range("DMEM byte read out of range");
    }
    return dmem_.at(addr);
}

MemResponse SplitMemoryModel::step_port(PendingRequest* port, std::vector<std::uint8_t>* mem,
                                        unsigned default_delay,
                                        const std::unordered_map<std::uint32_t, unsigned>& delay_map,
                                        const std::unordered_set<std::uint32_t>& error_addrs,
                                        bool req, bool wen, std::uint32_t addr,
                                        std::uint32_t wdata, std::uint8_t wmask) {
    MemResponse resp{};
    resp.ready = false;
    resp.rdata = 0u;
    resp.err = false;
    resp.write_committed = false;
    resp.write_addr = 0u;
    resp.write_data = 0u;
    resp.write_wmask = 0u;

    if (!req) {
        port->valid = false;
        return resp;
    }

    if (!port->valid || !same_request(*port, wen, addr, wdata, wmask)) {
        port->valid = true;
        port->wen = wen;
        port->addr = addr;
        port->wdata = wdata;
        port->wmask = wmask;
        port->countdown = delay_for(delay_map, default_delay, addr);
    }

    if (port->countdown != 0u) {
        port->countdown = port->countdown - 1u;
        return resp;
    }

    resp.ready = true;
    resp.err = (error_addrs.find(align_word_addr(port->addr)) != error_addrs.end());
    resp.rdata = read_word_from(*mem, port->addr);

    if (port->wen && !resp.err) {
        write_word_to(mem, port->addr, port->wdata, port->wmask);
        resp.write_committed = true;
        resp.write_addr = port->addr;
        resp.write_data = port->wdata;
        resp.write_wmask = port->wmask;
    }

    port->valid = false;
    return resp;
}

std::uint32_t SplitMemoryModel::read_word_from(const std::vector<std::uint8_t>& mem, std::uint32_t addr) {
    std::uint32_t base = align_word_addr(addr);
    if ((base + 3u) >= mem.size()) {
        throw std::out_of_range("Memory word read out of range");
    }

    return static_cast<std::uint32_t>(mem.at(base + 0u)) |
           (static_cast<std::uint32_t>(mem.at(base + 1u)) << 8) |
           (static_cast<std::uint32_t>(mem.at(base + 2u)) << 16) |
           (static_cast<std::uint32_t>(mem.at(base + 3u)) << 24);
}

void SplitMemoryModel::write_word_to(std::vector<std::uint8_t>* mem, std::uint32_t addr,
                                     std::uint32_t data, std::uint8_t wmask) {
    std::uint32_t base = align_word_addr(addr);
    if ((base + 3u) >= mem->size()) {
        throw std::out_of_range("Memory word write out of range");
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

bool SplitMemoryModel::same_request(const PendingRequest& req, bool wen, std::uint32_t addr,
                                    std::uint32_t wdata, std::uint8_t wmask) {
    return req.valid &&
           (req.wen == wen) &&
           (req.addr == addr) &&
           (req.wdata == wdata) &&
           (req.wmask == wmask);
}

unsigned SplitMemoryModel::delay_for(const std::unordered_map<std::uint32_t, unsigned>& delay_map,
                                     unsigned default_delay, std::uint32_t addr) const {
    auto it = delay_map.find(align_word_addr(addr));
    if (it != delay_map.end()) {
        return it->second;
    }
    return default_delay;
}
