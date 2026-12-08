# IoT-Based Smart Parking Management System Using ESP32

Project Overview

The IoT-Based Smart Parking Management System is designed to automate parking-space monitoring and vehicle entry control using Internet of Things (IoT) technology.

The system uses an ESP32 microcontroller as the main controller, along with three IR sensors to detect vehicle occupancy in three parking slots and an additional IR sensor to detect vehicles at the entrance.

Based on parking availability, the ESP32 controls a servo motor to automatically open or close the entrance barrier. A 16×2 I2C LCD displays parking information, while an LDR sensor controls automatic lighting based on surrounding light conditions.

The system also integrates ThingSpeak for cloud-based monitoring and a Telegram bot for parking status updates and notifications.

Objectives

- Automate parking-slot monitoring.
- Reduce manual parking management.
- Control vehicle entry based on parking availability.
- Display real-time parking information.
- Enable remote monitoring through IoT.
- Improve parking management efficiency.

Hardware Components

- ESP32 Development Board
- 3 IR Sensors for parking-slot detection
- 1 IR Sensor for entrance detection
- Servo Motor for automatic gate control
- 16×2 I2C LCD Display
- LDR Sensor for light detection
- LED for automatic lighting
- Buzzer for alert indication
- Power Supply

Software and Technologies

- Arduino IDE 1.8.x
- Embedded C/C++
- Internet of Things (IoT)
- ThingSpeak Cloud Platform
- Telegram Bot API

Working Principle

1. Three IR sensors continuously monitor the occupancy of the parking slots.
2. The ESP32 processes the sensor information and determines the number of available slots.
3. An additional IR sensor detects vehicles approaching the entrance.
4. The servo motor automatically controls the entrance barrier based on parking availability.
5. When all three parking slots are occupied, the entrance gate remains closed and the buzzer provides an alert when a vehicle is detected.
6. The 16×2 I2C LCD displays the parking-slot status.
7. The LDR detects surrounding light conditions and controls the LED automatically.
8. ThingSpeak provides cloud-based parking monitoring, while the Telegram bot sends parking status updates and alerts.

IoT Integration

ThingSpeak:
Used for cloud-based monitoring and recording parking information.

Telegram Bot:
Used to provide parking status updates and notifications.

Applications

- Shopping Malls
- Colleges and Universities
- Hospitals
- Office Buildings
- Public Parking Areas
- Commercial Parking Facilities

Project Features

- Automatic parking-slot detection.
- Intelligent entrance gate control.
- Real-time parking status display.
- Automatic lighting control.
- Cloud-based monitoring.
- Telegram notifications.
- Buzzer alert when parking is full.
- Local parking and gate control functionality without internet connectivity.

Project Details

Project Title: IoT-Based Smart Parking Management System Using ESP32

Domain: IoT and Embedded Systems

Branch: Electronics and Communication Engineering (ECE)

Institution: S.E.A. College of Engineering and Technology

Author: Manohar Reddy T B

Conclusion

The proposed IoT-Based Smart Parking Management System provides an automated approach to parking-space monitoring and vehicle entry control. By integrating ESP32, IR sensors, servo motor control, cloud monitoring and Telegram notifications, the system helps improve parking management, convenience and operational efficiency.
