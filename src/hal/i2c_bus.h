#pragma once
#include <driver/i2c_master.h>

// One I2C master bus (port 0, SDA47/SCL48) shared by the touch controller, the ES8311 codec and the RTC.
// The codec driver owns the bus creation; everything else adds a device on the same handle.
// Never call Wire.begin(): it would try to claim the same port.
i2c_master_bus_handle_t i2cBus();   // nullptr if the bus could not be created
