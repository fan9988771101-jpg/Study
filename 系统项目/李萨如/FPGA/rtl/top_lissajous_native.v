`default_nettype none
// Board-native wrapper: ADS822 (10-bit, 2 Vpp) + DAC900 (10-bit).
module top_lissajous_native (
    input  wire        clk50,
    input  wire        rst_n,
    input  wire [9:0]  adc_data,
    input  wire        adc_dco,
    output wire        adc_clk,
    output wire        dac_clk,
    output wire [9:0]  dac_data,
    output wire        bypass,
    output wire        drdy,
    output wire [2:0]  led,
    input  wire        spi_cs_n,
    input  wire        spi_sck,
    input  wire        spi_mosi,
    output wire        spi_miso
);

    top_lissajous #(
        .ADC_BITS (10),
        .DAC_BITS (10),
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
