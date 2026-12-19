# Controllers

Place hardware-specific controller implementations here.

Each controller should:
- Inherit from `RGBDevice` (see `include/RGBDevice.h`)
- Contain the protocol logic adapted from OpenRGB
- Be registered inside `DeviceManager::DetectDevices()`

Example future files:
- `MotherboardController.cpp` / `.h`
- `RAMController.cpp` / `.h`
- `GPUController.cpp` / `.h`
- `FanController.cpp` / `.h`
