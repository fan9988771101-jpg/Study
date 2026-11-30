`default_nettype none
// -----------------------------------------------------------------------------
// regs.v
// Small control/status register bank for the SPI slave.
// -----------------------------------------------------------------------------
module regs (
    input  wire        clk,
    input  wire        rst,
    input  wire [7:0]  addr,
    input  wire        we,
    input  wire [31:0] wdata,
    output reg  [31:0] rdata,
    input  wire [31:0] phase_inc,
    input  wire [15:0] amp_mv,
    input  wire [7:0]  status_byte,
    input  wire [31:0] lock_err,
    input  wire [31:0] period_clocks_dbg,
    input  wire [15:0] cycles_dbg,
    output reg  [1:0]  mode,
    output reg  [15:0] target_pp_mv,
    output reg  [31:0] phase_trim,
    output reg  [12:0] gain_trim,
    output reg  [7:0]  phase_delay,
    output reg         bypass_en,
    output reg  [12:0] amp_trim,
    output reg  [31:0] scratch
);

    localparam [31:0] ID_LISS = 32'h4C495353;  // "LISS"
    localparam [31:0] VERSION = 32'h0001_0000;

    always @(posedge clk) begin
        if (rst) begin
            mode          <= 2'd0;
            target_pp_mv  <= 16'd0;
            phase_trim    <= 32'd0;
            gain_trim     <= 13'd4096;
            phase_delay   <= 8'd20;
            bypass_en     <= 1'b0;
            amp_trim      <= 13'd4096;
            scratch       <= 32'd0;
        end else if (we) begin
            case (addr)
                8'h02: mode         <= (wdata[1:0] > 2'd2) ? 2'd2 : wdata[1:0];
                8'h03: target_pp_mv <= (wdata[15:0] > 16'd5000) ? 16'd5000
                                                                 : wdata[15:0];
                8'h07: phase_trim   <= wdata;
                8'h08: gain_trim    <= wdata[12:0];
                8'h09: phase_delay  <= wdata[7:0];
                8'h0B: bypass_en    <= wdata[0];
                8'h0C: amp_trim     <= wdata[12:0];
                8'h0D: scratch      <= wdata;
                default: ;
            endcase
        end
    end

    always @(*) begin
        case (addr)
            8'h00: rdata = ID_LISS;
            8'h01: rdata = {24'd0, status_byte};
            8'h02: rdata = {30'd0, mode};
            8'h03: rdata = {16'd0, target_pp_mv};
            8'h04: rdata = phase_inc;
            8'h05: rdata = 32'd0;
            8'h06: rdata = {16'd0, amp_mv};
            8'h07: rdata = phase_trim;
            8'h08: rdata = {19'd0, gain_trim};
            8'h09: rdata = {24'd0, phase_delay};
            8'h0A: rdata = lock_err;
            8'h0B: rdata = {31'd0, bypass_en};
            8'h0C: rdata = {19'd0, amp_trim};
            8'h0D: rdata = scratch;
            8'h0E: rdata = VERSION;
            8'h0F: rdata = period_clocks_dbg;
            8'h10: rdata = {16'd0, cycles_dbg};
            default: rdata = 32'd0;
        endcase
    end

endmodule
`default_nettype wire
