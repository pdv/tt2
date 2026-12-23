#pragma once

#include "compiler.h"
#define UHD_NO_SLEEP_MGR
#define USB_HOST_POWER_MAX 500
#define USB_HOST_UHI { .install = keyboard_install, .enable = keyboard_enable, \
                       .uninstall = keyboard_uninstall }

#include "uhc.h"

uhc_enum_status_t keyboard_install(uhc_device_t *dev);
void keyboard_enable(uhc_device_t *dev);
void keyboard_uninstall(uhc_device_t *dev);

bool keyboard_connected(void);
uint8_t keyboard_read(void);
