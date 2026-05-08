#include "coremark_loader.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <map>
#include <sstream>
#include <stdexcept>

namespace {

std::string trim(const std::string& input) {
    std::size_t begin = 0u;
    std::size_t end = input.size();

    while ((begin < end) && (std::isspace(static_cast<unsigned char>(input[begin])) != 0)) {
        begin = begin + 1u;
    }

    while ((end > begin) && (std::isspace(static_cast<unsigned char>(input[end - 1u])) != 0)) {
        end = end - 1u;
    }

    return input.substr(begin, end - begin);
}

std::uint32_t parse_u32(const std::string& text) {
    return static_cast<std::uint32_t>(std::stoul(text, nullptr, 0));
}

unsigned parse_unsigned(const std::string& text) {
    return static_cast<unsigned>(std::stoul(text, nullptr, 0));
}

std::map<std::string, std::string> load_key_values(const std::string& path) {
    std::ifstream input(path);
    std::string line;
    std::map<std::string, std::string> result;

    if (!input.is_open()) {
        throw std::runtime_error("Failed to open CoreMark metadata file: " + path);
    }

    while (std::getline(input, line)) {
        std::size_t pos = line.find('=');
        if (pos == std::string::npos) {
            continue;
        }
        result.emplace(trim(line.substr(0u, pos)), trim(line.substr(pos + 1u)));
    }

    return result;
}

template <typename Writer>
void load_binary_with_writer(const std::string& bin_path, Writer&& writer) {
    std::ifstream input(bin_path, std::ios::binary);
    char byte_value = 0;
    std::uint32_t addr = 0u;

    if (!input.is_open()) {
        throw std::runtime_error("Failed to open CoreMark binary image: " + bin_path);
    }

    while (input.get(byte_value)) {
        writer(addr, static_cast<std::uint8_t>(byte_value));
        addr = addr + 1u;
    }
}

std::uint32_t read_word_split(const SplitMemoryModel& mem, std::uint32_t addr) {
    return mem.read_dmem_word(addr);
}

std::uint32_t read_word_axi(const AxiMemoryModel& mem, std::uint32_t addr) {
    return mem.read_word(addr);
}

template <typename WordReader>
CoreMarkResult read_result_impl(std::uint32_t addr, WordReader&& reader) {
    CoreMarkResult result{};
    std::uint32_t* words = reinterpret_cast<std::uint32_t*>(&result);
    std::size_t word_count = sizeof(CoreMarkResult) / sizeof(std::uint32_t);

    for (std::size_t idx = 0u; idx < word_count; ++idx) {
        words[idx] = reader(addr + static_cast<std::uint32_t>(idx * 4u));
    }

    return result;
}

template <typename ByteReader>
std::string read_log_impl(std::uint32_t addr, std::uint32_t length, std::uint32_t capacity,
                          ByteReader&& reader) {
    std::uint32_t limited = std::min(length, capacity);
    std::string result;
    result.reserve(limited);

    for (std::uint32_t idx = 0u; idx < limited; ++idx) {
        result.push_back(static_cast<char>(reader(addr + idx)));
    }

    return result;
}

}  // namespace

std::vector<CoreMarkCase> load_coremark_manifest(const std::string& manifest_path) {
    std::ifstream input(manifest_path);
    std::string line;
    std::vector<CoreMarkCase> tests;

    if (!input.is_open()) {
        throw std::runtime_error("Failed to open CoreMark manifest: " + manifest_path);
    }

    while (std::getline(input, line)) {
        std::size_t tab = line.find('\t');
        if (tab == std::string::npos) {
            continue;
        }

        CoreMarkCase test{};
        auto kv = load_key_values(line.substr(tab + 1u));

        test.name = trim(line.substr(0u, tab));
        test.meta_path = line.substr(tab + 1u);
        test.run_kind = kv.at("run_kind");
        test.elf_path = kv.at("elf");
        test.bin_path = kv.at("bin");
        test.dump_path = kv.at("dump");
        test.result_local_path = kv.at("result_local");
        test.result_axi_path = kv.at("result_axi");
        test.log_local_path = kv.at("log_local");
        test.log_axi_path = kv.at("log_axi");
        test.tohost_addr = parse_u32(kv.at("tohost"));
        test.report_addr = parse_u32(kv.at("report"));
        test.log_buffer_addr = parse_u32(kv.at("log_buffer"));
        test.log_capacity = parse_u32(kv.at("log_capacity"));
        test.iterations = parse_u32(kv.at("iterations"));
        test.max_cycles = parse_unsigned(kv.at("max_cycles"));
        tests.push_back(test);
    }

    return tests;
}

void load_coremark_binary(const CoreMarkCase& test, SplitMemoryModel* mem) {
    auto write_byte = [&](std::uint32_t addr, std::uint8_t value) {
        std::uint32_t word_addr = addr & ~0x3u;
        std::uint32_t shift = (addr & 0x3u) * 8u;
        std::uint32_t word_mask = static_cast<std::uint32_t>(0xFFu) << shift;
        std::uint32_t imem_word = mem->read_imem_word(word_addr);
        std::uint32_t dmem_word = mem->read_dmem_word(word_addr);
        std::uint32_t next_word = (imem_word & ~word_mask) |
                                  (static_cast<std::uint32_t>(value) << shift);
        mem->write_imem_word(word_addr, next_word);
        next_word = (dmem_word & ~word_mask) |
                    (static_cast<std::uint32_t>(value) << shift);
        mem->write_dmem_word(word_addr, next_word);
    };

    load_binary_with_writer(test.bin_path, write_byte);
}

void load_coremark_binary(const CoreMarkCase& test, AxiMemoryModel* imem, AxiMemoryModel* dmem) {
    auto write_byte = [&](std::uint32_t addr, std::uint8_t value) {
        std::uint32_t word_addr = addr & ~0x3u;
        std::uint32_t shift = (addr & 0x3u) * 8u;
        std::uint32_t word_mask = static_cast<std::uint32_t>(0xFFu) << shift;
        std::uint32_t imem_word = imem->read_word(word_addr);
        std::uint32_t dmem_word = dmem->read_word(word_addr);
        std::uint32_t next_word = (imem_word & ~word_mask) |
                                  (static_cast<std::uint32_t>(value) << shift);
        imem->write_word(word_addr, next_word);
        next_word = (dmem_word & ~word_mask) |
                    (static_cast<std::uint32_t>(value) << shift);
        dmem->write_word(word_addr, next_word);
    };

    load_binary_with_writer(test.bin_path, write_byte);
}

CoreMarkResult read_coremark_result(const SplitMemoryModel& mem, std::uint32_t addr) {
    return read_result_impl(addr, [&](std::uint32_t word_addr) {
        return read_word_split(mem, word_addr);
    });
}

CoreMarkResult read_coremark_result(const AxiMemoryModel& mem, std::uint32_t addr) {
    return read_result_impl(addr, [&](std::uint32_t word_addr) {
        return read_word_axi(mem, word_addr);
    });
}

std::string read_coremark_log(const SplitMemoryModel& mem, std::uint32_t addr, std::uint32_t length) {
    return read_log_impl(addr, length, 4096u, [&](std::uint32_t byte_addr) {
        return mem.read_dmem_byte(byte_addr);
    });
}

std::string read_coremark_log(const AxiMemoryModel& mem, std::uint32_t addr, std::uint32_t length) {
    return read_log_impl(addr, length, 4096u, [&](std::uint32_t byte_addr) {
        return mem.read_byte(byte_addr);
    });
}

std::uint64_t coremark_cycles(const CoreMarkResult& result) {
    return (static_cast<std::uint64_t>(result.cycle_hi) << 32) |
           static_cast<std::uint64_t>(result.cycle_lo);
}

std::uint64_t coremark_instret(const CoreMarkResult& result) {
    return (static_cast<std::uint64_t>(result.instret_hi) << 32) |
           static_cast<std::uint64_t>(result.instret_lo);
}

double coremark_cpi(const CoreMarkResult& result) {
    std::uint64_t instret = coremark_instret(result);
    if (instret == 0u) {
        return 0.0;
    }
    return static_cast<double>(coremark_cycles(result)) /
           static_cast<double>(instret);
}

double coremark_per_mhz(const CoreMarkResult& result) {
    std::uint64_t cycles = coremark_cycles(result);
    if (cycles == 0u) {
        return 0.0;
    }
    return static_cast<double>(result.iterations) * 1000000.0 /
           static_cast<double>(cycles);
}
