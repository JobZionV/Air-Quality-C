# Air Quality Pico Project

Hey there! Welcome to my Air Quality monitoring project for the Raspberry Pi Pico W.

This isn't exactly a polished enterprise-grade, perfectly documented product, just a fun project I've been hacking on. Originally, I wrote this in MicroPython, but I decided to port it over to C. Why? Mostly to force myself to learn C properly and get a deeper understanding of how microcontrollers actually work under the hood.

## The Setup (and the struggle)

Instead of going the standard route with the official Pico SDK and CMake (which probably would have been easier), I decided to use the **Keil IDE**. Specifically, I'm using Keil version **5.43a**.

The secret sauce,or rather, the source of my headaches, is the pack I used: **CMSIS RP2XXX_DFP@0.9.5**.

Here's the thing: that pack is pretty old. It's stuck on **Pico SDK 1.5.1**, while the rest of the world has moved on to version 2.2.0. This was a bit of a nightmare because all the current documentation online assumes you're on the new stuff. I spent way too much time digging up older documentation just to figure out why things weren't compiling or behaving correctly. So if you see something that looks "deprecated" or "old school" in the code, that's why!

It also didn't help that I just couldn't get *any* output via usb for debugging. I tried so many flags, and so many header files, but none of it seemed to work at all. Output via uart was an option, and I had implemented it at some point, but I didn't have any hardware to decode it. So, my only option, was first using LEDs to check that the program is running. This was done by using 3 LEDs - One of these was the onboard LED, which was used to check network activity. The second LED, connected to GPIO pin 2, was used to check whether the CPU was actually running or not. It runs, basically what I understand, an interrupt based small subroutine that flashes on and off to indicate that the program is executing. The third LED, connected to GPIO pin 3, was just used to indicate that the program was waiting for a sensor to heat up, and was just supplying power to that sensor. The second way I got output, was through the HTTP server. This was the first thing I built, just so that I could get output from the sensors. It's not a perfect server, but works just fine to get the output I need in a perfectly usable JSON format.

## How to Run This

Since this is a Keil project:

1. Connect all the pins as given in the uploaded picture of the circuit diagram. (Yeah it's hand drawn for now... Maybe I'll get it done in CAD at some point)
2. Open the `Air_quality_pico.uvprojx` file in Keil IDE.
3. Build the project.
4. Flash the resulting binary to your Pico.
5. Or, if you just want to run it as-is, I've included the `Air_quality_pico.uf2` file which you can just drag and drop onto your Pico.

## The Code

I've split the logic into a few files to keep things somewhat sane:

*   **`main.c`**: It handles the setup and the main loop that coordinates everything.
*   **`sensors.c`**: Handles reading data from the sensors (MQ7, MQ2, SDS011, ACD10, BMP180).
*   **`network.c`**: Handles the Wi-Fi connection and pushing the data over to the server via HTTP.

## Hardware
This code reads from a bunch of air quality sensors (like the BMP180 for pressure/temp, and others for particulate matter and gases) and sends the data to a server.

Enjoy looking through my learning journey!
