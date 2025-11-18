# Repository Guidelines

## Project Structure & Module Organization
The firmware lives under `firmware/` with `application/`, `baseband/`, `common/`, and `graphics/` providing the STM32/HackRF runtime, while `bootstrap/` and `standalone/` cover bootloader and helper tools. Tests reside in `firmware/test/{application,baseband}` and are driven by Doctest harnesses declared in `firmware/test/include`. Hardware assets and CAD live in `hardware/`, and end-user flashing collateral (boot images, SD card layouts) sits in `flashing/` and `sdcard/`. Generated artifacts and out-of-tree builds should stay inside `build/`, which is already gitignored. Sync the `hackrf/` submodule (`git submodule update --init --recursive`) before building.

## Hardware schemetic
Targeted hardware version is portapack s1, the complete schematic is in hardware/portapack_s1/overall_schematic.pdf

## Target task - fully based on portapack_s1
1. [Pending] Show battery status in the upper status bar 
2. [Pending] In firmware/application/external/outdoor compass using QMC5883P is not working as expected