#include "hal/i2c_bus.h"
extern "C" {
#include "third_party/codec_board/codec_board.h"
#include "third_party/codec_board/codec_init.h"
}

i2c_master_bus_handle_t i2cBus() {
    static bool tried = false;
    if (!tried) {
        tried = true;
        set_codec_board_type("S3_ePaper_1_54");  // pins SDA47/SCL48 come from this board entry
        init_i2c(0);
    }
    return (i2c_master_bus_handle_t)get_i2c_bus_handle(0);
}
