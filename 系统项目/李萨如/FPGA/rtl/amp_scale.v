`default_nettype none
// -----------------------------------------------------------------------------
// amp_scale.v
//
// Converts a wanted peak-to-peak output voltage (mV) into a 14-bit sine
// amplitude coefficient.  The analogue output stage is trimmed so that
// coefficient 8191 gives about 4.2 Vpp; therefore 4.0 Vpp needs about 7800.
//
// Two pipeline stages keep the 50 MHz timing closure comfortable:
//   stage 1: amp_mv * amp_trim
//   stage 2: target * 8191/4200 * gain_trim
//
// gain_base = target * 8191 / 4200
//           ~= target * (2 - 13/256) = 1.9492 * target
// -----------------------------------------------------------------------------
module amp_scale (
    input  wire        clk,
    input  wire        rst,
    input  wire [15:0] amp_mv,          // measured input pp, mV
    input  wire [15:0] target_pp_mv,    // 0 = track input, else 1000..4000
    input  wire [12:0] amp_trim,        // 4096 = 1.000
    input  wire [12:0] gain_trim,       // 4096 = 1.000
    output reg  [13:0] amp_gain,        // 0..8191
    output reg  [15:0] amp_mv_cal
);

    // Stage 1: input amplitude calibration.
    wire [28:0] amp_cal_full = amp_mv * amp_trim;
    wire [15:0] amp_cal_next = (amp_cal_full[28:12] > 16'hFFFF)
                               ? 16'hFFFF : amp_cal_full[28:12];

    reg  [15:0] amp_cal_r;

    // Stage 2: target selection.
    // The external output stage measured on this setup is:
    //   231 mVpp DAC input -> 3.25 Vpp output, i.e. gain ~14.07.
    // To get 4.00 Vpp out we need about 284 mVpp at the DAC, so use 70/256
    // instead of 57/256:
    //   4000 mV * 70/256 = 1094 mV virtual target
    //   1094 * 1.9492 = 2132 codes -> 1.096 * 2132/8191 = 0.285 Vpp at DAC.
    wire [15:0] target    = (target_pp_mv == 16'd0) ? amp_cal_r : target_pp_mv;
    wire [21:0] target_dac_full = target * 16'd70;
    wire [15:0] target_dac = target_dac_full[21:8];

    // Register the scaled target before the gain approximation; this keeps the
    // extra multiply out of the 50 MHz critical path.
    reg  [15:0] target_dac_r;
    wire [16:0] gain_base = (target_dac_r << 1) - ((target_dac_r * 13) >> 8);

    reg  [16:0] gain_base_r;

    // Stage 3: output gain calibration.
    wire [29:0] gain_full = gain_base_r * gain_trim;
    wire [17:0] gain_cal  = gain_full >> 12;

    always @(posedge clk) begin
        if (rst) begin
            amp_cal_r  <= 16'd0;
            amp_mv_cal <= 16'd0;
            target_dac_r <= 16'd0;
            gain_base_r<= 17'd0;
            amp_gain   <= 14'd0;
        end else begin
            amp_cal_r  <= amp_cal_next;
            amp_mv_cal <= amp_cal_r;
            target_dac_r <= target_dac;
            gain_base_r<= gain_base;
            if (gain_cal > 18'd8191)
                amp_gain <= 14'd8191;
            else
                amp_gain <= gain_cal[13:0];
        end
    end

endmodule
`default_nettype wire
