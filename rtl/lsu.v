`timescale 1ns / 1ps

`include "core_params.vh"
`include "core_defines.vh"

module lsu #(
    parameter XLEN = `RV_XLEN
) (
    input                       mem_valid_i,
    input                       mem_write_i,
    input  [`RV_MEM_SIZE_W-1:0] mem_size_i,
    input                       load_unsigned_i,
    input  [XLEN-1:0]           addr_i,
    input  [XLEN-1:0]           store_data_i,
    input                       dmem_ready_i,
    input  [XLEN-1:0]           dmem_rdata_i,
    input                       dmem_err_i,
    output                      dmem_req_o,
    output                      dmem_wen_o,
    output [XLEN-1:0]           dmem_addr_o,
    output [XLEN-1:0]           dmem_wdata_o,
    output [3:0]                dmem_wmask_o,
    output                      stall_o,
    output                      resp_valid_o,
    output [XLEN-1:0]           load_data_o,
    output                      load_addr_misaligned_o,
    output                      store_addr_misaligned_o,
    output                      load_access_fault_o,
    output                      store_access_fault_o,
    output [XLEN-1:0]           fault_addr_o
);

reg        half_misaligned_r;
reg        word_misaligned_r;
reg [3:0]  dmem_wmask_r;
reg [31:0] dmem_wdata_r;
reg [7:0]  load_byte_r;
reg [15:0] load_half_r;
reg [31:0] load_data_r;

wire misaligned_w;
wire issue_req_w;

always @(*) begin
    case (mem_size_i)
        `RV_MEM_SIZE_B: begin
            half_misaligned_r = 1'b0;
            word_misaligned_r = 1'b0;
        end

        `RV_MEM_SIZE_H: begin
            half_misaligned_r = addr_i[0];
            word_misaligned_r = 1'b0;
        end

        `RV_MEM_SIZE_WORD: begin
            half_misaligned_r = 1'b0;
            word_misaligned_r = |addr_i[1:0];
        end

        default: begin
            half_misaligned_r = 1'b0;
            word_misaligned_r = |addr_i[1:0];
        end
    endcase
end

assign misaligned_w = mem_valid_i && (half_misaligned_r || word_misaligned_r);
assign issue_req_w  = mem_valid_i && !misaligned_w;

assign load_addr_misaligned_o  = misaligned_w && !mem_write_i;
assign store_addr_misaligned_o = misaligned_w && mem_write_i;

assign dmem_req_o  = issue_req_w;
assign dmem_wen_o  = mem_write_i;
assign dmem_addr_o = addr_i;
assign stall_o     = issue_req_w && !dmem_ready_i;
assign resp_valid_o = issue_req_w && dmem_ready_i;

assign load_access_fault_o  = resp_valid_o && dmem_err_i && !mem_write_i;
assign store_access_fault_o = resp_valid_o && dmem_err_i && mem_write_i;
assign fault_addr_o         = addr_i;

always @(*) begin
    case (mem_size_i)
        `RV_MEM_SIZE_B: begin
            case (addr_i[1:0])
                2'b00: begin
                    dmem_wmask_r = 4'b0001;
                end

                2'b01: begin
                    dmem_wmask_r = 4'b0010;
                end

                2'b10: begin
                    dmem_wmask_r = 4'b0100;
                end

                default: begin
                    dmem_wmask_r = 4'b1000;
                end
            endcase
        end

        `RV_MEM_SIZE_H: begin
            if (addr_i[1] == 1'b0) begin
                dmem_wmask_r = 4'b0011;
            end else begin
                dmem_wmask_r = 4'b1100;
            end
        end

        `RV_MEM_SIZE_WORD: begin
            dmem_wmask_r = 4'b1111;
        end

        default: begin
            dmem_wmask_r = 4'b0000;
        end
    endcase
end

always @(*) begin
    case (mem_size_i)
        `RV_MEM_SIZE_B: begin
            case (addr_i[1:0])
                2'b00: begin
                    dmem_wdata_r = {24'b0, store_data_i[7:0]};
                end

                2'b01: begin
                    dmem_wdata_r = {16'b0, store_data_i[7:0], 8'b0};
                end

                2'b10: begin
                    dmem_wdata_r = {8'b0, store_data_i[7:0], 16'b0};
                end

                default: begin
                    dmem_wdata_r = {store_data_i[7:0], 24'b0};
                end
            endcase
        end

        `RV_MEM_SIZE_H: begin
            if (addr_i[1] == 1'b0) begin
                dmem_wdata_r = {16'b0, store_data_i[15:0]};
            end else begin
                dmem_wdata_r = {store_data_i[15:0], 16'b0};
            end
        end

        `RV_MEM_SIZE_WORD: begin
            dmem_wdata_r = store_data_i;
        end

        default: begin
            dmem_wdata_r = {XLEN{1'b0}};
        end
    endcase
end

always @(*) begin
    case (addr_i[1:0])
        2'b00: begin
            load_byte_r = dmem_rdata_i[7:0];
        end

        2'b01: begin
            load_byte_r = dmem_rdata_i[15:8];
        end

        2'b10: begin
            load_byte_r = dmem_rdata_i[23:16];
        end

        default: begin
            load_byte_r = dmem_rdata_i[31:24];
        end
    endcase
end

always @(*) begin
    if (addr_i[1] == 1'b0) begin
        load_half_r = dmem_rdata_i[15:0];
    end else begin
        load_half_r = dmem_rdata_i[31:16];
    end
end

always @(*) begin
    case (mem_size_i)
        `RV_MEM_SIZE_B: begin
            if (load_unsigned_i) begin
                load_data_r = {24'b0, load_byte_r};
            end else begin
                load_data_r = {{24{load_byte_r[7]}}, load_byte_r};
            end
        end

        `RV_MEM_SIZE_H: begin
            if (load_unsigned_i) begin
                load_data_r = {16'b0, load_half_r};
            end else begin
                load_data_r = {{16{load_half_r[15]}}, load_half_r};
            end
        end

        `RV_MEM_SIZE_WORD: begin
            load_data_r = dmem_rdata_i;
        end

        default: begin
            load_data_r = {XLEN{1'b0}};
        end
    endcase
end

assign dmem_wmask_o = dmem_wmask_r;
assign dmem_wdata_o = dmem_wdata_r;
assign load_data_o  = load_data_r;

endmodule
