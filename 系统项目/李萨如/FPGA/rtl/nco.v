`default_nettype none
// -----------------------------------------------------------------------------
// nco.v
//
// 32-bit phase accumulator and 1024-entry, 14-bit sine ROM.  The ROM is
// inferred as M4K memory.  phase_add implements the exact 90 degree offset for
// the circle mode; two_x implements the exact 2f output for the infinity mode.
// -----------------------------------------------------------------------------
module nco (
    input  wire        clk,
    input  wire        rst,
    input  wire [31:0] phase_inc,
    input  wire [31:0] phase_offset,
    input  wire [31:0] phase_trim,
    input  wire [31:0] phase_add,
    input  wire        two_x,
    output wire [13:0] sine_out,
    output wire [31:0] phase_dbg
);

    reg [31:0] phase_acc;

    // phase_dbg is the loop-controlled phase (offset included, trim and mode
    // phase NOT included).  phase_lock servos this value to zero at the input
    // zero crossing.  phase_trim and the 90-degree/2f terms are applied after
    // the loop, so a manual phase trim really moves the output.
    wire [31:0] phase_ctrl  = phase_acc + phase_offset;
    wire [31:0] phase_total = phase_ctrl + phase_trim + phase_add;
    wire [31:0] phase_used  = two_x ? {phase_total[30:0], 1'b0} : phase_total;
    wire [9:0]  rom_addr    = phase_used[31:22];

    always @(posedge clk) begin
        if (rst)
            phase_acc <= 32'd0;
        else
            phase_acc <= phase_acc + phase_inc;
    end

    sine_lut u_sine_lut (
        .clk  (clk),
        .addr (rom_addr),
        .dout (sine_out)
    );

    assign phase_dbg = phase_ctrl;

endmodule
`default_nettype wire
