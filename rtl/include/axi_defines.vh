`ifndef RV_CORE_AXI_DEFINES_VH
`define RV_CORE_AXI_DEFINES_VH

// -----------------------------------------------------------------------------
// Minimal single-beat AXI4 subset constants used by Phase 8.
// -----------------------------------------------------------------------------
// The adapter only emits:
// - INCR bursts
// - LEN = 0 (single beat)
// - SIZE = 2 (32-bit word transfers)
// - WLAST = 1 for every write data beat

`define RV_AXI_RESP_OKAY   2'b00
`define RV_AXI_RESP_EXOKAY 2'b01
`define RV_AXI_RESP_SLVERR 2'b10
`define RV_AXI_RESP_DECERR 2'b11

`define RV_AXI_BURST_FIXED 2'b00
`define RV_AXI_BURST_INCR  2'b01
`define RV_AXI_BURST_WRAP  2'b10

`define RV_AXI_SIZE_BYTE   3'b000
`define RV_AXI_SIZE_HALF   3'b001
`define RV_AXI_SIZE_WORD   3'b010

`endif
