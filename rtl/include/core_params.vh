`ifndef RV_CORE_PARAMS_VH
`define RV_CORE_PARAMS_VH

// -----------------------------------------------------------------------------
// Core-wide parameter macros
// -----------------------------------------------------------------------------
// The first implementation target is a 32-bit integer core.
// These macros are kept in a dedicated header so every RTL module can share the
// same width and reset conventions without duplicating literals.

`define RV_XLEN        32
`define RV_GPR_NUM     32
`define RV_GPR_ADDR_W   5
`define RV_RESET_PC    32'h0000_0000

`endif
