`default_nettype none
// -----------------------------------------------------------------------------
// freq_measure.v
//
// Reciprocal frequency counter.  Over an 83.9 ms window it measures the time
// between the first and last positive zero crossing and the number of periods:
//
//     f          = N * 50 MHz / period_clocks
//     phase_inc  = f * 2^32 / 50 MHz = N * 2^32 / period_clocks
//
// The division is a small sequential 48/32-bit restoring divider (48 clocks,
// about 1 us), so no hardware divider megafunction is needed.
// -----------------------------------------------------------------------------
module freq_measure (
    input  wire        clk,
    input  wire        rst,
    input  wire        zc_valid,
    input  wire [31:0] zc_time,
    output reg  [31:0] phase_inc,
    output reg         freq_valid,
    output reg  [31:0] period_clocks_dbg,
    output reg  [15:0] cycles_dbg
);

    // 2^24 / 50 MHz = 335.5 ms.  At 1 kHz this still contains 335 periods,
    // so the ±1-count quantization is about 0.3%; at 100 kHz it is far below
    // 0.01%.  A longer gate is the simplest way to stop the displayed/output
    // frequency from jumping between adjacent values.
    localparam integer WIN_BITS = 24;

    reg [WIN_BITS-1:0] win_cnt;
    reg [15:0]         cross_count;
    reg [31:0]         first_time;
    reg [31:0]         last_time;

    localparam [1:0] S_IDLE = 2'd0;
    localparam [1:0] S_DIV  = 2'd1;
    localparam [1:0] S_DONE = 2'd2;

    reg [1:0]  state;
    reg [47:0] div_num;
    reg [31:0] div_den;
    reg [32:0] rem;
    reg [47:0] quot;
    reg [5:0]  bit_idx;

    wire [15:0] n_cycles = (cross_count == 16'd0) ? 16'd0 : (cross_count - 16'd1);
    wire [31:0] period   = last_time - first_time;
    wire        win_end  = (win_cnt == {WIN_BITS{1'b1}});

    always @(posedge clk) begin
        if (rst) begin
            win_cnt           <= {WIN_BITS{1'b0}};
            cross_count       <= 16'd0;
            first_time        <= 32'd0;
            last_time         <= 32'd0;
            phase_inc         <= 32'd0;
            freq_valid        <= 1'b0;
            period_clocks_dbg <= 32'd0;
            cycles_dbg        <= 16'd0;
            state             <= S_IDLE;
            div_num           <= 48'd0;
            div_den           <= 32'd0;
            rem               <= 33'd0;
            quot              <= 48'd0;
            bit_idx           <= 6'd0;
        end else begin
            win_cnt <= win_cnt + {{(WIN_BITS-1){1'b0}}, 1'b1};

            // Record zero crossings during the window.
            if (zc_valid) begin
                if (cross_count == 16'd0)
                    first_time <= zc_time;
                last_time   <= zc_time;
                cross_count <= cross_count + 16'd1;
            end

            case (state)
                S_IDLE: begin
                    if (win_end) begin
                        cross_count <= 16'd0;
                        period_clocks_dbg <= period;
                        cycles_dbg        <= n_cycles;

                        if ((n_cycles >= 16'd8) && (period != 32'd0)) begin
                            // Numerator = N << 32, denominator = period in clocks.
                            div_num <= {n_cycles, 32'd0};
                            div_den <= period;
                            rem     <= 33'd0;
                            quot    <= 48'd0;
                            bit_idx <= 6'd47;
                            state   <= S_DIV;
                        end
                    end
                end

                S_DIV: begin
                    if ({rem[31:0], div_num[47]} >= {1'b0, div_den}) begin
                        rem  <= {rem[31:0], div_num[47]} - {1'b0, div_den};
                        quot[bit_idx] <= 1'b1;
                    end else begin
                        rem  <= {rem[31:0], div_num[47]};
                        quot[bit_idx] <= 1'b0;
                    end

                    div_num <= {div_num[46:0], 1'b0};

                    if (bit_idx == 6'd0)
                        state <= S_DONE;
                    else
                        bit_idx <= bit_idx - 6'd1;
                end

                S_DONE: begin
                    if (quot[47:32] == 16'd0) begin
                        phase_inc  <= quot[31:0];
                        freq_valid <= 1'b1;
                    end else begin
                        // Above the NCO range; clamp.  Should not happen for
                        // 1 kHz..100 kHz with a 50 MHz time base.
                        phase_inc  <= 32'hFFFF_FFFF;
                        freq_valid <= 1'b1;
                    end
                    state <= S_IDLE;
                end

                default: state <= S_IDLE;
            endcase
        end
    end

endmodule
`default_nettype wire
