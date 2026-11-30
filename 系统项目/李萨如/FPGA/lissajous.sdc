# 50 MHz board oscillator
create_clock -name clk50 -period 20.000 [get_ports clk50]

derive_clock_uncertainty

# ADC data is source-synchronous at 12.5 MSPS and is intentionally
# oversampled/filtered by the 50 MHz clock.  It is not a 50 MHz timing path.
set_false_path -from [get_ports adc_data*]

# Generated clocks and DAC data are outputs; the external devices define the
# timing.  Keep the internal clk50 path fully constrained.
set_false_path -to [get_ports adc_clk]
set_false_path -to [get_ports dac_clk]
set_false_path -to [get_ports dac_data*]

# SPI is oversampled at 50 MHz (SCK is only 4.5 MHz).
set_false_path -from [get_ports spi_cs_n]
set_false_path -from [get_ports spi_sck]
set_false_path -from [get_ports spi_mosi]
set_false_path -to [get_ports spi_miso]

# Asynchronous push button / power-on reset.
set_false_path -from [get_ports rst_n]
