# SuplaDeviceGUI user manual

## I/O expanders

`SUPLA_PCF8574` enables PCF8574/A expanders, `SUPLA_MCP23017` enables
MCP23017 expanders, and `SUPLA_PCA9685` enables the 16-channel PCA9685 PWM
controller. When any flag is enabled, the **I/O Expanders** page is
available in the configuration interface. Configure the I2C SDA and SCL pins
on the device GPIO page first, then select each expander type, its I2C address,
and the function of each used pin. Supported pin functions are relay, button,
and binary sensor. With `SUPLA_ROLLERSHUTTER`, the roller shutter motor UP and
DOWN functions are also available. Assign one UP and one DOWN output to the
same non-zero group to create a roller shutter. The outputs may be located on
different expanders. Saving the page restarts the device.

With `SUPLA_PCA9685`, PWM outputs can be configured as Dimmer, RGB, RGBW or
CCT. All components of one light use the same non-zero group. RGB requires
Red, Green and Blue; RGBW additionally requires White; CCT requires Warm and
Cold. A group containing Red, Green, Blue, Warm and Cold creates one RGBCCT
channel. PWM functions are available only when the corresponding
`SUPLA_RGBW` or `SUPLA_CCT` flag is enabled. PCA9685 outputs use a shared
1000 Hz frequency.

Only configured expanders and pins are stored. Expander addresses and SUPLA
channel numbers must be unique.
