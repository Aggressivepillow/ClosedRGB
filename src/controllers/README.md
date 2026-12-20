# Controllers

Place hardware-specific controller implementations here.

Each controller should:
- Inherit from `RGBDevice` (see `include/RGBDevice.h`); headers go in `include/controllers/`
- Implement `Detect()` honestly: return false when the hardware is absent
- Contain the protocol logic adapted from OpenRGB (keep its copyright header)
- Log per-frame calls (`SetColor`) with `LOG_DEBUG`, not `LOG_INFO`
- Be registered inside `DeviceManager::DetectDevices()`

Safety: never write to SMBus/I2C or send HID output reports whose format has not
been confirmed against OpenRGB or a USB capture.

Example future files:
- `MotherboardController.cpp` / `.h`
- `RAMController.cpp` / `.h`
- `GPUController.cpp` / `.h`
- `FanController.cpp` / `.h`
