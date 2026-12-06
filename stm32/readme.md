## STM32 Nucleo Project for Phosphotography

- Hardware: STM32 Nucleo F446RE

# Intent of project
- Two DAC channels for x and y
- z axis provided by PWM output
- Tim6 triggers both DACs at 1 MHz
- Tim2 supplies PWM at 8 MHz resln
- Tim2 CCR1 register is used to DMA-write duty cycle of PWM
