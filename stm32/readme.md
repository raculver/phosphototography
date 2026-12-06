## STM32 Nucleo Project for Phosphotography

- Hardware: STM32 Nucleo F446RE

# Intent of project
- Two DAC channels for x and y
- z axis provided by PWM output
- Tim6 triggers both DACs at 1 MHz
- Tim2 supplies PWM at 8 MHz resln
- Tim2 CCR1 register is used to DMA-write duty cycle of PWM


# Complications
- The STM32 Nucleo F446RE only has 128 kB of SRAM, which meant I was struggling for memory when transferring x,y,z samples.
- For this reason, I decided to transfer only the image size, retrace quantities, and (3-bit) Z values over UART to the Nucleo Board.
- The board then uses three small ring buffers for DAC1, DAC2 and Tim2 CCR1 (used to drive duty cycle of PWM on Tim2 Ch1).
