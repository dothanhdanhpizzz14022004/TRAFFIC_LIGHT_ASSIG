# Dual-Road Traffic Light Controller

An embedded traffic light control system for two intersecting roads, developed in **C** using the **STM32 HAL** on an **XNUCLEO-F103RB** microcontroller.

The project implements automatic and manual traffic light operation, configurable signal durations, button-based interaction, and environmental monitoring with a DHT20 temperature and humidity sensor. A 16x2 I2C LCD displays the current operating mode and system information.

## Features

- **Automatic mode:** Runs a four-phase traffic light sequence for two roads.
- **Manual mode:** Allows the operator to move between signal phases using push buttons.
- **Timing configuration mode:** Allows the red, yellow, and green durations to be adjusted at runtime.
- **Configuration validation:** Checks the relationship between the configured signal durations before applying them.
- **Environmental monitoring:** Reads temperature and relative humidity from a DHT20 sensor.
- **LCD interface:** Displays traffic light status, remaining time information, configuration values, and sensor readings.
- **Cooperative task scheduler:** Runs periodic application tasks using a 10 ms system tick.
- **Button debouncing and auto-repeat:** Filters button input and supports repeated adjustments while a button is held.

## Hardware

| Component | Description |
|---|---|
| Microcontroller | STM32F103RBTx |
| Traffic lights | Two sets of red, yellow, and green indicators |
| Push buttons | Four buttons for mode selection and control |
| Display | 16x2 LCD with I2C interface |
| Temperature and humidity sensor | DHT20 (I2C) |
| Debug/status LEDs | GPIO indicators configured in the project |

### Pin Configuration

The following pin assignments are taken from the current firmware configuration in `Core/Inc/main.h`.

| Function | STM32 Pin |
|---|---|
| Road 1 – Green | PB3 |
| Road 1 – Yellow | PB5 |
| Road 1 – Red | PB3 + PB5 |
| Road 2 – Green | PB4 |
| Road 2 – Yellow | PB10 |
| Road 2 – Red | PB4 + PB10 |
| Mode button (BTN1) | PA8 |
| Increment button (BTN2) | PA9 |
| Decrement button (BTN3) | PC7 |
| Set button (BTN4) | PB6 |
| I2C1 – SCL | PB8 |
| I2C1 – SDA | PB9 |
| Status LED | PA5 |

**Note:** Each road uses two GPIO output lines to encode four lamp states: OFF, GREEN, YELLOW, and RED. Check the actual board wiring and output-driver circuit before connecting the indicators.

## Operating Modes

The system has three operating modes. Pressing the **Mode** button (BTN1) switches between them in this order:

`AUTO → MANUAL → TUNING → AUTO`

### 1. Automatic Mode

The controller continuously runs the following four phases:

| Phase | Road 1 | Road 2 |
|---|---|---|
| 1 | Green | Red |
| 2 | Yellow | Red |
| 3 | Red | Green |
| 4 | Red | Yellow |

The sequence repeats automatically. The initial configured durations are:

| Signal | Initial duration |
|---|---:|
| Red | 8 seconds |
| Yellow | 3 seconds |
| Green | 5 seconds |

Press **Set** (BTN4) to switch the LCD between the traffic status page and the DHT20 sensor page.

### 2. Manual Mode

The operator controls the traffic light phase using the buttons:

| Button | Function |
|---|---|
| BTN1 – Mode | Switch to TUNING mode |
| BTN2 – Increment | Move to the next phase |
| BTN3 – Decrement | Move to the previous phase |
| BTN4 – Set | Apply the manual transition logic |

When the operator requests a transition from Road 2 Green, the controller switches to Road 2 Yellow and enforces a **2-second safety interval** before returning to Road 1 Green.

### 3. Timing Configuration Mode (TUNING)

The operator can configure the red, yellow, and green durations in sequence.

| Button | Function |
|---|---|
| BTN1 – Mode | Exit to AUTO mode |
| BTN2 – Increment | Increase the selected duration |
| BTN3 – Decrement | Decrease the selected duration |
| BTN4 – Set | Confirm the current field and move to the next one |

Configuration behavior:

- Each duration is limited to **1–99 seconds**.
- Holding Increment and Decrement together for approximately **0.5 seconds** resets the selected value to 1 second.
- The controller validates the complete configuration before applying it.
- The required relationship is **Red = Yellow + Green**, with Red greater than both Yellow and Green.
- If validation fails, the LCD displays the configuration error. Press Set to restart the configuration process.

The updated values are applied only after all fields pass validation.

## Software Architecture

The application is organized into separate modules so that traffic control, input handling, sensor communication, display operations, and task scheduling can be maintained independently.

```text
TRAFFIC_LIGHT_ASSIG/
│
├── traffic_light_asgmt/
│   ├── Core/
│   │   ├── Inc/
│   │   │   ├── button.h
│   │   │   ├── controller.h
│   │   │   ├── dht20.h
│   │   │   ├── lcd.h
│   │   │   ├── scheduler.h
│   │   │   ├── traffic_light.h
│   │   │   └── main.h
│   │   │
│   │   └── Src/
│   │       ├── main.c
│   │       ├── button.c
│   │       ├── controller.c
│   │       ├── dht20.c
│   │       ├── lcd.c
│   │       ├── scheduler.c
│   │       └── traffic_light.c
│   │
│   ├── Drivers/
│   │   ├── CMSIS/
│   │   └── STM32F1xx_HAL_Driver/
│   │
│   ├── traffic_light.ioc
│   └── STM32F103RBTX_FLASH.ld
│
├── .gitignore
└── README.md
```

### Main Software Modules

| Module | Responsibility |
|---|---|
| `main.c` | Initializes the MCU peripherals and starts the application tasks. |
| `controller.c` | Implements AUTO, MANUAL, and TUNING modes, phase transitions, and configuration validation. |
| `traffic_light.c` | Controls the GPIO outputs for both traffic light sets. |
| `button.c` | Scans buttons, debounces input, and generates press and repeat events. |
| `scheduler.c` | Manages delayed and periodic tasks using a cooperative scheduler. |
| `dht20.c` | Communicates with the DHT20 sensor over I2C and processes temperature and humidity data. |
| `lcd.c` | Initializes the I2C LCD and updates its two display lines. |

## Task Scheduling

The project uses **TIM2** to generate a 10 ms scheduler tick. The timer interrupt only updates the system tick counter; application callbacks are executed in the foreground by the cooperative task dispatcher.

The main periodic tasks are:

| Task | Initial delay | Period |
|---|---:|---:|
| Button scanning | 0 ms | 10 ms |
| DHT20 reading | 100 ms | 1000 ms |
| Traffic controller update | 50 ms after startup | 50 ms |
| LCD refresh | 20 ms after startup | 100 ms |

The traffic controller starts approximately 1.5 seconds after initialization, allowing the display and peripherals to initialize first.

## Development Environment

- **Language:** C
- **IDE:** STM32CubeIDE
- **Configuration tool:** STM32CubeMX
- **Firmware library:** STM32CubeF1 HAL
- **Target MCU:** STM32F103RBTx
- **Communication protocol:** I2C
- **Timer:** TIM2
- **Scheduler tick:** 10 ms

## Getting Started

### 1. Clone the Repository

```bash
git clone https://github.com/dothanhdanhpizzz14022004/TRAFFIC_LIGHT_ASSIG.git
```

### 2. Open the Project

1. Launch STM32CubeIDE.
2. Select **File → Import → Existing Projects into Workspace**.
3. Choose the cloned repository directory.
4. Select the `traffic_light_asgmt` project and finish the import.

### 3. Build the Firmware

1. Connect the STM32 development board using a supported debug/programming probe.
2. Verify the MCU target and the hardware connections.
3. Build the project using **Project → Build Project**.
4. Flash and debug the firmware using the appropriate launch configuration.

### 4. Run the Application

After programming the board, the LCD should display the startup message. The traffic controller begins automatic operation after the initialization delay.

Make sure the LCD, DHT20 sensor, push buttons, and traffic light output circuits are connected to the configured pins and I2C bus.

## Notes

- The repository contains the STM32CubeIDE project and STM32CubeMX configuration. Hardware components and a compatible STM32 development board are required to run the complete system.
- The actual LCD I2C backpack address and wiring must match the firmware configuration.
- The firmware's button inputs are configured without internal pull-up or pull-down resistors; provide suitable external biasing in the hardware circuit.
- Review the board pinout before use, especially if your development board has onboard peripherals connected to any of the pins listed above.

## License

This project uses STM32CubeF1 HAL components distributed under STMicroelectronics' BSD 3-Clause license. Refer to the license notices included with the ST firmware components for their terms.
