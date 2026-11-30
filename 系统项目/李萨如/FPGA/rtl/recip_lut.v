`default_nettype none
// -----------------------------------------------------------------------------
// recip_lut.v
// 1024-entry reciprocal table: recip[d] ~= 65536 / d, d = 1..1023.
// Used by zero_cross for linear interpolation without a hardware divider.
// -----------------------------------------------------------------------------
module recip_lut (
    input  wire        clk,
    input  wire [9:0]  den,
    output reg  [15:0] recip
);

    reg [15:0] rom [0:1023];

    initial begin
        $readmemh("recip_lut.hex", rom);
    end

    always @(posedge clk) begin
        recip <= rom[den];
    end

endmodule
`default_nettype wire
