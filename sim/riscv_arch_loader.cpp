#include "riscv_arch_loader.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <functional>
#include <iomanip>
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

bool parse_bool(const std::string& text) {
    return (text == "1") || (text == "true") || (text == "True");
}

std::map<std::string, std::string> load_key_values(const std::string& path) {
    std::ifstream input(path);
    std::string line;
    std::map<std::string, std::string> result;

    if (!input.is_open()) {
        throw std::runtime_error("Failed to open metadata file: " + path);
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
        throw std::runtime_error("Failed to open binary image: " + bin_path);
    }

    while (input.get(byte_value)) {
        writer(addr, static_cast<std::uint8_t>(byte_value));
        addr = addr + 1u;
    }
}

void write_signature_stream(std::uint32_t begin, std::uint32_t end, const std::string& output_path,
                            const std::function<std::uint8_t(std::uint32_t)>& byte_reader) {
    std::ofstream output(output_path);

    if (!output.is_open()) {
        throw std::runtime_error("Failed to open signature output: " + output_path);
    }

    for (std::uint32_t addr = begin; addr < end; addr = addr + 4u) {
        std::uint32_t word = 0u;
        word |= static_cast<std::uint32_t>(byte_reader(addr + 0u));
        word |= static_cast<std::uint32_t>(byte_reader(addr + 1u)) << 8;
        word |= static_cast<std::uint32_t>(byte_reader(addr + 2u)) << 16;
        word |= static_cast<std::uint32_t>(byte_reader(addr + 3u)) << 24;
        output << std::hex << std::setw(8) << std::setfill('0') << word << '\n';
    }
}

std::vector<std::string> load_signature_lines(const std::string& path) {
    std::ifstream input(path);
    std::string line;
    std::vector<std::string> lines;

    if (!input.is_open()) {
        throw std::runtime_error("Failed to open signature file: " + path);
    }

    while (std::getline(input, line)) {
        lines.push_back(trim(line));
    }

    return lines;
}

}  // namespace

std::vector<ArchTestCase> load_arch_manifest(const std::string& manifest_path) {
    std::ifstream input(manifest_path);
    std::string line;
    std::vector<ArchTestCase> tests;

    if (!input.is_open()) {
        throw std::runtime_error("Failed to open arch manifest: " + manifest_path);
    }

    while (std::getline(input, line)) {
        std::size_t tab = line.find('\t');
        if (tab == std::string::npos) {
            continue;
        }

        ArchTestCase test{};
        auto kv = load_key_values(line.substr(tab + 1u));

        test.name = trim(line.substr(0u, tab));
        test.meta_path = line.substr(tab + 1u);
        test.source_path = kv.at("source");
        test.elf_path = kv.at("elf");
        test.bin_path = kv.at("bin");
        test.dump_path = kv.at("dump");
        test.signature_dut_local_path = kv.at("signature_dut_local");
        test.signature_ref_local_path = kv.at("signature_ref_local");
        test.signature_dut_axi_path = kv.at("signature_dut_axi");
        test.signature_ref_axi_path = kv.at("signature_ref_axi");
        test.tohost_addr = parse_u32(kv.at("tohost"));
        test.signature_begin = parse_u32(kv.at("signature_begin"));
        test.signature_end = parse_u32(kv.at("signature_end"));
        test.max_cycles = parse_unsigned(kv.at("max_cycles"));
        test.include_in_axi = parse_bool(kv.at("include_in_axi"));
        tests.push_back(test);
    }

    return tests;
}

std::vector<ArchTestCase> filter_arch_tests(const std::vector<ArchTestCase>& all_tests,
                                            const std::vector<std::string>& requested) {
    if (requested.empty()) {
        return all_tests;
    }

    std::vector<ArchTestCase> selected;

    for (const auto& name : requested) {
        auto it = std::find_if(all_tests.begin(), all_tests.end(),
                               [&](const ArchTestCase& test) {
                                   return test.name == name;
                               });
        if (it == all_tests.end()) {
            throw std::runtime_error("Unknown upstream arch-test: " + name);
        }
        selected.push_back(*it);
    }

    return selected;
}

void load_arch_binary(const ArchTestCase& test, SplitMemoryModel* mem) {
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

void load_arch_binary(const ArchTestCase& test, AxiMemoryModel* imem, AxiMemoryModel* dmem) {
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

void write_arch_signature_hex(const SplitMemoryModel& mem, std::uint32_t begin, std::uint32_t end,
                              const std::string& output_path) {
    write_signature_stream(begin, end, output_path,
                           [&](std::uint32_t addr) { return mem.read_dmem_byte(addr); });
}

void write_arch_signature_hex(const AxiMemoryModel& mem, std::uint32_t begin, std::uint32_t end,
                              const std::string& output_path) {
    write_signature_stream(begin, end, output_path,
                           [&](std::uint32_t addr) { return mem.read_byte(addr); });
}

bool compare_signature_files(const std::string& lhs_path, const std::string& rhs_path,
                             std::string* summary) {
    std::vector<std::string> lhs = load_signature_lines(lhs_path);
    std::vector<std::string> rhs = load_signature_lines(rhs_path);

    if (lhs.size() != rhs.size()) {
        std::ostringstream oss;
        oss << "signature length mismatch lhs=" << lhs.size()
            << " rhs=" << rhs.size();
        *summary = oss.str();
        return false;
    }

    for (std::size_t idx = 0u; idx < lhs.size(); ++idx) {
        if (lhs[idx] != rhs[idx]) {
            std::ostringstream oss;
            oss << "line " << (idx + 1u) << " dut=" << lhs[idx]
                << " ref=" << rhs[idx];
            *summary = oss.str();
            return false;
        }
    }

    *summary = "match";
    return true;
}
