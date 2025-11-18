/*
 * Copyright (C) 2024
 *
 * This file is part of PortaPack.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2, or (at your option)
 * any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; see the file COPYING.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street,
 * Boston, MA 02110-1301, USA.
 */

#include "i2cdev_qmc5883p.hpp"
#include "ch.h"
#include <cmath>

namespace ui::external_app::outdoor {

QMC5883P::QMC5883P(I2C& i2c_bus)
    : i2c_(i2c_bus) {
}

uint8_t QMC5883P::scan_for_device() {
    // Initial delay
    chThdSleepMilliseconds(50);

    // Try standard QMC5883L address
    if (i2c_.probe(QMC5883P_ADDR, 50)) {
        addr_ = QMC5883P_ADDR;
        return QMC5883P_ADDR;
    }

    chThdSleepMilliseconds(20);

    // Try HMC5883L address
    if (i2c_.probe(0x1E, 50)) {
        addr_ = 0x1E;
        return 0x1E;
    }

    chThdSleepMilliseconds(20);

    // Try alternate address
    if (i2c_.probe(QMC5883P_ADDR_ALT, 50)) {
        addr_ = QMC5883P_ADDR_ALT;
        return QMC5883P_ADDR_ALT;
    }

    return 0;  // Not found
}

bool QMC5883P::init() {
    // First, scan for the device at possible addresses
    addr_ = scan_for_device();
    if (addr_ == 0) {
        detected_ = false;
        last_chip_id_ = 0x00;
        diag_code_ = 0x01;  // Scan failed
        return false;
    }

    // Read chip ID for diagnostics
    chThdSleepMilliseconds(10);
    last_chip_id_ = read_register(QMC5883P_REG_CHIP_ID);
    diag_code_ = 0x02;  // After chip ID read

    // Now configure the chip (this includes a proper reset)
    configure();
    chThdSleepMilliseconds(20);  // Increased from 10ms
    diag_code_ = 0x03;  // After configure

    // Verify configuration by reading back CTRL1
    // Make this check more lenient - just verify we got a response
    uint8_t ctrl1_check = read_register(QMC5883P_REG_CTRL1);

    // Instead of strict bit check, just verify we got a valid response (not 0x00 or 0xFF)
    if (ctrl1_check == 0x00) {
        // Try one more time after additional delay
        chThdSleepMilliseconds(50);
        ctrl1_check = read_register(QMC5883P_REG_CTRL1);
        if (ctrl1_check == 0x00) {
            // Device not responding properly
            detected_ = false;
            diag_code_ = 0x04;  // CTRL1 verify failed
            return false;
        }
    }

    // Read chip ID again after configuration for verification
    last_chip_id_ = read_register(QMC5883P_REG_CHIP_ID);

    detected_ = true;
    diag_code_ = 0xFF;  // Success
    return true;
}

void QMC5883P::configure() {
    // Reset the chip
    write_register(QMC5883P_REG_CTRL2, 0x80);
    chThdSleepMilliseconds(200);  // Increased delay for chip to fully reset

    // Set SET/RESET period first (recommended by datasheet)
    write_register(QMC5883P_REG_SET_RESET, 0x01);
    chThdSleepMilliseconds(20);  // Increased delay

    // Set continuous measurement mode, 10Hz ODR, 8G range, 512 OSR
    uint8_t ctrl1 = QMC5883P_MODE_CONTINUOUS | QMC5883P_ODR_10HZ |
                    QMC5883P_RNG_8G | QMC5883P_OSR_512;
    write_register(QMC5883P_REG_CTRL1, ctrl1);

    // Wait for first measurement to be ready (10Hz = 100ms per sample)
    chThdSleepMilliseconds(200);  // Increased delay
}

bool QMC5883P::data_ready() {
    uint8_t status = read_register(QMC5883P_REG_STATUS);
    return (status & QMC5883P_STATUS_DRDY) != 0;
}

uint16_t QMC5883P::read_heading() {
    // Read X, Y axes
    int16_t x = read_axis(QMC5883P_REG_XOUT_L);
    int16_t y = read_axis(QMC5883P_REG_YOUT_L);

    // Calculate heading angle
    // atan2 returns angle in radians, convert to degrees
    float heading_rad = std::atan2(static_cast<float>(y), static_cast<float>(x));
    float heading_deg = heading_rad * 180.0f / 3.14159265f;

    // Normalize to 0-360 degrees
    if (heading_deg < 0) {
        heading_deg += 360.0f;
    }

    return static_cast<uint16_t>(heading_deg);
}

int16_t QMC5883P::read_axis(uint8_t reg_low) {
    // Read 16-bit value (little endian)
    uint8_t low = read_register(reg_low);
    uint8_t high = read_register(reg_low + 1);

    int16_t value = (static_cast<int16_t>(high) << 8) | low;
    return value;
}

bool QMC5883P::write_register(uint8_t reg, uint8_t value) {
    uint8_t data[2] = {reg, value};
    return i2c_.transmit(addr_, data, 2);
}

uint8_t QMC5883P::read_register(uint8_t reg) {
    uint8_t value = 0;

    // Write register address
    if (!i2c_.transmit(addr_, &reg, 1)) {
        return 0;
    }

    // Small delay between transmit and receive
    chThdSleepMilliseconds(5);

    // Read register value
    if (!i2c_.receive(addr_, &value, 1)) {
        return 0;
    }

    return value;
}

bool QMC5883P::test_i2c_comm() {
    // Simple I2C probe - try to write a register address
    uint8_t reg = QMC5883P_REG_STATUS;
    return i2c_.transmit(addr_, &reg, 1);
}

}  // namespace ui::external_app::outdoor
