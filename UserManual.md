# SuplaDeviceGUI user manual

`SUPLA_GPIO_PARAMETERS` is enabled automatically when `SUPLA_RELAY` or
`SUPLA_LIMIT_SWITCH` is enabled. It provides the **GPIO Electrical Parameters**
page for relay, LED and binary-sensor active-state and pull-up settings.

## Output protection

`SUPLA_OUTPUT_PROTECTION` enables the **Output protection** section on the
I/O Parameters page. It applies to relay and RGB/CCT outputs created from GPIO
or supported I/O expanders. Each output can use **Turn off above**, **Turn on
below**, or both thresholds for the same measurement in one form. Sources are
local temperature or humidity from a temperature/humidity channel, a local
temperature channel, or phase 1 current, active power or voltage from a local
electricity meter.
Relay channels can also be sources: turn a selected output on when the source
relay turns on, off when it turns off, or follow both changes. Temperature and
humidity rules also support turning on above or off below a threshold.
Relay sources and outputs are identified by their GPIO labels in the form.
Relay-state rules react to state changes and have no delay or humidity gate;
the relay staircase timer, if configured, is managed separately by SuplaDevice.
Choose the source and any applicable threshold, then save the page.
The page groups both thresholds into one displayed rule when they use the same
output and measurement. It lists configured rules and one form for adding a
rule, so the form does not grow with the number of unused outputs. To change a
rule, remove it and add the replacement.

SuplaDevice conditions send the selected ON or OFF action at the threshold.
An invalid measurement turns the output off when an OFF rule is enabled; it
does not turn the output on when only an ON rule is enabled. Conditions are evaluated when bound at
startup and on measurement changes. They send an action on entering the
matching range, rather than continuously enforcing the output state. There
is no persistent lock, manual reset or release delay. Set the lower threshold
below the upper threshold to avoid repeated switching near one value.
Rules using a binary sensor are currently unsupported. The
configuration stores only enabled rules. The feature can be removed from the
firmware by disabling `SUPLA_OUTPUT_PROTECTION` in `platformio.ini`.
Settings saved by older Output protection formats are not imported; configure
the rules again after updating the firmware.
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

`SUPLA_PZEM` enables PZEM-004T v3 meters. Select matching PZEM TX/RX 1F
functions for a single-phase meter, or matching PZEM TX/RX 3F functions for
three meters on one RX/TX pair. Set the three meter addresses to 0x01,
0x02 and 0x03 before connecting them to the shared serial bus. Tasmota
templates use the same PZEM pin codes for both modes; importing a template
selects 1F by default. Select 3F manually in GPIO Functions if needed.
