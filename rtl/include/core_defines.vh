`ifndef RV_CORE_DEFINES_VH
`define RV_CORE_DEFINES_VH

// -----------------------------------------------------------------------------
// Instruction field positions
// -----------------------------------------------------------------------------

`define RV_OPCODE_MSB   6
`define RV_OPCODE_LSB   0
`define RV_RD_MSB      11
`define RV_RD_LSB       7
`define RV_FUNCT3_MSB  14
`define RV_FUNCT3_LSB  12
`define RV_RS1_MSB     19
`define RV_RS1_LSB     15
`define RV_RS2_MSB     24
`define RV_RS2_LSB     20
`define RV_FUNCT7_MSB  31
`define RV_FUNCT7_LSB  25

// -----------------------------------------------------------------------------
// Supported instruction opcodes through Phase 4
// -----------------------------------------------------------------------------

`define RV_OPCODE_LUI      7'b0110111
`define RV_OPCODE_AUIPC    7'b0010111
`define RV_OPCODE_JAL      7'b1101111
`define RV_OPCODE_JALR     7'b1100111
`define RV_OPCODE_BRANCH   7'b1100011
`define RV_OPCODE_MISC_MEM 7'b0001111
`define RV_OPCODE_LOAD     7'b0000011
`define RV_OPCODE_STORE    7'b0100011
`define RV_OPCODE_OP_IMM   7'b0010011
`define RV_OPCODE_OP       7'b0110011
`define RV_OPCODE_SYSTEM   7'b1110011

// -----------------------------------------------------------------------------
// Common funct3 values
// -----------------------------------------------------------------------------

`define RV_FUNCT3_ADD_SUB  3'b000
`define RV_FUNCT3_SLL      3'b001
`define RV_FUNCT3_SLT      3'b010
`define RV_FUNCT3_SLTU     3'b011
`define RV_FUNCT3_XOR      3'b100
`define RV_FUNCT3_SRL_SRA  3'b101
`define RV_FUNCT3_OR       3'b110
`define RV_FUNCT3_AND      3'b111

// -----------------------------------------------------------------------------
// Branch funct3 values
// -----------------------------------------------------------------------------

`define RV_BRANCH_BEQ      3'b000
`define RV_BRANCH_BNE      3'b001
`define RV_BRANCH_BLT      3'b100
`define RV_BRANCH_BGE      3'b101
`define RV_BRANCH_BLTU     3'b110
`define RV_BRANCH_BGEU     3'b111

// -----------------------------------------------------------------------------
// Load/store funct3 values
// -----------------------------------------------------------------------------

`define RV_LOAD_LB         3'b000
`define RV_LOAD_LH         3'b001
`define RV_LOAD_LW         3'b010
`define RV_LOAD_LBU        3'b100
`define RV_LOAD_LHU        3'b101

`define RV_STORE_SB        3'b000
`define RV_STORE_SH        3'b001
`define RV_STORE_SW        3'b010

// -----------------------------------------------------------------------------
// CSR funct3 values
// -----------------------------------------------------------------------------

`define RV_FUNCT3_CSRRW    3'b001
`define RV_FUNCT3_CSRRS    3'b010
`define RV_FUNCT3_CSRRC    3'b011
`define RV_FUNCT3_CSRRWI   3'b101
`define RV_FUNCT3_CSRRSI   3'b110
`define RV_FUNCT3_CSRRCI   3'b111

// -----------------------------------------------------------------------------
// SYSTEM immediate encodings used in Phase 5
// -----------------------------------------------------------------------------

`define RV_SYSTEM_IMM_ECALL   12'h000
`define RV_SYSTEM_IMM_EBREAK  12'h001
`define RV_SYSTEM_IMM_MRET    12'h302

// -----------------------------------------------------------------------------
// Common funct7 values
// -----------------------------------------------------------------------------

`define RV_FUNCT7_BASE     7'b0000000
`define RV_FUNCT7_SUB_SRA  7'b0100000

// -----------------------------------------------------------------------------
// Operand select encodings
// -----------------------------------------------------------------------------
// Phase 1 already needs three sources for operand 1:
// 1. rs1 data
// 2. current PC
// 3. constant zero, required by LUI

`define RV_OP1_SEL_W       2
`define RV_OP1_SEL_RS1     2'b00
`define RV_OP1_SEL_PC      2'b01
`define RV_OP1_SEL_ZERO    2'b10

`define RV_OP2_SEL_W       2
`define RV_OP2_SEL_RS2     2'b00
`define RV_OP2_SEL_IMM     2'b01

// -----------------------------------------------------------------------------
// ALU operation encodings
// -----------------------------------------------------------------------------

`define RV_ALU_OP_W        4
`define RV_ALU_OP_ADD      4'd0
`define RV_ALU_OP_SUB      4'd1
`define RV_ALU_OP_AND      4'd2
`define RV_ALU_OP_OR       4'd3
`define RV_ALU_OP_XOR      4'd4
`define RV_ALU_OP_SLT      4'd5
`define RV_ALU_OP_SLTU     4'd6
`define RV_ALU_OP_SLL      4'd7
`define RV_ALU_OP_SRL      4'd8
`define RV_ALU_OP_SRA      4'd9

// -----------------------------------------------------------------------------
// Control-flow type encodings
// -----------------------------------------------------------------------------
// Phase 2 introduces a small control-flow classification so EXU and IFU can
// cooperate without dragging in later trap/CSR machinery.

`define RV_CTRL_FLOW_W        2
`define RV_CTRL_FLOW_NONE     2'b00
`define RV_CTRL_FLOW_JAL      2'b01
`define RV_CTRL_FLOW_JALR     2'b10
`define RV_CTRL_FLOW_BRANCH   2'b11

// -----------------------------------------------------------------------------
// Memory access size encodings
// -----------------------------------------------------------------------------

`define RV_MEM_SIZE_W      2
`define RV_MEM_SIZE_B      2'b00
`define RV_MEM_SIZE_H      2'b01
`define RV_MEM_SIZE_WORD   2'b10

// -----------------------------------------------------------------------------
// CSR operation encodings
// -----------------------------------------------------------------------------

`define RV_CSR_OP_W        2
`define RV_CSR_OP_RW       2'b00
`define RV_CSR_OP_RS       2'b01
`define RV_CSR_OP_RC       2'b10

// -----------------------------------------------------------------------------
// CSR addresses used through Phase 9
// -----------------------------------------------------------------------------

`define RV_CSR_ADDR_W         12
`define RV_CSR_MSTATUS        12'h300
`define RV_CSR_MISA           12'h301
`define RV_CSR_MIE            12'h304
`define RV_CSR_MTVEC          12'h305
`define RV_CSR_MCOUNTINHIBIT  12'h320
`define RV_CSR_MSCRATCH       12'h340
`define RV_CSR_MEPC           12'h341
`define RV_CSR_MCAUSE         12'h342
`define RV_CSR_MTVAL          12'h343
`define RV_CSR_MIP            12'h344
`define RV_CSR_CYCLE          12'hC00
`define RV_CSR_TIME           12'hC01
`define RV_CSR_INSTRET        12'hC02
`define RV_CSR_CYCLEH         12'hC80
`define RV_CSR_TIMEH          12'hC81
`define RV_CSR_INSTRETH       12'hC82

// -----------------------------------------------------------------------------
// CSR bit positions used by the minimal machine-mode CSR set
// -----------------------------------------------------------------------------

`define RV_CSR_MSTATUS_MIE_BIT     3
`define RV_CSR_MSTATUS_MPIE_BIT    7
`define RV_CSR_MSTATUS_MPP_MSB     12
`define RV_CSR_MSTATUS_MPP_LSB     11

`define RV_CSR_MIE_MSIE_BIT        3
`define RV_CSR_MIE_MTIE_BIT        7
`define RV_CSR_MIE_MEIE_BIT        11

`define RV_CSR_MIP_MSIP_BIT        3
`define RV_CSR_MIP_MTIP_BIT        7
`define RV_CSR_MIP_MEIP_BIT        11

`define RV_CSR_MCOUNTINHIBIT_CY_BIT 0
`define RV_CSR_MCOUNTINHIBIT_TM_BIT 1
`define RV_CSR_MCOUNTINHIBIT_IR_BIT 2

// -----------------------------------------------------------------------------
// System instruction classification
// -----------------------------------------------------------------------------

`define RV_SYSTEM_OP_W         3
`define RV_SYSTEM_OP_NONE      3'b000
`define RV_SYSTEM_OP_ECALL     3'b001
`define RV_SYSTEM_OP_EBREAK    3'b010
`define RV_SYSTEM_OP_MRET      3'b011

// -----------------------------------------------------------------------------
// Synchronous exception cause codes used in Phase 5
// -----------------------------------------------------------------------------

`define RV_EXC_INST_ADDR_MISALIGNED   5'd0
`define RV_EXC_INST_ACCESS_FAULT      5'd1
`define RV_EXC_ILLEGAL_INSTR          5'd2
`define RV_EXC_BREAKPOINT             5'd3
`define RV_EXC_LOAD_ADDR_MISALIGNED   5'd4
`define RV_EXC_LOAD_ACCESS_FAULT      5'd5
`define RV_EXC_STORE_ADDR_MISALIGNED  5'd6
`define RV_EXC_STORE_ACCESS_FAULT     5'd7
`define RV_EXC_ECALL_MMODE            5'd11

// -----------------------------------------------------------------------------
// Machine interrupt cause codes used in Phase 6
// -----------------------------------------------------------------------------

`define RV_IRQ_MSOFT                  5'd3
`define RV_IRQ_MTIMER                 5'd7
`define RV_IRQ_MEXT                   5'd11

`endif
