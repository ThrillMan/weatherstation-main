# Weather station
## Context
The Internet of Things (IoT) has transformed how physical environments are observed and controlled, enabling real-time data collection through interconnected devices. Environmental monitoring is a particularly relevant application, leveraging low-cost sensors to measure parameters such as temperature, humidity and pressure with increasing precision.

This project sits at the intersection of embedded systems, networking and cybersecurity. It proposes the implementation of a weather station built around two widely adopted platforms: the ESP32 microcontroller and the Raspberry Pi single-board computer.

The ESP32 acts as the sensing node, gathering environmental measurements and transmitting them over Wi-Fi. The Raspberry Pi acts as the local edge server, receiving, storing and exposing the data through a web interface accessible on the local network.
