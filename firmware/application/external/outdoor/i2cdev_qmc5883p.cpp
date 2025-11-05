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

bool QMC5883P::init() {
    // Try to read chip ID to verify device presence
    last_chip_id_ = read_register(QMC5883P_REG_CHIP_ID);

    // QMC5883P chip ID should be 0xFF, but some variants return different values
    // Accept any non-zero response as the sensor being present
    if (last_chip_id_ != 0x00) {
        detected_ = true;
    } else {
        // Try one more time with a small delay
        chThdSleepMilliseconds(5);
        last_chip_id_ = read_register(QMC5883P_REG_CHIP_ID);
        if (last_chip_id_ != 0x00) {
            detected_ = true;
        } else {
            // Sensor not responding - could be not connected or wrong I2C address
            return false;
        }
    }

    if (detected_) {
        configure();

        // Verify configuration by reading back CTRL1
        uint8_t ctrl1_check = read_register(QMC5883P_REG_CTRL1);
        if ((ctrl1_check & 0x01) == 0) {
            // Not in continuous mode - configuration write failed
            detected_ = false;
            return false;
        }
    }

    return detected_;
}

void QMC5883P::configure() {
    // Reset the chip
    write_register(QMC5883P_REG_CTRL2, 0x80);
    chThdSleepMilliseconds(50);  // Increased from 10ms to 50ms

    // Set continuous measurement mode, 10Hz ODR, 8G range, 512 OSR
    uint8_t ctrl1 = QMC5883P_MODE_CONTINUOUS | QMC5883P_ODR_10HZ |
                    QMC5883P_RNG_8G | QMC5883P_OSR_512;
    write_register(QMC5883P_REG_CTRL1, ctrl1);

    // Set SET/RESET period (recommended)
    write_register(QMC5883P_REG_SET_RESET, 0x01);

    // Wait for first measurement to be ready (10Hz = 100ms per sample)
    chThdSleepMilliseconds(150);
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
    return i2c_.transmit(QMC5883P_ADDR, data, 2);
}

uint8_t QMC5883P::read_register(uint8_t reg) {
    uint8_t value = 0;

    // Write register address
    if (!i2c_.transmit(QMC5883P_ADDR, &reg, 1)) {
        return 0;
    }

    // Read register value
    if (!i2c_.receive(QMC5883P_ADDR, &value, 1)) {
        return 0;
    }

    return value;
}

}  // namespace ui::external_app::outdoor
