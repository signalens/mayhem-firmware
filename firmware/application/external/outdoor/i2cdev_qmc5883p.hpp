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

#ifndef __I2CDEV_QMC5883P_H__
#define __I2CDEV_QMC5883P_H__

#include <cstdint>
#include "i2c_pp.hpp"

namespace ui::external_app::outdoor {

// QMC5883P I2C Address
// Standard QMC5883L address is 0x0D (7-bit)
// Some variants may use 0x1C
#define QMC5883P_ADDR 0x0D
#define QMC5883P_ADDR_ALT 0x1C

// QMC5883P Register defines
#define QMC5883P_REG_XOUT_L 0x00    //!< X-axis data low byte
#define QMC5883P_REG_XOUT_H 0x01    //!< X-axis data high byte
#define QMC5883P_REG_YOUT_L 0x02    //!< Y-axis data low byte
#define QMC5883P_REG_YOUT_H 0x03    //!< Y-axis data high byte
#define QMC5883P_REG_ZOUT_L 0x04    //!< Z-axis data low byte
#define QMC5883P_REG_ZOUT_H 0x05    //!< Z-axis data high byte
#define QMC5883P_REG_STATUS 0x06    //!< Status register
#define QMC5883P_REG_TEMP_L 0x07    //!< Temperature data low byte
#define QMC5883P_REG_TEMP_H 0x08    //!< Temperature data high byte
#define QMC5883P_REG_CTRL1 0x09     //!< Control register 1
#define QMC5883P_REG_CTRL2 0x0A     //!< Control register 2
#define QMC5883P_REG_SET_RESET 0x0B //!< SET/RESET period register
#define QMC5883P_REG_CHIP_ID 0x0D   //!< Chip ID register

// Control register 1 bit defines
#define QMC5883P_MODE_STANDBY 0x00
#define QMC5883P_MODE_CONTINUOUS 0x01
#define QMC5883P_ODR_10HZ 0x00
#define QMC5883P_ODR_50HZ 0x04
#define QMC5883P_ODR_100HZ 0x08
#define QMC5883P_ODR_200HZ 0x0C
#define QMC5883P_RNG_2G 0x00
#define QMC5883P_RNG_8G 0x10
#define QMC5883P_OSR_512 0x00
#define QMC5883P_OSR_256 0x40
#define QMC5883P_OSR_128 0x80
#define QMC5883P_OSR_64 0xC0

// Status register bits
#define QMC5883P_STATUS_DRDY 0x01  //!< Data ready
#define QMC5883P_STATUS_OVL 0x02   //!< Overflow flag
#define QMC5883P_STATUS_DOR 0x04   //!< Data skipped for reading

// Expected chip ID
#define QMC5883P_CHIP_ID 0xFF

class QMC5883P {
   public:
    QMC5883P(I2C& i2c_bus);

    bool init();
    bool is_detected() const { return detected_; }

    // Get last chip ID read for debugging
    uint8_t get_chip_id() const { return last_chip_id_; }

    // Get the detected I2C address
    uint8_t get_detected_addr() const { return addr_; }

    // Get diagnostic code for debugging
    // 0x00=not init, 0x01=scan fail, 0x02=chipid fail, 0x03=config fail, 0xFF=success
    uint8_t get_diag_code() const { return diag_code_; }

    // Test raw I2C communication
    bool test_i2c_comm();

    // Scan for device at different addresses
    uint8_t scan_for_device();

    // Read current heading (0-359 degrees)
    uint16_t read_heading();

    // Check if data is ready
    bool data_ready();

   private:
    I2C& i2c_;
    bool detected_ = false;
    uint8_t last_chip_id_ = 0;
    uint8_t addr_ = QMC5883P_ADDR;  // Store the actual working address
    uint8_t diag_code_ = 0x00;      // Diagnostic code for debugging

    void configure();

    // I2C helper functions
    bool write_register(uint8_t reg, uint8_t value);
    uint8_t read_register(uint8_t reg);
    int16_t read_axis(uint8_t reg_low);
};

}  // namespace ui::external_app::outdoor

#endif  // __I2CDEV_QMC5883P_H__
