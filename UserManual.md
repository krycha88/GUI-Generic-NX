# SuplaDeviceGUI user manual

`SUPLA_GPIO_PARAMETERS` is enabled automatically when `SUPLA_RELAY` or
`SUPLA_LIMIT_SWITCH` is enabled. It provides the **GPIO Electrical Parameters**
page for relay, LED and binary-sensor active-state and pull-up settings.

## Output protection

`SUPLA_OUTPUT_PROTECTION` enables a small **Basic output protection** section
on the I/O Parameters page. A rule turns an output off when local temperature,
phase 1 current, or active power exceeds its threshold. Invalid measurements
also turn the output off. Rules trigger on entering the matching range and do
not prevent someone from manually turning the output on again. Only configured
rules are stored: one key, a two-byte header, and seven bytes per rule.
When a current threshold turns a relay off, its Supla channel reports the
overcurrent cutoff flag. Power protection has no equivalent Supla flag.
Form labels name the GPIO function and pin; the Supla channel number appears
in square brackets, for example `Relay / GPIO 5 [45]`. Sensors without a GPIO
show the measurement name and channel number in brackets.

`SUPLA_OUTPUT_CONDITIONS` adds **Advanced conditions** to the same page. It
enables measurement rules in both directions, relay-state rules, and timed
output rules. Both flags must be enabled for the advanced section. A timed rule
turns its output on with a selected relay GPIO. After the source turns off, it
keeps the output on for the configured number of seconds. If an optional
measurement condition is selected, it waits beyond that delay until the
selected value falls below its threshold. Invalid readings keep the output on.
Supported measurements are temperature, humidity, current, power and voltage.
Turning the source on again cancels the pending shutdown.
After a restart, the output follows the current relay GPIO and selected
measurement: the relay GPIO on turns it on. With the relay GPIO off, a
configured value at or above the threshold turns it on; a lower value or no
measurement condition leaves it off. No new delay starts at boot.

Advanced timing uses SuplaDevice's periodic `onTimer()` callback; it creates
no extra channel. Basic protection rules use `outProtect` in both variants;
advanced conditions and timed rules use `outConds`. Only configured rules are
stored. Backup and restore include both keys, so basic protection remains
available after enabling or disabling the advanced flag.
Advanced rules saved earlier under `outProtect` are not imported into `outConds`.
The page has one Save button; remove a rule and add its replacement to edit it.
Changing GPIO assignments on the main page restarts the device so the I/O
Parameters page shows the updated outputs.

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

With `SUPLA_PCA9685`, PWM outputs are configured as Red, Green, Blue, Warm
white and Cold white. The same color model is used for GPIO PWM outputs. All
colors of one light use the same non-zero group. Each group creates one SUPLA
channel: Warm white alone is a Dimmer, Warm white with Cold white is CCT,
Red/Green/Blue is RGB, and all five colors are RGBCCT. PWM functions are
available when `SUPLA_RGBW` is enabled. PCA9685 outputs use a shared 1000 Hz
frequency.

The Device group list links outputs and buttons to a device. PCF8574 and
MCP23017 pins are marked as Button and assigned to a group on the I/O
Expanders page, while their type and function are configured together with
GPIO buttons on the Buttons page.
A GPIO, PCF8574 or MCP23017 button controls PCA9685 lighting when both use the
same group.

Groups work across GPIO and all supported expanders. A GPIO button can control
a PCF8574 or MCP23017 relay, and an expander button can control a GPIO relay or
lighting output. Roller shutters use the dedicated Roller shutter Up and Down
button functions so the direction remains explicit.

Only configured expanders and pins are stored. Expander addresses and SUPLA
channel numbers must be unique.
