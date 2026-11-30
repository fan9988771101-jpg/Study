`default_nettype none
// -----------------------------------------------------------------------------
// sine_lut.v
// 1024 x 14-bit unsigned sine table, centred at 8192.
// The initialiser file is in the same Quartus project directory.
// -----------------------------------------------------------------------------
module sine_lut (
    input  wire        clk,
    input  wire [9:0]  addr,
    output reg  [13:0] dout
);

    reg [13:0] rom [0:1023];

    initial begin
        $readmemh("sine_lut.hex", rom);
    end

    always @(posedge clk) begin
        dout <= rom[addr];
    end

endmodule
`default_nettype wire
