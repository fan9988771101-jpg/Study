`default_nettype none
// AD9481 (8-bit, A-port only) + AD9764 (14-bit) wrapper.
module top_lissajous_ad9481 (
    input  wire        clk50,
    input  wire        rst_n,
    input  wire [7:0]  adc_data,
    input  wire        adc_dco,
    output wire        adc_clk,
    output wire        dac_clk,
    output wire [13:0] dac_data,
    output wire        bypass,
    output wire        drdy,
    output wire [2:0]  led,
    input  wire        spi_cs_n,
    input  wire        spi_sck,
    input  wire        spi_mosi,
    output wire        spi_miso
);

    top_lissajous #(
        .ADC_BITS (8),
        .DAC_BITS (14),
        .USE_DCO  (0)
    ) u_top (
        .clk50      (clk50),
        .rst_n      (rst_n),
        .adc_data   (adc_data),
        .adc_dco    (adc_dco),
        .adc_clk    (adc_clk),
        .dac_clk    (dac_clk),
        .dac_data   (dac_data),
        .bypass     (bypass),
        .drdy       (drdy),
        .led        (led),
        .spi_cs_n   (spi_cs_n),
        .spi_sck    (spi_sck),
        .spi_mosi   (spi_mosi),
        .spi_miso   (spi_miso)
    );

endmodule
`default_nettype wire
