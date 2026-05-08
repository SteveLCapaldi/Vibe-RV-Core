#include "riscv_smoke_suite.h"

#include <cstdint>
#include <vector>

namespace {

std::uint32_t encode_u_type(std::uint32_t imm20, std::uint32_t rd, std::uint32_t opcode) {
    return ((imm20 & 0xFFFFFu) << 12) | ((rd & 0x1Fu) << 7) | (opcode & 0x7Fu);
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

std::uint32_t encode_ecall() {
    return 0x00000073u;
}

std::uint32_t encode_mret() {
    return 0x30200073u;
}

std::int32_t branch_offset(std::uint32_t src_pc, std::uint32_t dst_pc) {
    return static_cast<std::int32_t>(dst_pc) - static_cast<std::int32_t>(src_pc);
}

std::int32_t jal_offset(std::uint32_t src_pc, std::uint32_t dst_pc) {
    return static_cast<std::int32_t>(dst_pc) - static_cast<std::int32_t>(src_pc);
}

RiscvSmokeTest make_alu_smoke() {
    RiscvSmokeTest test{};
    test.name = "smoke-rv32ui-p-alu";
    test.max_cycles = 128u;
    test.include_in_axi_smoke = true;

    std::uint32_t fail_pc = 0x00000074u;
    test.imem_words = {
        {0x00000000u, encode_i_type(static_cast<std::int32_t>(kRiscvTestsTohost), 0u, 0x0u, 1u, 0x13u)},
        {0x00000004u, encode_i_type(1, 0u, 0x0u, 2u, 0x13u)},
        {0x00000008u, encode_i_type(6, 0u, 0x0u, 3u, 0x13u)},
        {0x0000000Cu, encode_r_type(0x00u, 3u, 3u, 0x0u, 4u, 0x33u)},
        {0x00000010u, encode_r_type(0x20u, 2u, 4u, 0x0u, 5u, 0x33u)},
        {0x00000014u, encode_r_type(0x00u, 4u, 5u, 0x7u, 6u, 0x33u)},
        {0x00000018u, encode_r_type(0x00u, 2u, 5u, 0x6u, 7u, 0x33u)},
        {0x0000001Cu, encode_r_type(0x00u, 5u, 7u, 0x4u, 8u, 0x33u)},
        {0x00000020u, encode_r_type(0x00u, 3u, 2u, 0x1u, 9u, 0x33u)},
        {0x00000024u, encode_r_type(0x00u, 3u, 9u, 0x5u, 10u, 0x33u)},
        {0x00000028u, encode_i_type(-8, 0u, 0x0u, 11u, 0x13u)},
        {0x0000002Cu, encode_r_type(0x20u, 2u, 11u, 0x5u, 12u, 0x33u)},
        {0x00000030u, encode_r_type(0x00u, 3u, 2u, 0x2u, 13u, 0x33u)},
        {0x00000034u, encode_r_type(0x00u, 3u, 2u, 0x3u, 14u, 0x33u)},
        {0x00000038u, encode_i_type(12, 0u, 0x0u, 15u, 0x13u)},
        {0x0000003Cu, encode_b_type(branch_offset(0x0000003Cu, fail_pc), 15u, 4u, 0x1u, 0x63u)},
        {0x00000040u, encode_i_type(11, 0u, 0x0u, 15u, 0x13u)},
        {0x00000044u, encode_b_type(branch_offset(0x00000044u, fail_pc), 15u, 5u, 0x1u, 0x63u)},
        {0x00000048u, encode_i_type(8, 0u, 0x0u, 15u, 0x13u)},
        {0x0000004Cu, encode_b_type(branch_offset(0x0000004Cu, fail_pc), 15u, 6u, 0x1u, 0x63u)},
        {0x00000050u, encode_i_type(11, 0u, 0x0u, 15u, 0x13u)},
        {0x00000054u, encode_b_type(branch_offset(0x00000054u, fail_pc), 15u, 7u, 0x1u, 0x63u)},
        {0x00000058u, encode_b_type(branch_offset(0x00000058u, fail_pc), 0u, 8u, 0x1u, 0x63u)},
        {0x0000005Cu, encode_i_type(64, 0u, 0x0u, 15u, 0x13u)},
        {0x00000060u, encode_b_type(branch_offset(0x00000060u, fail_pc), 15u, 9u, 0x1u, 0x63u)},
        {0x00000064u, encode_i_type(1, 0u, 0x0u, 15u, 0x13u)},
        {0x00000068u, encode_b_type(branch_offset(0x00000068u, fail_pc), 15u, 10u, 0x1u, 0x63u)},
        {0x0000006Cu, encode_i_type(-4, 0u, 0x0u, 15u, 0x13u)},
        {0x00000070u, encode_b_type(branch_offset(0x00000070u, fail_pc), 15u, 12u, 0x1u, 0x63u)},
        {0x00000074u, encode_i_type(1, 0u, 0x0u, 16u, 0x13u)},
        {0x00000078u, encode_b_type(branch_offset(0x00000078u, fail_pc), 16u, 13u, 0x1u, 0x63u)},
        {0x0000007Cu, encode_b_type(branch_offset(0x0000007Cu, fail_pc), 16u, 14u, 0x1u, 0x63u)},
        {0x00000080u, encode_i_type(1, 0u, 0x0u, 17u, 0x13u)},
        {0x00000084u, encode_s_type(0, 17u, 1u, 0x2u, 0x23u)},
        {0x00000088u, encode_i_type(2, 0u, 0x0u, 17u, 0x13u)},
        {0x0000008Cu, encode_s_type(0, 17u, 1u, 0x2u, 0x23u)}
    };

    return test;
}

RiscvSmokeTest make_branch_jump_smoke() {
    RiscvSmokeTest test{};
    test.name = "smoke-rv32ui-p-branch-jump";
    test.max_cycles = 128u;
    test.include_in_axi_smoke = false;

    std::uint32_t fail_pc = 0x0000004Cu;
    test.imem_words = {
        {0x00000000u, encode_i_type(static_cast<std::int32_t>(kRiscvTestsTohost), 0u, 0x0u, 1u, 0x13u)},
        {0x00000004u, encode_i_type(1, 0u, 0x0u, 2u, 0x13u)},
        {0x00000008u, encode_i_type(1, 0u, 0x0u, 3u, 0x13u)},
        {0x0000000Cu, encode_b_type(branch_offset(0x0000000Cu, 0x00000018u), 3u, 2u, 0x0u, 0x63u)},
        {0x00000010u, encode_i_type(2, 0u, 0x0u, 11u, 0x13u)},
        {0x00000014u, encode_s_type(0, 11u, 1u, 0x2u, 0x23u)},
        {0x00000018u, encode_b_type(branch_offset(0x00000018u, fail_pc), 3u, 2u, 0x1u, 0x63u)},
        {0x0000001Cu, encode_j_type(jal_offset(0x0000001Cu, 0x00000028u), 4u, 0x6Fu)},
        {0x00000020u, encode_i_type(3, 0u, 0x0u, 11u, 0x13u)},
        {0x00000024u, encode_s_type(0, 11u, 1u, 0x2u, 0x23u)},
        {0x00000028u, encode_i_type(0x20, 0u, 0x0u, 10u, 0x13u)},
        {0x0000002Cu, encode_b_type(branch_offset(0x0000002Cu, fail_pc), 10u, 4u, 0x1u, 0x63u)},
        {0x00000030u, encode_i_type(0x38, 0u, 0x0u, 6u, 0x13u)},
        {0x00000034u, encode_i_type(0, 6u, 0x0u, 5u, 0x67u)},
        {0x00000038u, encode_b_type(branch_offset(0x00000038u, fail_pc), 6u, 5u, 0x1u, 0x63u)},
        {0x0000003Cu, encode_i_type(1, 0u, 0x0u, 11u, 0x13u)},
        {0x00000040u, encode_s_type(0, 11u, 1u, 0x2u, 0x23u)},
        {0x00000044u, encode_i_type(1, 0u, 0x0u, 11u, 0x13u)},
        {0x00000048u, encode_s_type(0, 11u, 1u, 0x2u, 0x23u)},
        {0x0000004Cu, encode_i_type(5, 0u, 0x0u, 11u, 0x13u)},
        {0x00000050u, encode_s_type(0, 11u, 1u, 0x2u, 0x23u)}
    };

    return test;
}

RiscvSmokeTest make_load_store_smoke() {
    RiscvSmokeTest test{};
    test.name = "smoke-rv32ui-p-load-store";
    test.max_cycles = 128u;
    test.include_in_axi_smoke = true;

    std::uint32_t fail_pc = 0x0000005Cu;
    test.imem_words = {
        {0x00000000u, encode_i_type(static_cast<std::int32_t>(kRiscvTestsTohost), 0u, 0x0u, 1u, 0x13u)},
        {0x00000004u, encode_i_type(static_cast<std::int32_t>(kRiscvTestsDataBase), 0u, 0x0u, 2u, 0x13u)},
        {0x00000008u, encode_u_type(0x12345u, 3u, 0x37u)},
        {0x0000000Cu, encode_i_type(0x678, 3u, 0x0u, 3u, 0x13u)},
        {0x00000010u, encode_s_type(0, 3u, 2u, 0x2u, 0x23u)},
        {0x00000014u, encode_i_type(0, 2u, 0x2u, 4u, 0x03u)},
        {0x00000018u, encode_b_type(branch_offset(0x00000018u, fail_pc), 3u, 4u, 0x1u, 0x63u)},
        {0x0000001Cu, encode_i_type(0x80, 0u, 0x0u, 5u, 0x13u)},
        {0x00000020u, encode_s_type(4, 5u, 2u, 0x0u, 0x23u)},
        {0x00000024u, encode_i_type(4, 2u, 0x0u, 6u, 0x03u)},
        {0x00000028u, encode_i_type(-128, 0u, 0x0u, 10u, 0x13u)},
        {0x0000002Cu, encode_b_type(branch_offset(0x0000002Cu, fail_pc), 10u, 6u, 0x1u, 0x63u)},
        {0x00000030u, encode_i_type(4, 2u, 0x4u, 7u, 0x03u)},
        {0x00000034u, encode_i_type(0x80, 0u, 0x0u, 10u, 0x13u)},
        {0x00000038u, encode_b_type(branch_offset(0x00000038u, fail_pc), 10u, 7u, 0x1u, 0x63u)},
        {0x0000003Cu, encode_i_type(0x234, 0u, 0x0u, 5u, 0x13u)},
        {0x00000040u, encode_s_type(6, 5u, 2u, 0x1u, 0x23u)},
        {0x00000044u, encode_i_type(6, 2u, 0x1u, 8u, 0x03u)},
        {0x00000048u, encode_b_type(branch_offset(0x00000048u, fail_pc), 5u, 8u, 0x1u, 0x63u)},
        {0x0000004Cu, encode_i_type(6, 2u, 0x5u, 9u, 0x03u)},
        {0x00000050u, encode_b_type(branch_offset(0x00000050u, fail_pc), 5u, 9u, 0x1u, 0x63u)},
        {0x00000054u, encode_i_type(1, 0u, 0x0u, 11u, 0x13u)},
        {0x00000058u, encode_s_type(0, 11u, 1u, 0x2u, 0x23u)},
        {0x0000005Cu, encode_i_type(6, 0u, 0x0u, 11u, 0x13u)},
        {0x00000060u, encode_s_type(0, 11u, 1u, 0x2u, 0x23u)}
    };

    return test;
}

RiscvSmokeTest make_csr_smoke() {
    RiscvSmokeTest test{};
    test.name = "smoke-rv32mi-p-csr";
    test.max_cycles = 192u;
    test.include_in_axi_smoke = true;

    std::uint32_t fail_pc = 0x00000058u;
    test.imem_words = {
        {0x00000000u, encode_i_type(static_cast<std::int32_t>(kRiscvTestsTohost), 0u, 0x0u, 1u, 0x13u)},
        {0x00000004u, encode_csr(0x300u, 8u, 0x6u, 0u)},
        {0x00000008u, encode_csr(0x300u, 0u, 0x2u, 2u)},
        {0x0000000Cu, encode_i_type(8, 0u, 0x0u, 10u, 0x13u)},
        {0x00000010u, encode_r_type(0x00u, 10u, 2u, 0x7u, 2u, 0x33u)},
        {0x00000014u, encode_b_type(branch_offset(0x00000014u, fail_pc), 10u, 2u, 0x1u, 0x63u)},
        {0x00000018u, encode_u_type(0x1u, 3u, 0x37u)},
        {0x0000001Cu, encode_i_type(-1920, 3u, 0x0u, 3u, 0x13u)},
        {0x00000020u, encode_csr(0x304u, 3u, 0x1u, 0u)},
        {0x00000024u, encode_csr(0x304u, 0u, 0x2u, 4u)},
        {0x00000028u, encode_b_type(branch_offset(0x00000028u, fail_pc), 3u, 4u, 0x1u, 0x63u)},
        {0x0000002Cu, encode_csr(0x301u, 0u, 0x2u, 5u)},
        {0x00000030u, encode_b_type(branch_offset(0x00000030u, fail_pc), 0u, 5u, 0x1u, 0x63u)},
        {0x00000034u, encode_i_type(7, 0u, 0x0u, 6u, 0x13u)},
        {0x00000038u, encode_csr(0x320u, 6u, 0x1u, 0u)},
        {0x0000003Cu, encode_csr(0x320u, 0u, 0x2u, 7u)},
        {0x00000040u, encode_i_type(5, 0u, 0x0u, 10u, 0x13u)},
        {0x00000044u, encode_b_type(branch_offset(0x00000044u, fail_pc), 10u, 7u, 0x1u, 0x63u)},
        {0x00000048u, encode_csr(0x300u, 0u, 0x7u, 0u)},
        {0x0000004Cu, encode_csr(0x320u, 0u, 0x7u, 0u)},
        {0x00000050u, encode_i_type(1, 0u, 0x0u, 11u, 0x13u)},
        {0x00000054u, encode_s_type(0, 11u, 1u, 0x2u, 0x23u)},
        {0x00000058u, encode_i_type(7, 0u, 0x0u, 11u, 0x13u)},
        {0x0000005Cu, encode_s_type(0, 11u, 1u, 0x2u, 0x23u)}
    };

    return test;
}

RiscvSmokeTest make_trap_mret_smoke() {
    RiscvSmokeTest test{};
    test.name = "smoke-rv32mi-p-trap-mret";
    test.max_cycles = 256u;
    test.include_in_axi_smoke = true;

    test.imem_words = {
        {0x00000000u, encode_i_type(static_cast<std::int32_t>(kRiscvTestsTohost), 0u, 0x0u, 1u, 0x13u)},
        {0x00000004u, encode_i_type(static_cast<std::int32_t>(kRiscvTestsTrapBase), 0u, 0x0u, 2u, 0x13u)},
        {0x00000008u, encode_csr(0x305u, 2u, 0x1u, 0u)},
        {0x0000000Cu, encode_csr(0x340u, 0u, 0x1u, 0u)},
        {0x00000010u, encode_ecall()},
        {0x00000014u, 0xFFFFFFFFu},
        {0x00000018u, encode_csr(0x340u, 0u, 0x2u, 3u)},
        {0x0000001Cu, encode_i_type(3, 0u, 0x0u, 10u, 0x13u)},
        {0x00000020u, encode_b_type(branch_offset(0x00000020u, 0x0000002Cu), 10u, 3u, 0x1u, 0x63u)},
        {0x00000024u, encode_i_type(1, 0u, 0x0u, 11u, 0x13u)},
        {0x00000028u, encode_s_type(0, 11u, 1u, 0x2u, 0x23u)},
        {0x0000002Cu, encode_i_type(1, 0u, 0x0u, 11u, 0x13u)},
        {0x00000030u, encode_s_type(0, 11u, 1u, 0x2u, 0x23u)},
        {0x00000034u, encode_i_type(8, 0u, 0x0u, 11u, 0x13u)},
        {0x00000038u, encode_s_type(0, 11u, 1u, 0x2u, 0x23u)},

        {0x00000100u, encode_csr(0x342u, 0u, 0x2u, 4u)},
        {0x00000104u, encode_i_type(11, 0u, 0x0u, 5u, 0x13u)},
        {0x00000108u, encode_b_type(branch_offset(0x00000108u, 0x0000011Cu), 5u, 4u, 0x0u, 0x63u)},
        {0x0000010Cu, encode_i_type(2, 0u, 0x0u, 5u, 0x13u)},
        {0x00000110u, encode_b_type(branch_offset(0x00000110u, 0x0000013Cu), 5u, 4u, 0x0u, 0x63u)},
        {0x00000114u, encode_i_type(9, 0u, 0x0u, 11u, 0x13u)},
        {0x00000118u, encode_s_type(0, 11u, 1u, 0x2u, 0x23u)},
        {0x0000011Cu, encode_csr(0x340u, 0u, 0x2u, 6u)},
        {0x00000120u, encode_i_type(1, 0u, 0x0u, 7u, 0x13u)},
        {0x00000124u, encode_r_type(0x00u, 7u, 6u, 0x6u, 6u, 0x33u)},
        {0x00000128u, encode_csr(0x340u, 6u, 0x1u, 0u)},
        {0x0000012Cu, encode_csr(0x341u, 0u, 0x2u, 7u)},
        {0x00000130u, encode_i_type(4, 7u, 0x0u, 7u, 0x13u)},
        {0x00000134u, encode_csr(0x341u, 7u, 0x1u, 0u)},
        {0x00000138u, encode_mret()},
        {0x0000013Cu, encode_csr(0x340u, 0u, 0x2u, 6u)},
        {0x00000140u, encode_i_type(2, 0u, 0x0u, 7u, 0x13u)},
        {0x00000144u, encode_r_type(0x00u, 7u, 6u, 0x6u, 6u, 0x33u)},
        {0x00000148u, encode_csr(0x340u, 6u, 0x1u, 0u)},
        {0x0000014Cu, encode_csr(0x341u, 0u, 0x2u, 7u)},
        {0x00000150u, encode_i_type(4, 7u, 0x0u, 7u, 0x13u)},
        {0x00000154u, encode_csr(0x341u, 7u, 0x1u, 0u)},
        {0x00000158u, encode_mret()}
    };

    return test;
}

}  // namespace

std::vector<RiscvSmokeTest> build_riscv_smoke_tests() {
    std::vector<RiscvSmokeTest> tests;
    tests.push_back(make_alu_smoke());
    tests.push_back(make_branch_jump_smoke());
    tests.push_back(make_load_store_smoke());
    tests.push_back(make_csr_smoke());
    tests.push_back(make_trap_mret_smoke());
    return tests;
}

void load_riscv_smoke_test(const RiscvSmokeTest& test, SplitMemoryModel* mem) {
    for (const auto& word : test.imem_words) {
        mem->write_imem_word(word.addr, word.data);
    }

    for (const auto& word : test.dmem_words) {
        mem->write_dmem_word(word.addr, word.data);
    }
}

void load_riscv_smoke_test(const RiscvSmokeTest& test, AxiMemoryModel* imem,
                           AxiMemoryModel* dmem) {
    for (const auto& word : test.imem_words) {
        imem->write_word(word.addr, word.data);
    }

    for (const auto& word : test.dmem_words) {
        dmem->write_word(word.addr, word.data);
    }
}
