`default_nettype none
// -----------------------------------------------------------------------------
// sync_reset.v
// Asynchronous assert, synchronous de-assert reset for the 50 MHz domain.
// -----------------------------------------------------------------------------
module sync_reset (
    input  wire clk,
    input  wire rst_n_in,
    output wire rst
);

    reg [3:0] sync;

    always @(posedge clk or negedge rst_n_in) begin
        if (!rst_n_in)
            sync <= 4'b0000;
        else
            sync <= {sync[2:0], 1'b1};
    end

    assign rst = ~sync[3];

endmodule
`default_nettype wire
