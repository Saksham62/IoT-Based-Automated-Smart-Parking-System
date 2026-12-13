# IoT-Based Automated Smart Parking System

An ESP32-based IoT Smart Parking System that automates vehicle entry and exit, monitors parking space availability, authenticates vehicles using RFID, calculates parking fees, and provides real-time monitoring through cloud platforms.

## Overview

The **IoT-Based Automated Smart Parking System** is designed to make conventional parking management more efficient, organized, and secure.

The system uses IR sensors to monitor individual parking slots, RFID readers to authenticate vehicles, and servo motors to operate entry and exit barriers automatically. An OLED display provides local system information, while Blynk and ThingSpeak enable remote monitoring and data visualization.

The project combines embedded systems, sensor interfacing, automation, and IoT-based cloud communication into a single integrated parking management solution.

## Key Features

- **Automated Parking Detection:** Four IR sensors continuously monitor parking slot occupancy.
- **RFID-Based Authentication:** Separate RFID readers handle vehicle entry and exit.
- **Automatic Barrier Control:** Servo motors operate entry and exit barriers.
- **Parking Fee Calculation:** Calculates parking charges based on vehicle parking duration.
- **Real-Time Slot Monitoring:** Displays the availability of all four parking slots.
- **OLED Display:** Shows parking status, access information, entry confirmation, and exit summaries.
- **Cloud Connectivity:** Sends parking data to Blynk and ThingSpeak.
- **Unauthorized Vehicle Detection:** Identifies unauthorized parking activity and triggers alerts.
- **Audio-Visual Alerts:** Buzzer and LED indicators provide status and warning notifications.
- **Daily Statistics:** Tracks daily vehicle entries and parking revenue.

## Hardware Components

| Component | Purpose |
|---|---|
| ESP32 | Main microcontroller and Wi-Fi connectivity |
| IR Sensors (4) | Detect vehicle presence in parking slots |
| RC522 RFID Readers (2) | Vehicle authentication at entry and exit |
| RFID Cards/Tags | Identify authorized vehicles |
| Servo Motors (2) | Operate entry and exit barriers |
| DS3231 RTC Module | Maintain date and time |
| 128×64 OLED Display | Display parking information |
| Buzzer | Audio alerts |
| Red and Green LEDs | Visual status indicators |
| Power Supply | Power the electronic components |

## Software & Technologies

- **Programming Language:** C/C++ (Arduino)
- **Development Environment:** Arduino IDE
- **Microcontroller Platform:** ESP32
- **IoT Platform:** Blynk IoT
- **Cloud Data Platform:** ThingSpeak
- **Communication:** Wi-Fi, SPI, I2C
- **Libraries:** 
  - WiFi.h
  - SPI.h
  - Wire.h
  - MFRC522.h
  - RTClib.h
  - ESP32Servo.h
  - Adafruit_SSD1306.h
  - ThingSpeak.h
  - BlynkSimpleEsp32.h

## System Architecture

The system is divided into five major functional modules:

1. **Vehicle Detection Module:** IR sensors detect whether individual parking slots are occupied or available.
2. **Authentication Module:** RFID readers verify vehicle credentials before granting entry or processing exit.
3. **Barrier Automation Module:** Servo motors automatically open and close the corresponding barriers.
4. **Display and Alert Module:** OLED, LEDs, and buzzer provide real-time feedback and unauthorized parking alerts.
5. **IoT Monitoring Module:** ESP32 communicates with Blynk and ThingSpeak to update parking statistics and slot availability.

## Working Principle

### 1. System Initialization
The ESP32 initializes the sensors, RFID readers, RTC module, OLED display, and servo motors. It then establishes Wi-Fi connectivity and connects to the cloud platforms.

### 2. Vehicle Entry
- A vehicle approaches the entry gate.
- The driver scans an RFID card.
- The system checks whether the RFID UID is authorized.
- It verifies parking availability.
- If authentication is successful and a slot is available, the entry barrier opens.
- The system records the vehicle's entry time and monitors the parking slot assignment.

### 3. Parking Slot Monitoring
- Four IR sensors continuously monitor the four parking slots.
- The ESP32 updates the occupancy status.
- Available and occupied slots are displayed on the OLED.
- Unauthorized parking activity triggers an audio-visual alert.

### 4. Vehicle Exit
- The driver scans the RFID card at the exit gate.
- The system retrieves the corresponding vehicle entry record.
- The parking duration is calculated using the RTC module.
- The parking fee is calculated based on the configured hourly rate.
- The exit summary is displayed on the OLED.
- The exit barrier opens automatically.

### 5. Cloud Monitoring
The ESP32 periodically sends parking information to:
- **Blynk:** Slot status, available slots, daily income, vehicle information, and exit fee.
- **ThingSpeak:** Individual slot occupancy, daily income, and total vehicles.

## Blynk Dashboard Configuration

The firmware uses the following virtual pin assignments:

| Virtual Pin | Function |
|---|---|
| V0–V3 | Parking slot status |
| V4 | Available parking slots |
| V5 | Daily parking income |
| V6 | Last entered RFID UID |
| V7 | Last calculated exit fee |
| V8 | Manual entry barrier control |
| V9 | Manual exit barrier control |
| V10 | Total vehicles today |

## ThingSpeak Channel Configuration

The following fields are used for cloud data logging:

| Field | Data |
|---|---|
| Field 1 | Parking Slot 1 Status |
| Field 2 | Parking Slot 2 Status |
| Field 3 | Parking Slot 3 Status |
| Field 4 | Parking Slot 4 Status |
| Field 5 | Daily Parking Income |
| Field 6 | Total Vehicles Today |

## Pin Configuration

The following GPIO assignments are defined in the current firmware:

| Component | ESP32 GPIO |
|---|---|
| IR Sensor 1 | GPIO 14 |
| IR Sensor 2 | GPIO 4 |
| IR Sensor 3 | GPIO 17 |
| IR Sensor 4 | GPIO 16 |
| Entry RFID SS | GPIO 5 |
| Exit RFID SS | GPIO 13 |
| RFID Reset | GPIO 27 |
| Entry Servo | GPIO 25 |
| Exit Servo | GPIO 26 |
| Buzzer | GPIO 12 |
| Green LED | GPIO 32 |
| Red LED | GPIO 33 |

The RFID readers share the ESP32 SPI interface. The RTC and OLED use the I2C interface.

Refer to your physical circuit connections when assembling the hardware.

## Installation & Setup

### Prerequisites

1. Install the [Arduino IDE](https://www.arduino.cc/en/software).
2. Install ESP32 board support through the Arduino Boards Manager.
3. Install the required libraries listed in the Software & Technologies section.
4. Create accounts and configure your Blynk and ThingSpeak projects.

### Clone the Repository

```bash
git clone https://github.com/Saksham62/IoT-Based-Automated-Smart-Parking-System.git
```

Navigate to the project directory:

```bash
cd IoT-Based-Automated-Smart-Parking-System
```

### Configure Credentials

Open `FINAL_CODE.ino` and configure the following parameters:

- Wi-Fi SSID and password
- Blynk Template ID
- Blynk Template Name
- Blynk Authentication Token
- ThingSpeak Channel ID
- ThingSpeak Write API Key
- Authorized RFID card UIDs

**Important:** Keep your Wi-Fi password and API credentials private. Do not commit actual credentials to a public repository. Use placeholders or a separate secrets configuration file.

### Upload the Firmware

1. Connect the ESP32 to your computer.
2. Open `FINAL_CODE.ino` in Arduino IDE.
3. Select the appropriate ESP32 board and COM port.
4. Verify the pin connections and cloud credentials.
5. Upload the firmware.
6. Open the Serial Monitor at 115200 baud to check initialization and connectivity.

## Parking Fee Calculation

The firmware calculates parking charges using the recorded entry and exit timestamps.

The current configuration uses:
- Base hourly rate: ₹20
- Minimum chargeable duration: 1 hour
- Additional billing intervals: 30 minutes

The fee is rounded up to the next half-hour interval after applying the minimum duration.

## Project Demonstration

Watch the complete working demonstration of the robotic arm:

[**▶ Watch Project Demonstration**](https://drive.google.com/file/d/1bwqR6SRub9Mc3XWPAelhyuWbkep6dK4U/view?usp=drive_link)

## Future Improvements

- Mobile-based parking slot reservation.
- Dynamic parking fee management.
- Online payment gateway integration.
- Database-based vehicle and transaction management.
- Real-time notifications and parking analytics.
- Support for a larger number of parking slots.
- Improved authentication and access control.

## Repository Structure

```text
IoT-Based-Automated-Smart-Parking-System/
│
├── FINAL_CODE.ino
└── README.md
```

## Learning Outcomes

Through this project, I explored and implemented:

- ESP32-based embedded system development.
- Interfacing multiple sensors and electronic modules.
- RFID communication and authentication.
- Real-time hardware automation using servo motors.
- SPI and I2C communication protocols.
- IoT connectivity and cloud data integration.
- Sensor-based monitoring and alert mechanisms.

## Author

**Saksham**

Electronics and Communication Engineering Student

GitHub: [@Saksham62](https://github.com/Saksham62)

---

*This project was developed as an exploration of IoT, embedded systems, and smart automation for intelligent parking management.*
