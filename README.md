# IoT-laitteiden-liit-nn-t-TX00EX79-3006
Course for school, full stack embedded / IoT, endpoint to endpoint


## Ex4 answers

1. How does pico-display decide which drivers to build, and why must those options be set
before add_subdirectory()?

The display library has an ON/OFF setting for each screen type. It only builds the ones set to ON. I turned on
only SSD1306. The settings must come first because add_subdirectory() reads them right away.

2. What are the separate responsibilities of PicoI2CBus, PicoI2CDevice, and the abstract 
i2c_device interface?

PicoI2CBus sets up the wires (pins 14/15, speed). PicoI2CDevice talks to one chip on those wires (address 0x3C).
i2c_device is just a list of functions a device must have, so the screen code works with any I2C device.

3. Why is alarm_logic a separate CMake target, and what does the alarm_logic namespace
accomplish?

alarm_logic is its own library so the alarm rules stay separate from the hardware code. That means it can be
tested and reused alone. The namespace (alarm_logic::) stops its names from clashing with other code.


4. What does PUBLIC mean for a CMake library’s include directories?

PUBLIC means the include folder is shared with anyone who uses the library. That's why main.cpp can include
alarm_logic.hpp.

5. What does CMake do, what does Ninja do, and what do the compiler and linker do?

CMake makes the build plan. Ninja runs the plan. The compiler turns each .cpp into machine code. The linker joins
it all into one .elf file.

6. Why do we use an ELF for source-level debugging rather than only a raw binary image?

The ELF has names and line numbers, so the debugger can show functions, code lines and variables. A .bin is only
raw bytes.

7. What would need to change in replace the simulated values?

The fake temperature list gets replaced by the real sensor, and the fixed 15/30 come from MQTT instead.
alarm_logic doesn't change.