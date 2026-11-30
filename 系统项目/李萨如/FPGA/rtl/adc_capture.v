`default_nettype none
// -----------------------------------------------------------------------------
// adc_capture.v
//
// AD9481 is clocked at 25 MHz (DIV2 from the 50 MHz system clock).  Only the
// A-port is used, therefore the effective sample rate is 12.5 MSPS.  The A-port
// data is stable for 80 ns, so it is safely oversampled by the 50 MHz clock.
//
//   1. three-stage input pipeline and "stable value" selector removes the
//      sample that happens to sit on a data transition;
//   2. every fourth 50 MHz clock a new ADC word is accepted;
//   3. four consecutive ADC words are averaged to reduce ADC noise and to
//      suppress any residual edge glitch.
//
// For the board-native ADS822 (10-bit, no DCO) the same module works with
// ADC_BITS=10.  The ADS822 is clocked at 25 MHz as well and is read directly.
// -----------------------------------------------------------------------------
module adc_capture #(
    parameter integer ADC_BITS = 8
) (
    input  wire                     clk,       // 50 MHz
    input  wire                     rst,
    input  wire [ADC_BITS-1:0]      adc_data,  // raw CMOS ADC data
    output reg  [ADC_BITS-1:0]      adc_filt,  // averaged, still unsigned
    output reg                      adc_valid  // one clk pulse per 12.5 MSPS word
);

    reg [ADC_BITS-1:0] d0, d1, d2;
    reg [1:0]          dec_cnt;
    reg [ADC_BITS-1:0] s0, s1, s2, s3;
    wire [ADC_BITS-1:0] stable;

    // Four 10-bit samples need 12 bits before the >>2 average.  Without the
    // explicit widening, Verilog evaluates the sum with only ADC_BITS bits and
    // wraps modulo 1024; that clipped the native ADS822 waveform and created
    // false zero crossings (the old 2x/24x frequency readings).
    wire [ADC_BITS+1:0] sum4 = {2'b00, s0} + {2'b00, s1} +
                               {2'b00, s2} + {2'b00, s3};

    // If the newest two samples disagree, the ADC data changed during this
    // 20 ns slot.  Use the older sample, which is guaranteed to be valid.
    assign stable = (d0 == d1) ? d0 : ((d1 == d2) ? d1 : d2);

    always @(posedge clk) begin
        if (rst) begin
            d0       <= {ADC_BITS{1'b0}};
            d1       <= {ADC_BITS{1'b0}};
            d2       <= {ADC_BITS{1'b0}};
            dec_cnt  <= 2'd0;
            s0       <= {ADC_BITS{1'b0}};
            s1       <= {ADC_BITS{1'b0}};
            s2       <= {ADC_BITS{1'b0}};
            s3       <= {ADC_BITS{1'b0}};
            adc_filt <= {ADC_BITS{1'b0}};
            adc_valid<= 1'b0;
        end else begin
            d0      <= adc_data;
            d1      <= d0;
            d2      <= d1;
            dec_cnt <= dec_cnt + 2'd1;
            adc_valid <= 1'b0;

            if (dec_cnt == 2'd0) begin
                // Shift in one new 12.5 MSPS sample and average the last four.
                s0 <= stable;
                s1 <= s0;
                s2 <= s1;
                s3 <= s2;
                adc_filt  <= sum4[ADC_BITS+1:2];
                adc_valid <= 1'b1;
            end
        end
    end

endmodule
`default_nettype wire
