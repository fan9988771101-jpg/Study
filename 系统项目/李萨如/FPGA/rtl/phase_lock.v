`default_nettype none
// -----------------------------------------------------------------------------
// phase_lock.v
//
// Type-I digital phase-locked loop.  It locks the 32-bit NCO to the positive
// zero crossings of the input signal.  The loop does not change frequency; the
// frequency word comes from freq_measure.  Only the phase offset is integrated.
//
// delay_clk compensates the fixed ADC + digital-filter + detector pipeline.
// It is calibrated once (see docs/测试与校准.md).
// -----------------------------------------------------------------------------
module phase_lock (
    input  wire        clk,
    input  wire        rst,
    input  wire        enable,
    input  wire        slow_loop,     // 1 when fin < ~5 kHz (faster loop gain)
    input  wire        zc_valid,
    input  wire [31:0] zc_phase,
    input  wire [7:0]  zc_frac,
    input  wire [31:0] phase_inc,
    input  wire [7:0]  delay_clk,
    output reg  [31:0] phase_offset,
    output reg         locked
);

    localparam signed [31:0] DEADBAND = 32'sd1048576;   // 2^20
    localparam signed [31:0] CORR_MAX = 32'sd16777216;  // 2^24

    // Fractional part of the crossing: (1-frac) sample intervals, 4 clocks each.
    wire [39:0] corr_frac  = (phase_inc >> 8) * (4 * (256 - zc_frac));
    // Fixed pipeline delay, in 50 MHz clocks.
    wire [39:0] corr_delay = ((phase_inc >> 8) * delay_clk) << 8;
    wire [39:0] phase_at_cross_full = {8'd0, zc_phase} - corr_frac - corr_delay;
    wire signed [31:0] err = phase_at_cross_full[31:0];

    reg [7:0]  lock_cnt;
    reg [4:0]  gain_shift;
    reg signed [31:0] corr;
    reg        first_cross;
    reg [31:0] phase_inc_d;

    // Pipeline the multiplier/subtractor result.  The path from zc_frac through
    // the 24x10 multiplier and 40-bit subtract must not also include the
    // phase_offset adder; separating them closes 50 MHz comfortably.
    reg signed [31:0] err_r;
    reg               zc_valid_d;

    always @(*) begin
        if (locked)
            gain_shift = slow_loop ? 5'd13 : 5'd12;
        else
            gain_shift = 5'd6;

        corr = err_r >>> gain_shift;
        if (corr > CORR_MAX)
            corr = CORR_MAX;
        else if (corr < -CORR_MAX)
            corr = -CORR_MAX;
    end

    always @(posedge clk) begin
        zc_valid_d <= zc_valid;
        err_r      <= err;

        if (rst) begin
            phase_offset <= 32'd0;
            locked       <= 1'b0;
            lock_cnt     <= 8'd0;
            first_cross  <= 1'b1;
            phase_inc_d  <= 32'd0;
            zc_valid_d   <= 1'b0;
            err_r        <= 32'd0;
        end else if (!enable) begin
            locked      <= 1'b0;
            lock_cnt    <= 8'd0;
            first_cross <= 1'b1;
            phase_inc_d <= phase_inc;
            zc_valid_d  <= 1'b0;
            // Hold the last offset: it is usually already close when the
            // signal returns.
        end else begin
            phase_inc_d <= phase_inc;

            // A new frequency word while unlocked: take a fresh phase snapshot
            // on the next zero crossing.  This makes acquisition immediate
            // instead of waiting for a slow integrator.
            if ((phase_inc != phase_inc_d) && !locked)
                first_cross <= 1'b1;

            if (zc_valid_d) begin
                if (first_cross) begin
                    phase_offset <= phase_offset - err_r;
                    first_cross  <= 1'b0;
                    lock_cnt     <= 8'd0;
                    locked       <= 1'b0;
                end else begin
                    if ((err_r > DEADBAND) || (err_r < -DEADBAND))
                        phase_offset <= phase_offset - corr;

                    if ((err_r < 32'sd8388608) && (err_r > -32'sd8388608)) begin
                        if (lock_cnt != 8'hFF)
                            lock_cnt <= lock_cnt + 8'd1;
                        if (lock_cnt >= 8'd32)
                            locked <= 1'b1;
                    end else begin
                        lock_cnt <= 8'd0;
                        locked   <= 1'b0;
                    end
                end
            end
        end
    end

endmodule
`default_nettype wire
