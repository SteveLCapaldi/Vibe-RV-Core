`timescale 1ns / 1ps

`include "core_params.vh"
`include "axi_defines.vh"

module axi_adapter #(
    parameter XLEN = `RV_XLEN,
    parameter READ_ONLY = 1'b0
) (
    input                    clk,
    input                    rst_n,

    input                    local_req_i,
    input                    local_wen_i,
    input  [XLEN-1:0]        local_addr_i,
    input  [XLEN-1:0]        local_wdata_i,
    input  [3:0]             local_wmask_i,
    output                   local_ready_o,
    output [XLEN-1:0]        local_rdata_o,
    output                   local_err_o,

    output                   axi_awvalid_o,
    input                    axi_awready_i,
    output [XLEN-1:0]        axi_awaddr_o,
    output [7:0]             axi_awlen_o,
    output [2:0]             axi_awsize_o,
    output [1:0]             axi_awburst_o,

    output                   axi_wvalid_o,
    input                    axi_wready_i,
    output [XLEN-1:0]        axi_wdata_o,
    output [3:0]             axi_wstrb_o,
    output                   axi_wlast_o,

    input                    axi_bvalid_i,
    output                   axi_bready_o,
    input  [1:0]             axi_bresp_i,

    output                   axi_arvalid_o,
    input                    axi_arready_i,
    output [XLEN-1:0]        axi_araddr_o,
    output [7:0]             axi_arlen_o,
    output [2:0]             axi_arsize_o,
    output [1:0]             axi_arburst_o,

    input                    axi_rvalid_i,
    output                   axi_rready_o,
    input  [XLEN-1:0]        axi_rdata_i,
    input  [1:0]             axi_rresp_i,
    input                    axi_rlast_i
);

localparam [2:0] AXI_IDLE         = 3'd0;
localparam [2:0] AXI_READ_ADDR    = 3'd1;
localparam [2:0] AXI_READ_DATA    = 3'd2;
localparam [2:0] AXI_WRITE_ADDR   = 3'd3;
localparam [2:0] AXI_WRITE_RESP   = 3'd4;

reg [2:0]      state_r;
reg [XLEN-1:0] req_addr_r;
reg [XLEN-1:0] req_wdata_r;
reg [3:0]      req_wmask_r;
reg            req_wen_r;
reg            aw_done_r;
reg            w_done_r;

wire read_data_done_w;
wire write_resp_done_w;
wire write_req_legal_w;

assign write_req_legal_w = !READ_ONLY || !local_wen_i;

assign axi_awvalid_o = (state_r == AXI_WRITE_ADDR) && !aw_done_r;
assign axi_awaddr_o  = req_addr_r;
assign axi_awlen_o   = 8'd0;
assign axi_awsize_o  = `RV_AXI_SIZE_WORD;
assign axi_awburst_o = `RV_AXI_BURST_INCR;

assign axi_wvalid_o = (state_r == AXI_WRITE_ADDR) && !w_done_r;
assign axi_wdata_o  = req_wdata_r;
assign axi_wstrb_o  = req_wmask_r;
assign axi_wlast_o  = 1'b1;

assign axi_bready_o = (state_r == AXI_WRITE_RESP);

assign axi_arvalid_o = (state_r == AXI_READ_ADDR);
assign axi_araddr_o  = req_addr_r;
assign axi_arlen_o   = 8'd0;
assign axi_arsize_o  = `RV_AXI_SIZE_WORD;
assign axi_arburst_o = `RV_AXI_BURST_INCR;

assign axi_rready_o = (state_r == AXI_READ_DATA);

assign read_data_done_w  = (state_r == AXI_READ_DATA) && axi_rvalid_i && axi_rlast_i;
assign write_resp_done_w = (state_r == AXI_WRITE_RESP) && axi_bvalid_i;

assign local_ready_o = read_data_done_w || write_resp_done_w;
assign local_rdata_o = read_data_done_w ? axi_rdata_i : {XLEN{1'b0}};
assign local_err_o   = read_data_done_w ? (axi_rresp_i != `RV_AXI_RESP_OKAY) :
                       write_resp_done_w ? (axi_bresp_i != `RV_AXI_RESP_OKAY) :
                       1'b0;

always @(posedge clk or negedge rst_n) begin
    if (!rst_n) begin
        state_r     <= AXI_IDLE;
        req_addr_r  <= {XLEN{1'b0}};
        req_wdata_r <= {XLEN{1'b0}};
        req_wmask_r <= 4'b0000;
        req_wen_r   <= 1'b0;
        aw_done_r   <= 1'b0;
        w_done_r    <= 1'b0;
    end else begin
        case (state_r)
            AXI_IDLE: begin
                aw_done_r <= 1'b0;
                w_done_r  <= 1'b0;

                if (local_req_i && write_req_legal_w) begin
                    req_addr_r  <= local_addr_i;
                    req_wdata_r <= local_wdata_i;
                    req_wmask_r <= local_wmask_i;
                    req_wen_r   <= local_wen_i;

                    if (local_wen_i) begin
                        state_r <= AXI_WRITE_ADDR;
                    end else begin
                        state_r <= AXI_READ_ADDR;
                    end
                end
            end

            AXI_READ_ADDR: begin
                if (axi_arready_i) begin
                    state_r <= AXI_READ_DATA;
                end
            end

            AXI_READ_DATA: begin
                if (read_data_done_w) begin
                    state_r <= AXI_IDLE;
                end
            end

            AXI_WRITE_ADDR: begin
                if (axi_awready_i) begin
                    aw_done_r <= 1'b1;
                end

                if (axi_wready_i) begin
                    w_done_r <= 1'b1;
                end

                if (((aw_done_r || axi_awready_i) == 1'b1) &&
                    ((w_done_r || axi_wready_i) == 1'b1)) begin
                    state_r   <= AXI_WRITE_RESP;
                    aw_done_r <= 1'b0;
                    w_done_r  <= 1'b0;
                end
            end

            AXI_WRITE_RESP: begin
                if (write_resp_done_w) begin
                    state_r <= AXI_IDLE;
                end
            end

            default: begin
                state_r <= AXI_IDLE;
            end
        endcase
    end
end

endmodule
