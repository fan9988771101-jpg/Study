`default_nettype none
// -----------------------------------------------------------------------------
// top_lissajous.v
//
// F-topic (requirements 1..4) signal generator:
//   mode 0 : diagonal / bypass
//   mode 1 : circle, output = input shifted by exactly +90 degrees
//   mode 2 : infinity, output = 2f with equal amplitude
//
// The STM32 only sends mode/amplitude/calibration words over SPI and draws the
// user interface.  All real-time signal processing is in this FPGA.
//
// Default build target: AD9481 (8-bit, A-port only) + AD9764 (14-bit).
// Board-native build:  ADS822 (10-bit) + DAC900 (10-bit), see the QSF files.
// -----------------------------------------------------------------------------
module top_lissajous #(
    parameter integer ADC_BITS = 8,
    parameter integer DAC_BITS = 14,
    parameter integer USE_DCO  = 0
) (
    input  wire                  clk50,
    input  wire                  rst_n,
    input  wire [ADC_BITS-1:0]   adc_data,
    input  wire                  adc_dco,
    output wire                  adc_clk,
    output wire                  dac_clk,
    output wire [DAC_BITS-1:0]   dac_data,
    output wire                  bypass,
    output wire                  drdy,
    output wire [2:0]            led,
    input  wire                  spi_cs_n,
    input  wire                  spi_sck,
    input  wire                  spi_mosi,
    output wire                  spi_miso
);

    // adc_dco is not used in the current 25 MSPS A-port capture scheme.  Keep
    // the port so the same top can be used with a DCO-based capture later.

    // ------------------------------------------------------------- reset/clk
    // Do not depend on an external reset pin.  Some board revisions/headers
    // hold the old rst_n pin (65) low, which would keep the whole FPGA design
    // in reset: SPI MISO then stays 0 and STM32 reports a CRC error forever.
    reg [15:0] por_cnt;
    reg        por_n;
    always @(posedge clk50) begin
        if (por_cnt != 16'hFFFF) begin
            por_cnt <= por_cnt + 16'd1;
            por_n   <= 1'b0;
        end else begin
            por_n <= 1'b1;
        end
    end

    wire rst;
    sync_reset u_sync_reset (
        .clk      (clk50),
        .rst_n_in (por_n),
        .rst      (rst)
    );

    reg adc_clk_r;
    always @(posedge clk50) begin
        if (rst)
            adc_clk_r <= 1'b0;
        else
            adc_clk_r <= ~adc_clk_r;      // 25 MHz
    end
    assign adc_clk = adc_clk_r;

    // Data changes on the rising edge of clk50; the DAC latches on the rising
    // edge of the inverted clock, i.e. 10 ns later.
    assign dac_clk = ~clk50;

    // --------------------------------------------------------------- ADC path
    wire [ADC_BITS-1:0] adc_filt;
    wire                adc_valid;

    adc_capture #(
        .ADC_BITS (ADC_BITS)
    ) u_adc_capture (
        .clk       (clk50),
        .rst       (rst),
        .adc_data  (adc_data),
        .adc_filt  (adc_filt),
        .adc_valid (adc_valid)
    );

    // DC offset calibration: average 65536 samples once after configuration.
    reg [31:0]          dc_sum;
    reg [16:0]          dc_cnt;
    reg [ADC_BITS-1:0]  dc_offset;
    reg                 dc_done;
    wire [31:0]         dc_avg = (dc_sum + adc_filt) >> 16;

    always @(posedge clk50) begin
        if (rst) begin
            dc_sum    <= 32'd0;
            dc_cnt    <= 17'd0;
            dc_offset <= {ADC_BITS{1'b0}};
            dc_done   <= 1'b0;
        end else if (!dc_done && adc_valid) begin
            dc_sum <= dc_sum + adc_filt;
            dc_cnt <= dc_cnt + 17'd1;
            if (dc_cnt == 17'h0FFFF) begin
                dc_offset <= dc_avg[ADC_BITS-1:0];
                dc_done   <= 1'b1;
            end
        end
    end

    wire signed [ADC_BITS:0] adc_s = dc_done
        ? ($signed({1'b0, adc_filt}) - $signed({1'b0, dc_offset}))
        : {(ADC_BITS+1){1'b0}};

    // Time base in 50 MHz clocks.  One ADC word every four clocks.
    reg [31:0] sample_time;
    always @(posedge clk50) begin
        if (rst)
            sample_time <= 32'd0;
        else if (adc_valid)
            sample_time <= sample_time + 32'd4;
    end

    // -------------------------------------------------------- measure f/phase
    wire [31:0] nco_phase;      // NCO controlled phase (offset/trim included)
    wire [ADC_BITS:0] amp_lsb;  // measured pp, ADC LSBs (used for arming)
    reg  amp_ok;                // at least one amplitude measurement completed
    wire        zc_valid;
    wire [31:0] zc_phase;
    wire [31:0] zc_time;
    wire [7:0]  zc_frac;

    zero_cross #(
        .ADC_BITS (ADC_BITS)
    ) u_zero_cross (
        .clk         (clk50),
        .rst         (rst),
        .valid       (adc_valid),
        .sample      (adc_s),
        .sample_time (sample_time),
        .phase_acc   (nco_phase),
        .arm_level   (amp_lsb),
        .zc_valid    (zc_valid),
        .zc_phase    (zc_phase),
        .zc_time     (zc_time),
        .zc_frac     (zc_frac)
    );

    wire [31:0] phase_inc;
    wire        freq_valid;
    wire [31:0] period_clocks_dbg;
    wire [15:0] cycles_dbg;

    freq_measure u_freq_measure (
        .clk               (clk50),
        .rst               (rst),
        .zc_valid          (zc_valid && amp_ok),
        .zc_time           (zc_time),
        .phase_inc         (phase_inc),
        .freq_valid        (freq_valid),
        .period_clocks_dbg (period_clocks_dbg),
        .cycles_dbg        (cycles_dbg)
    );

    // --------------------------------------------------------------- amplitude
    wire              amp_valid;

    amp_measure #(
        .ADC_BITS (ADC_BITS)
    ) u_amp_measure (
        .clk       (clk50),
        .rst       (rst),
        .valid     (adc_valid),
        .sample    (adc_s),
        .amp_lsb   (amp_lsb),
        .amp_valid (amp_valid)
    );

    // 8-bit  AD9481 + 4:1 input attenuator : 15.625 mV/LSB -> *125 >> 3
    // 10-bit ADS822 + 2:1 input attenuator :  3.906 mV/LSB -> *125 >> 5
    wire [31:0] amp_mv_full = amp_lsb * 32'd125;
    wire [15:0] amp_mv = (ADC_BITS == 8) ? amp_mv_full[18:3]
                                         : amp_mv_full[20:5];

    // --------------------------------------------------------------- registers
    wire [7:0]  reg_addr;
    wire [31:0] reg_wdata;
    wire        reg_we;
    wire [31:0] reg_rdata;
    wire        req_valid;
    wire [7:0]  req_seq;

    wire [1:0]  mode;
    wire [15:0] target_pp_mv;
    wire [31:0] phase_trim;
    wire [12:0] gain_trim;
    wire [7:0]  phase_delay;
    wire        bypass_en;
    wire [12:0] amp_trim;
    wire [31:0] scratch;

    wire [13:0] amp_gain;
    wire [15:0] amp_mv_cal;

    amp_scale u_amp_scale (
        .clk          (clk50),
        .rst          (rst),
        .amp_mv       (amp_mv),
        .target_pp_mv (target_pp_mv),
        .amp_trim     (amp_trim),
        .gain_trim    (gain_trim),
        .amp_gain     (amp_gain),
        .amp_mv_cal   (amp_mv_cal)
    );

    wire signal_valid = (amp_mv_cal > 16'd200) && dc_done;
    wire bypass_active = (mode == 2'd0) && bypass_en;

    // Sticky "a measurement has been made" flag for the status byte.
    always @(posedge clk50) begin
        if (rst)
            amp_ok <= 1'b0;
        else if (amp_valid)
            amp_ok <= 1'b1;
    end

    wire [7:0] status_byte = {
        2'b00,              // bits 7:6 are set by spi_slave on frame errors
        amp_ok,
        bypass_active,
        dc_done,
        freq_valid,
        signal_valid,
        locked
    };

    // ------------------------------------------------------------ phase lock
    wire [31:0] phase_offset;
    wire        locked;
    wire        slow_loop = (phase_inc < 32'd500000);  // < ~5.8 kHz

    phase_lock u_phase_lock (
        .clk          (clk50),
        .rst          (rst),
        .enable       (dc_done && signal_valid && freq_valid),
        .slow_loop    (slow_loop),
        .zc_valid     (zc_valid),
        .zc_phase     (zc_phase),
        .zc_frac      (zc_frac),
        .phase_inc    (phase_inc),
        .delay_clk    (phase_delay),
        .phase_offset (phase_offset),
        .locked       (locked)
    );

    // ------------------------------------------------------------------- NCO
    wire [13:0] sine_out;
    wire        two_x = (mode == 2'd2);
    wire [31:0] phase_add = (mode == 2'd1) ? 32'h4000_0000 : 32'd0;

    nco u_nco (
        .clk          (clk50),
        .rst          (rst),
        .phase_inc    (phase_inc),
        .phase_offset (phase_offset),
        .phase_trim   (phase_trim),
        .phase_add    (phase_add),
        .two_x        (two_x),
        .sine_out     (sine_out),
        .phase_dbg    (nco_phase)
    );

    // ------------------------------------------------------------- DAC scaling
    wire signed [14:0] sine_s   = $signed({1'b0, sine_out}) - 15'sd8192;
    wire signed [28:0] sine_gain= sine_s * $signed({1'b0, amp_gain});
    wire signed [15:0] sine_scaled = sine_gain[28:13];
    wire signed [15:0] dac_sum_s = 16'sd8192 + sine_scaled;
    wire [13:0]        dac_code  = (dac_sum_s < 16'sd0)      ? 14'd0 :
                                   (dac_sum_s > 16'sd16383) ? 14'd16383 :
                                                              dac_sum_s[13:0];

    wire dac_mute = bypass_active || !dc_done || !freq_valid || !signal_valid;
    wire [13:0] dac_code_muted = dac_mute ? 14'd8192 : dac_code;

    generate
        if (DAC_BITS == 14) begin : g_dac14
            assign dac_data = dac_code_muted;
        end else begin : g_dac10
            assign dac_data = dac_code_muted[13:4];
        end
    endgenerate

    assign bypass = bypass_active;

    // --------------------------------------------------------------- SPI/regs
    spi_slave u_spi_slave (
        .clk         (clk50),
        .rst         (rst),
        .spi_cs_n    (spi_cs_n),
        .spi_sck     (spi_sck),
        .spi_mosi    (spi_mosi),
        .spi_miso    (spi_miso),
        .reg_addr    (reg_addr),
        .reg_wdata   (reg_wdata),
        .reg_we      (reg_we),
        .reg_rdata   (reg_rdata),
        .status_byte (status_byte),
        .req_valid   (req_valid),
        .req_seq_dbg (req_seq)
    );

    regs u_regs (
        .clk          (clk50),
        .rst          (rst),
        .addr         (reg_addr),
        .we           (reg_we),
        .wdata        (reg_wdata),
        .rdata        (reg_rdata),
        .phase_inc    (phase_inc),
        .amp_mv       (amp_mv_cal),
        .status_byte  (status_byte),
        .lock_err     (32'd0),
        .period_clocks_dbg (period_clocks_dbg),
        .cycles_dbg   (cycles_dbg),
        .mode         (mode),
        .target_pp_mv (target_pp_mv),
        .phase_trim   (phase_trim),
        .gain_trim    (gain_trim),
        .phase_delay  (phase_delay),
        .bypass_en    (bypass_en),
        .amp_trim     (amp_trim),
        .scratch      (scratch)
    );

    // -------------------------------------------------------------- DRDY/LED
    reg [15:0] drdy_cnt;
    always @(posedge clk50) begin
        if (rst)
            drdy_cnt <= 16'd0;
        else if (amp_valid)
            drdy_cnt <= 16'd50000;        // 1 ms pulse
        else if (drdy_cnt != 16'd0)
            drdy_cnt <= drdy_cnt - 16'd1;
    end
    assign drdy = (drdy_cnt != 16'd0);

    assign led = {locked, signal_valid, freq_valid};

endmodule
`default_nettype wire
