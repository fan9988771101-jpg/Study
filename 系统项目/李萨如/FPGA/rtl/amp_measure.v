`default_nettype none
// -----------------------------------------------------------------------------
// amp_measure.v
//
// Peak-to-peak detector over 2^17 ADC words.  At 12.5 MSPS this is 10.5 ms,
// i.e. at least 10 cycles at 1 kHz and more than 1000 cycles at 100 kHz.
// A 4-tap average inside adc_capture has already removed most of the ADC noise.
// -----------------------------------------------------------------------------
module amp_measure #(
    parameter integer ADC_BITS = 8
) (
    input  wire                     clk,
    input  wire                     rst,
    input  wire                     valid,
    input  wire signed [ADC_BITS:0] sample,
    output reg  [ADC_BITS:0]        amp_lsb,
    output reg                      amp_valid
);

    localparam integer CNT_BITS = 17;
    localparam signed [ADC_BITS:0] MAX_POS = (1 << (ADC_BITS-1)) - 1;
    localparam signed [ADC_BITS:0] MAX_NEG = -(1 << (ADC_BITS-1));

    reg [CNT_BITS-1:0]         cnt;
    reg signed [ADC_BITS:0]    min_val;
    reg signed [ADC_BITS:0]    max_val;

    always @(posedge clk) begin
        if (rst) begin
            cnt       <= {CNT_BITS{1'b0}};
            min_val   <= MAX_POS;
            max_val   <= MAX_NEG;
            amp_lsb   <= {(ADC_BITS+1){1'b0}};
            amp_valid <= 1'b0;
        end else begin
            amp_valid <= 1'b0;

            if (valid) begin
                if (sample < min_val)
                    min_val <= sample;
                if (sample > max_val)
                    max_val <= sample;

                cnt <= cnt + {{(CNT_BITS-1){1'b0}}, 1'b1};

                if (cnt == {CNT_BITS{1'b1}}) begin
                    amp_lsb   <= max_val - min_val;
                    amp_valid <= 1'b1;
                    min_val   <= MAX_POS;
                    max_val   <= MAX_NEG;
                end
            end
        end
    end

endmodule
`default_nettype wire
