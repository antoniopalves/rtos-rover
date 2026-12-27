# UGV02 Project Context — Simulation & C++ Firmware/RTOS

> **Purpose of this file:** Personal reference, repository documentation, and bootstrap context for starting a new AI-assisted chat session from scratch.

---

## 1. Project Goal & Scope

The goal of this project is to learn and practice **low-level embedded robotics, real-time systems (RTOS), and communication protocols (UART, I2C, encoders/PWM, serial framing)** without buying hardware yet and without soldering.

The target platform is the **Waveshare UGV02** (6×4 / 4WD skid-steer rover with an internal **ESP32** sub-controller and optional Linux host such as Raspberry Pi / Jetson).

### Initial Phase Scope (Cost: €0 — Software / Simulation Only)
1. **Verify and prepare the existing WSL2 environment** (do not break the existing PX4/VRX thesis setup).
2. **Recreate the low-level firmware / RTOS in C++** for the ESP32 architecture (FreeRTOS tasks, UART parsing, I2C sensor abstraction, watchdog, motor control/PID loop).
3. **Control the simulated rover via `WASD` keys in a console**, progressing from direct serial/UART control to ROS 2 / Gazebo integration.
4. **Keep everything version-controlled** in a dedicated Git repository so documentation, architecture notes, and code evolve together.

### Future Phases (Optional / Post-Simulation)
- Add a **binary serial protocol** (e.g., COBS + CRC-16) or **`micro-ROS`** and benchmark latency/jitter against JSON over UART.
- Test with physical **Waveshare UGV02** hardware (HIL/real deployment) with zero soldering.
- Expand with Raspberry Pi, camera (ArUco/AprilTag), 360° LiDAR (`SLAM`/`Nav2`), and a **2-DoF Pan-Tilt turret** (ST3215 serial bus servos).

---

## 2. Current Development Environment (WSL2)

- **OS:** Windows + **WSL2** running **Ubuntu 22.04 LTS**
- **IDE:** Classic **VS Code** (connected to WSL2 via *Remote - WSL*)
- **Graphics:** WSLg with NVIDIA adapter (`MESA_D3D12_DEFAULT_ADAPTER_NAME=NVIDIA`, `OGRE2_RENDERSYSTEM="OpenGL 3+"`)
- **Existing ROS 2 & Gazebo Setup (from Master's thesis — DO NOT BREAK):**
  - **ROS 2 Distro:** `Humble` (`/opt/ros/humble/setup.bash`)
  - **Gazebo Version:** **Gazebo Harmonic** (`export GZ_VERSION=harmonic`, using `ros_gz_sim` and `ros_gz_bridge`)
  - Existing workspaces: `~/vrx_ws`, `~/PX4-Autopilot`, `~/ros2_ws`

### Important Compatibility Note (Gazebo Harmonic vs. Gazebo Classic)
The official `waveshareteam/ugv_ws` repository (branch `ros2-humble-develop`) targets **ROS 2 Humble + Gazebo Classic** (`ros-humble-gazebo-*`). Because this machine already uses **Gazebo Harmonic** (`gz sim`), **do NOT blindly install Gazebo Classic packages** over the existing setup, as they can conflict with `ros_gz_*` / Harmonic.

Before choosing the simulation path, verify what is installed in WSL2 and decide between:
- **Option A (Recommended for clean isolation):** Keep Gazebo Harmonic intact and run a lightweight URDF/Gazebo Harmonic simulation (or Docker container for the official Classic-based `ugv_ws`).
- **Option B:** Use only the URDF/meshes from `ugv_ws` adapted to Gazebo Harmonic (`gz sim`).

---

## 3. Recommended Technical Choices (Defaults)

Since the user wants to learn **UART/I2C/RTOS fundamentals** properly:

- **Firmware Framework:** **ESP-IDF (native C/C++ + FreeRTOS + CMake)** instead of Arduino.
  - *Why:* Exposes real FreeRTOS APIs (`xTaskCreate`, queues, mutexes, timers, task priorities, watchdogs), hardware peripherals (UART, I2C, PCNT, LEDC PWM), and avoids hiding details behind Arduino wrappers.
- **ESP32 Simulator:** **Wokwi (VS Code extension or CLI)** as the primary visual simulator (supports ESP32, FreeRTOS, UART, I2C, PWM, PCNT, timers, watchdogs), with **QEMU for ESP32** as an optional CLI/automated-testing path later.
- **Hardware Abstraction (HAL):** Abstract hardware drivers (`IMotorDriver`, `IImuDriver`, `IPowerSensor`, `IUartTransport`) so the same FreeRTOS control and protocol logic can run against **mocks in simulation** and later bind to the **real UGV02 peripherals**:
  - **MCU:** ESP32 (Wi-Fi/BLE, USB-C via CP2102, 40-pin UART header)
  - **IMU:** `ICM20948` (9-axis over I2C)
  - **Power monitor:** `INA219` (over I2C, 3S 18650 UPS)
  - **Motors:** JGB37-520 12 V DC motors (4WD skid-steer, encoders read on front 2 wheels)
  - **Expansion (later):** ST3215 serial bus servos (half-duplex UART TTL, up to 1 Mbps)
- **Console Control (`WASD`):**
  - **Stage 1:** A simple `WASD` keyboard controller (Python or C++) talking over virtual UART to the simulated ESP32 firmware (start with **Waveshare-compatible JSON** lines at `115200 baud` or simple command frames, then migrate to binary COBS+CRC).
  - **Stage 2:** Connect the firmware/CLI concept to ROS 2 (`/cmd_vel` ↔ UART bridge node) and Gazebo.
- **Starting Waveshare JSON Protocol Reference:**
  - `{"T":1,"L":0.5,"R":0.5}` — Wheel speed control (`CMD_SPEED_CTRL`)
  - `{"T":11,"L":164,"R":164}` — Direct PWM (`CMD_PWM_INPUT`, `-255` to `255`)
  - `{"T":13,"X":0.1,"Z":0.3}` — Linear `X` (m/s) & angular `Z` velocity (`CMD_ROS_CTRL`)
  - `{"T":126}` — Request 9-axis IMU data (`CMD_GET_IMU_DATA`)
  - `{"T":130}` — Request base chassis feedback (`CMD_BASE_FEEDBACK`)

---

## 4. VS Code Extensions to Install (WSL2 Classic VS Code)

Install these extensions inside the **WSL2 remote** session of VS Code:

1. **WSL** (`ms-vscode-remote.remote-wsl`) — *required to open folders inside Ubuntu 22.04 (`~/...`, never `/mnt/c/...`).*
2. **C/C++** (`ms-vscode.cpptools`) — *IntelliSense, navigation, and debugging for C/C++.*
3. **CMake Tools** (`ms-vscode.cmake-tools`) — *CMake support for ESP-IDF and ROS 2 C++ packages.*
4. **Espressif IDF** (`espressif.esp-idf-extension`) — *official ESP-IDF integration (build, monitor, menuconfig, QEMU support).*
5. **Wokwi Simulator** (`wokwi.wokwi-vscode`) — *simulate ESP32 + FreeRTOS + UART/I2C directly in VS Code.*
6. **Python** (`ms-python.python`) — *for the `WASD` console tool, serial fault-injection tests (`pytest`), and log plotting.*
7. **GitLens** (`eamodio.gitlens`) — *optional, helpful for reviewing diffs and commits.*
8. **Markdown All in One** (`yzhang.markdown-all-in-one`) — *for maintaining this documentation.*

> **Note on AI extensions:** No Gemini VS Code extension is strictly required. Using a dedicated chat session with this `.md` keeps the workflow focused on manual coding, testing, and debugging without auto-generating core logic prematurely.

---

## 5. Planned Repository Structure

Keep everything inside the WSL2 Linux filesystem (e.g., `~/rtos-rover`), **not** under `/mnt/c/`:

```text
rtos-rover/
├── README.md
├── UGV02_PROJECT_CONTEXT.md      # This file (context + AI coaching rules)
├── docs/
│   ├── architecture.md           # Block diagrams, FreeRTOS tasks, bus map
│   └── protocol.md               # JSON baseline & future binary protocol spec
├── firmware/                     # ESP-IDF C++ project (FreeRTOS + HAL)
│   ├── CMakeLists.txt
│   ├── wokwi.toml                # Wokwi simulator config
│   ├── diagram.json              # Virtual ESP32 wiring (UART, I2C, etc.)
│   └── main/
│       ├── CMakeLists.txt
│       ├── main.cpp
│       ├── hal/                  # Interfaces + mock drivers (IMU, motors, INA219)
│       ├── control/              # Kinematics & PID loop
│       └── protocol/             # UART framing, parser, command dispatcher
├── host/                         # C++17 POSIX WASD console over TCP/UART
│   ├── CMakeLists.txt
│   └── main.cpp
├── tests/
│   └── test_protocol.py          # pytest fault-injection tests (bad frames, timeouts)
└── sim/                          # ROS 2 / Gazebo integration (later stage)
    └── (ugv_ws notes, launch files, or git submodule/bridge package)
```

---

## 6. Dependencies & Environment Checklist (To Verify First)

Before installing anything new, run read-only checks in WSL2:

```bash
# OS & ROS 2
lsb_release -a
ls /opt/ros
echo "GZ_VERSION=$GZ_VERSION"
gz sim --version 2>/dev/null || gazebo --version 2>/dev/null

# Dev tools
git --version
python3 --version
cmake --version
ninja --version 2>/dev/null || echo "ninja not installed"

# Existing folders
ls -la ~ | grep -E "ros2|vrx|PX4|ugv|esp"
```

### Dependencies to Install Later (Step by Step)
- **Base build tools (Ubuntu):** `git`, `wget`, `flex`, `bison`, `gperf`, `python3`, `python3-pip`, `python3-venv`, `cmake`, `ninja-build`, `ccache`, `libffi-dev`, `libssl-dev`, `dfu-util`, `libusb-1.0-0`
- **ESP-IDF (v5.x stable):** installed into `~/esp/esp-idf` (via CLI or the VS Code Espressif IDF extension)
- **Python tooling (in a venv):** `pyserial`, `pytest`
- **ROS 2 / Gazebo:** reuse existing `ROS 2 Humble` + `Gazebo Harmonic` (do not overwrite)

---

## 7. First Step-by-Step Roadmap

1. **Step 0 — Audit WSL2 & Initialize Repo:** Run the checklist commands above, create `~/rtos-rover`, initialize `git init`, and add this file.
2. **Step 1 — Hello FreeRTOS on ESP-IDF + Wokwi:** Set up ESP-IDF, create a minimal C++ FreeRTOS app with 2 tasks (e.g., periodic heartbeat + UART echo), and run it in Wokwi.
3. **Step 2 — UART Protocol & `WASD` Console:** Implement a clean command parser (non-blocking state machine, watchdog timeout) and drive it from the host console (`W/A/S/D` to move, `X`/`Space` to stop, `Q` to quit).
4. **Step 3 — HAL & Mock Peripherals (I2C/Encoders/PID):** Add mock `ICM20948` (I2C), `INA219` (I2C), and wheel encoder/PID velocity control running in deterministic FreeRTOS tasks.
5. **Step 4 — Fault-Injection Testing:** Write `pytest` tests sending truncated frames, invalid JSON/bytes, and simulated timeouts to verify the watchdog stops the motors safely.
6. **Step 5 — Simulation Bridge (ROS 2 + Gazebo Harmonic):** Connect the verified rover model/kinematics to Gazebo Harmonic so `WASD` / `/cmd_vel` moves the virtual UGV02.

---

## 8. Instructions for the AI Assistant (Collaboration Rules)

When starting a new chat with this file, follow these rules:

1. **Act as a hands-on engineering mentor, not a code generator.**
   - Explain **what** we are about to do, **why** it matters, and give the **exact commands or skeleton** needed.
   - Let **me** type, run, and debug the code first, then help me diagnose errors based on the terminal output I paste back.
2. **Do not dump full completed subsystems** (especially FreeRTOS tasks, UART parsers, I2C drivers, PID controllers, or safety watchdogs) unless I explicitly ask for an example. Prefer small incremental steps and code reviews.
3. **Always protect my existing thesis environment:** Remind me not to install conflicting Gazebo Classic packages over `Gazebo Harmonic` + `ROS 2 Humble`, and keep all work inside WSL2 (`~/...`).
4. **Go one step at a time:** Start by asking me to run the **Step 0 audit commands** from Section 6 and paste the output before moving to installations.
5. **Language:** Communicate with me in **Portuguese** (European Portuguese preferred), while keeping code, comments, file names, and commit messages in **English**.

---

## 9. Current Status & Decisions Log

- **2026-12-21 — Repo & GitHub:** Created `rtos-rover` (`~/rtos-rover`), pushed initial commit to `origin/main` via SSH (`id_ed25519_github`).
- **2026-12-21 — WSL2 Audit:** Ubuntu 22.04.5 LTS, ROS 2 Humble, `gz sim 8.10.0` (Harmonic) + `ros-humble-ros-gzharmonic-*`. Leftover packages (`gazebo-common`, `gazebo-plugin-base`, `ros-humble-gazebo-msgs`, `libgazebo11`) detected — **do not run `sudo apt autoremove` or mass-upgrade packages**.
- **2026-12-21 — Toolchain:** Installed `python3-venv` and `dfu-util`. Installed **ESP-IDF `v5.5.7`** (CLI workflow, `~/esp/esp-idf`, target `esp32`) with lazy alias `get_idf` (not auto-sourced in `~/.bashrc` to protect ROS 2).
- **2026-12-21 — VS Code & Wokwi:** Uninstalled `espressif.esp-idf-extension` to avoid conflicts with CLI. Base extensions ready (`cpptools`, `python`, `cmake-tools`, `wokwi-vscode`). Free Wokwi license activated.
- **2026-12-22 — Step 2 Completed (UART JSON + Watchdog + C++ Host Console):**
  - Implemented `UART0` line-based `cJSON` parser (`{"T":13,"X":float,"Z":float}`, CR/LF tolerant) and 500 ms safety watchdog in `firmware/main/main.cpp`.
  - Built native C++17 POSIX console (`host/main.cpp`, `host/CMakeLists.txt`) with `termios` raw mode, `poll()` multiplexing, and 10 Hz keep-alive over TCP (chosen over Python to allow sharing COBS/CRC C++ code later).
  - Wokwi Community License did not open `rfc2217ServerPort`; pivoted serial testing to ESP-IDF's `qemu-xtensa` (installed via `idf_tools.py` after adding `libslirp0` with zero impact on ROS 2 / Gazebo Harmonic), launched with `-serial tcp:127.0.0.1:5555,server,nowait`.
  - Deferred UX polish (suppressing duplicate `MOTOR` logs on repeated setpoints and optional true key-up control) to prioritize FreeRTOS core work.
  - **Next (Step 3):** Deterministic FreeRTOS control loop (`vTaskDelayUntil`), mailbox pattern (`xQueueOverwrite`/`xQueuePeek`) with timestamped watchdog, and skid-steer differential kinematics.
- **2026-12-26 — Step 3A + 3C Completed (Deterministic 50 Hz Loop + Mailbox + Log Filtering):**
  - Added `TickType_t timestamp_ticks` to `DriveCommand` and converted `cmd_queue` to a size-1 Mailbox (`xQueueOverwrite` in `uart_rx_task`, non-blocking `xQueuePeek(..., 0)` in `motor_control_task`).
  - Migrated `motor_control_task` from event-driven `xQueueReceive` to a deterministic **50 Hz (20 ms)** periodic loop using `vTaskDelayUntil`, with unsigned tick-safe 500 ms watchdog checks (`(now - cmd.timestamp_ticks) > kWatchdogTimeout`).
  - Added state-change log filtering (`last_vx`, `last_wz`) to eliminate log spam in the high-priority control task.
  - Verified in QEMU with `host/rover_console` and observed live 500 ms watchdog triggers via `nc 127.0.0.1 5555`.
  - **Next (Step 3B):** Skid-steer differential kinematics (`(vx, wz)` → `(v_left, v_right)`) with physical speed clamping/saturation.
- **2026-12-27 — Step 3B Completed (Skid-Steer Kinematics + Clamping):**
  - Added UGV02 physical constants (`kTrackWidthMeters = 0.175f`, `kMaxWheelSpeedMps = 0.50f`), `WheelSpeeds` struct, and `compute_wheel_speeds()` with `std::clamp` saturation.
  - Wired wheel speed targets (`vL`, `vR`) into `motor_control_task` and verified direction signs (`rover_console`) and saturation + live watchdog timeout (`nc`).
- **2026-12-27 — Step 4A Completed (Modularization + Motor HAL + SimMotorDriver):**
  - Extracted skid-steer kinematics into `kinematics.hpp` / `kinematics.cpp`.
  - Created `IMotorDriver` hardware abstraction interface (`motor_hal.hpp`) and first-order inertia simulator `SimMotorDriver` (`sim_motor_driver.hpp/.cpp`, `tau = 0.15s`).
  - Wired `IMotorDriver*` into `motor_control_task` via `xTaskCreate` argument, added 5 Hz decimated telemetry (`log_divider`), and validated smooth acceleration/reversal curves in QEMU.
