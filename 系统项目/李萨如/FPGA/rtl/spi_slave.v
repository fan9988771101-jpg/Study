`default_nettype none
// -----------------------------------------------------------------------------
// spi_slave.v
//
// 18-byte pipelined SPI frame, mode 0 (CPOL=0, CPHA=0), MSB first.
//
// Request (STM32 -> FPGA), first 9 bytes:
//   0  A5
//   1  SEQ
//   2  CMD      01 = write, 02 = read
//   3  ADDR
//   4  DATA31:24
//   5  DATA23:16
//   6  DATA15:8
//   7  DATA7:0
//   8  CRC8 over bytes 0..7, poly 0x07
//
// Response (FPGA -> STM32), bytes 9..17:
//   0  5A
//   1  SEQ
//   2  STATUS
//   3  ADDR
//   4..7 DATA
//   8  CRC8 over response bytes 0..7
//
// The STM32 sends 18 bytes in one CS-low transaction: 9 request bytes followed
// by 9 dummy bytes.  The FPGA drives MISO only during bytes 9..17.
// -----------------------------------------------------------------------------
module spi_slave (
    input  wire        clk,
    input  wire        rst,
    input  wire        spi_cs_n,
    input  wire        spi_sck,
    input  wire        spi_mosi,
    output wire        spi_miso,
    output reg  [7:0]  reg_addr,
    output reg  [31:0] reg_wdata,
    output reg         reg_we,
    input  wire [31:0] reg_rdata,
    input  wire [7:0]  status_byte,
    output reg         req_valid,
    output reg  [7:0]  req_seq_dbg
);

    // ------------------------------------------------------------------ CRC8
    function [7:0] crc8_byte;
        input [7:0] c;
        input [7:0] d;
        integer i;
        begin
            crc8_byte = c ^ d;
            for (i = 0; i < 8; i = i + 1)
                crc8_byte = crc8_byte[7] ? ((crc8_byte << 1) ^ 8'h07)
                                         : (crc8_byte << 1);
        end
    endfunction

    // --------------------------------------------------------- input sync
    reg cs_m, cs_s, cs_d;
    reg sck_m, sck_s, sck_d;
    reg mosi_m, mosi_s;

    always @(posedge clk) begin
        cs_m   <= spi_cs_n;
        cs_s   <= cs_m;
        cs_d   <= cs_s;
        sck_m  <= spi_sck;
        sck_s  <= sck_m;
        sck_d  <= sck_s;
        mosi_m <= spi_mosi;
        mosi_s <= mosi_m;
    end

    wire sck_rise = sck_s & ~sck_d;
    wire sck_fall = ~sck_s & sck_d;
    wire cs_low   = ~cs_s;

    // ------------------------------------------------------------- state
    reg [4:0] byte_idx;
    reg [2:0] bit_cnt;
    reg [7:0] rx_shift;
    reg [7:0] tx_shift;
    reg [3:0] resp_idx;

    reg [7:0] req_buf [0:8];
    reg [7:0] resp_seq;
    reg [7:0] resp_status;
    reg [7:0] resp_addr;
    reg [31:0] resp_data;
    reg       resp_crc_err;
    reg [7:0] req_crc_acc;
    reg [7:0] resp_crc_acc;

    wire [7:0] cur_byte = {rx_shift[6:0], mosi_s};

    function [7:0] resp_byte;
        input [3:0] idx;
        begin
            case (idx)
                4'd0: resp_byte = 8'h5A;
                4'd1: resp_byte = resp_seq;
                4'd2: resp_byte = resp_status;
                4'd3: resp_byte = resp_addr;
                4'd4: resp_byte = resp_data[31:24];
                4'd5: resp_byte = resp_data[23:16];
                4'd6: resp_byte = resp_data[15:8];
                4'd7: resp_byte = resp_data[7:0];
                4'd8: resp_byte = resp_crc_acc;
                default: resp_byte = 8'h00;
            endcase
        end
    endfunction

    wire [7:0] resp_byte_v = resp_byte(resp_idx);

    assign spi_miso = (cs_low && (byte_idx >= 5'd9)) ? tx_shift[7] : 1'b0;

    // ------------------------------------------------------------- receive
    always @(posedge clk) begin
        if (rst) begin
            byte_idx     <= 5'd0;
            bit_cnt      <= 3'd0;
            rx_shift     <= 8'd0;
            tx_shift     <= 8'd0;
            resp_idx     <= 4'd0;
            reg_addr     <= 8'd0;
            reg_wdata    <= 32'd0;
            reg_we       <= 1'b0;
            req_valid    <= 1'b0;
            req_seq_dbg  <= 8'd0;
            resp_seq     <= 8'd0;
            resp_status  <= 8'h00;
            resp_addr    <= 8'd0;
            resp_data    <= 32'd0;
            resp_crc_err <= 1'b0;
            req_crc_acc  <= 8'd0;
            resp_crc_acc <= 8'd0;
        end else begin
            reg_we    <= 1'b0;
            req_valid <= 1'b0;

            if (!cs_low) begin
                byte_idx <= 5'd0;
                bit_cnt  <= 3'd0;
                rx_shift <= 8'd0;
                tx_shift <= 8'd0;
                resp_idx <= 4'd0;
                req_crc_acc  <= 8'd0;
                resp_crc_acc <= 8'd0;
            end else begin
                if (sck_rise) begin
                    rx_shift <= cur_byte;
                    if (bit_cnt == 3'd7) begin
                        bit_cnt <= 3'd0;

                        if (byte_idx < 5'd9) begin
                            req_buf[byte_idx] <= cur_byte;

                            if (byte_idx < 5'd8)
                                req_crc_acc <= crc8_byte(req_crc_acc, cur_byte);

                            if (byte_idx == 5'd3)
                                reg_addr <= cur_byte;

                            if (byte_idx == 5'd8) begin
                                // Complete request: validate and preload the
                                // response registers.  MISO is still 0 for
                                // this byte; response starts at byte 9.
                                resp_seq    <= req_buf[1];
                                resp_addr   <= req_buf[3];
                                resp_status <= status_byte |
                                               ((req_crc_acc != cur_byte) ? 8'h80 : 8'h00) |
                                               ((req_buf[0] != 8'hA5) ? 8'h40 : 8'h00);
                                resp_crc_err<= (req_crc_acc != cur_byte);
                                resp_crc_acc<= 8'd0;

                                if ((req_crc_acc == cur_byte) &&
                                    (req_buf[0] == 8'hA5) &&
                                    (req_buf[2] == 8'h01)) begin
                                    // Write command.
                                    reg_wdata <= {req_buf[4], req_buf[5],
                                                  req_buf[6], req_buf[7]};
                                    reg_we    <= 1'b1;
                                    resp_data <= {req_buf[4], req_buf[5],
                                                  req_buf[6], req_buf[7]};
                                end else if ((req_crc_acc == cur_byte) &&
                                             (req_buf[0] == 8'hA5) &&
                                             (req_buf[2] == 8'h02)) begin
                                    // Read command: reg_rdata is combinational
                                    // from reg_addr, which was latched at byte 3.
                                    resp_data <= reg_rdata;
                                end else begin
                                    resp_data <= 32'd0;
                                end

                                req_valid   <= 1'b1;
                                req_seq_dbg <= req_buf[1];
                            end
                        end

                        byte_idx <= byte_idx + 5'd1;
                    end else begin
                        bit_cnt <= bit_cnt + 3'd1;
                    end
                end

                // Shift MISO on falling edges.  Response byte 0 is loaded on
                // the first falling edge of byte 9, after byte_idx became 9.
                if (sck_fall && (byte_idx >= 5'd9)) begin
                    if (bit_cnt == 3'd0) begin
                        tx_shift <= resp_byte_v;
                        if (resp_idx < 4'd8)
                            resp_crc_acc <= crc8_byte(resp_crc_acc, resp_byte_v);
                        resp_idx <= resp_idx + 4'd1;
                    end else begin
                        tx_shift <= {tx_shift[6:0], 1'b0};
                    end
                end
            end
        end
    end

endmodule
`default_nettype wire
