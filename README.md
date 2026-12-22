# rtos-rover

Simulation-first embedded robotics project implementing ESP32 FreeRTOS firmware, serial control protocols, and ROS 2 / Gazebo Harmonic integration based on the Waveshare UGV02 architecture.

See `UGV02_PROJECT_CONTEXT.md` for architecture, constraints, decisions log, and roadmap.

## Quick Start (QEMU + Host WASD Console)

### 1. Build & Run ESP32 Firmware (Terminal 1)

```bash
cd ~/rtos-rover/firmware
get_idf
idf.py build

# Refresh QEMU flash images after a new build (stop with Ctrl+A, X):
# idf.py qemu

qemu-system-xtensa -M esp32 -m 4M \
  -drive file=build/qemu_flash.bin,if=mtd,format=raw \
  -drive file=build/qemu_efuse.bin,if=none,format=raw,id=efuse \
  -global driver=nvram.esp32.efuse,property=drive,value=efuse \
  -global driver=timer.esp32.timg,property=wdt_disable,value=true \
  -nic user,model=open_eth \
  -nographic \
  -serial tcp:127.0.0.1:5555,server,nowait
```

### 2. Build & Run C++ Host Console (Terminal 2 — without `get_idf`)

```bash
cd ~/rtos-rover/host
cmake -S . -B build
cmake --build build
./build/rover_console
```
