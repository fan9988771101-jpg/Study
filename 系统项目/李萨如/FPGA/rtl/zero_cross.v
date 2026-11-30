`default_nettype none
// -----------------------------------------------------------------------------
// zero_cross.v
//
// Positive-going zero-crossing detector with sub-sample interpolation.
//
// The ADC stream is 12.5 MSPS (one word every four 50 MHz clocks).  A crossing
// between two samples is located with a reciprocal table:
//
//     frac = (-prev) * 256 / (sample - prev)          (Q8, 0..255)
//     t    = prev_time + frac * 4 / 256               (50 MHz clocks)
//
// The NCO phase at the current sample is captured as well.  phase_lock uses
// that value and subtracts the fractional and pipeline delays itself.
// -----------------------------------------------------------------------------
module zero_cross #(
    parameter integer ADC_BITS = 8
) (
    input  wire                     clk,
    input  wire                     rst,
    input  wire                     valid,       // 12.5 MSPS sample strobe
    input  wire signed [ADC_BITS:0] sample,      // DC-corrected ADC value
    input  wire [31:0]              sample_time, // 50 MHz clock count
    input  wire [31:0]              phase_acc,   // NCO phase at this sample
    input  wire [ADC_BITS:0]        arm_level,   // measured pp in ADC LSBs
    output reg                      zc_valid,    // one clk pulse, result ready
    output reg  [31:0]              zc_phase,
    output reg  [31:0]              zc_time,
    output reg  [7:0]               zc_frac
);

    reg signed [ADC_BITS:0] prev;
    reg [31:0]              prev_time;
    reg                     armed;

    // Schmitt arming threshold: the signal must first go below roughly a
    // quarter of its negative peak.  With the 10-bit ADC average overflow fixed
    // the old 25% threshold is safe again and still arms on small signals.
    wire signed [ADC_BITS:0] arm_thresh =
        ((arm_level >> 2) < ((ADC_BITS == 8) ? 9'd4 : 11'd16))
            ? ((ADC_BITS == 8) ? 9'sd4 : 11'sd16)
            : $signed({1'b0, (arm_level >> 2)});

    reg [ADC_BITS:0]        num_lat;
    reg [10:0]              den_lat;
    reg [31:0]              base_time_lat;
    reg [31:0]              base_phase_lat;
    reg                     flag_d1;
    reg                     flag_d2;

    wire [15:0] recip;
    wire [ADC_BITS+17:0] prod = num_lat * recip;
    wire [ADC_BITS+9:0]  frac_full = prod >> 8;

    recip_lut u_recip_lut (
        .clk   (clk),
        .den   (den_lat[9:0]),
        .recip (recip)
    );

    wire signed [ADC_BITS:0] diff  = sample - prev;
    wire                     cross = (prev < 0) && (sample >= 0);

    always @(posedge clk) begin
        if (rst) begin
            prev           <= {ADC_BITS{1'b0}};
            prev_time      <= 32'd0;
            armed          <= 1'b0;
            num_lat        <= {(ADC_BITS+1){1'b0}};
            den_lat        <= {(ADC_BITS+1){1'b0}};
            base_time_lat  <= 32'd0;
            base_phase_lat <= 32'd0;
            flag_d1        <= 1'b0;
            flag_d2        <= 1'b0;
            zc_valid       <= 1'b0;
            zc_phase       <= 32'd0;
            zc_time        <= 32'd0;
            zc_frac        <= 8'd0;
        end else begin
            zc_valid <= 1'b0;
            flag_d2  <= flag_d1;
            flag_d1  <= 1'b0;      // one-clock pulse, not held between ADC strobes

            if (valid) begin
                prev      <= sample;
                prev_time <= sample_time;

                // Arm only after the signal has been clearly negative; then
                // accept exactly one positive zero crossing.
                if (sample < -arm_thresh)
                    armed <= 1'b1;

                if (armed && cross && (diff > 0)) begin
                    num_lat        <= -prev;
                    den_lat        <= diff;
                    base_time_lat  <= prev_time;
                    base_phase_lat <= phase_acc;
                    flag_d1        <= 1'b1;
                    armed          <= 1'b0;
                end
            end

            if (flag_d2) begin
                zc_frac  <= (frac_full > 9'd255) ? 8'd255 : frac_full[7:0];
                zc_time  <= base_time_lat + ((frac_full * 4) >> 8);
                zc_phase <= base_phase_lat;
                zc_valid <= 1'b1;
            end
        end
    end

endmodule
`default_nettype wire
