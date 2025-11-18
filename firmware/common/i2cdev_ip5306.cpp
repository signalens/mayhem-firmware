/*
 * Copyright (C) 2025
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

#include "i2cdev_ip5306.hpp"

namespace {

constexpr uint8_t REG_READ1 = 0x71;
constexpr uint8_t REG_READ8 = 0x78;

constexpr uint8_t READ1_CHARGE_MASK = 0x08;  // Bit 3 indicates charge in progress per IP5306 datasheet.

constexpr uint16_t voltage_lut_mv[] = {
    3300,  // <25 %
    3600,  // 25 %
    3800,  // 50 %
    4000,  // 75 %
    4170,  // 100 %
};

int8_t decode_led_pattern(uint8_t mask) {
    mask &= 0x0F;
    if (mask == 0) {
        return 0;
    }
    for (int8_t idx = 3; idx >= 0; --idx) {
        if (mask & (1u << idx)) {
            return static_cast<int8_t>((idx + 1) * 25);
        }
    }
    return -1;
}

uint8_t led_bits_to_percent(uint8_t raw, bool charging_hint) {
    const uint8_t candidates[] = {
        static_cast<uint8_t>((~raw) & 0x0F),       // Active-low (LED pins sink current).
        static_cast<uint8_t>(raw & 0x0F),          // Active-high fallback.
        static_cast<uint8_t>((~raw >> 4) & 0x0F),  // Charging animation lives in high nibble.
        static_cast<uint8_t>((raw >> 4) & 0x0F)};

    for (auto mask : candidates) {
        const int8_t pct = decode_led_pattern(mask);
        if (pct >= 0) {
            return static_cast<uint8_t>(pct);
        }
    }

    return charging_hint ? 100 : 0;
}

uint16_t estimate_voltage(uint8_t percent) {
    if (percent >= 100) return voltage_lut_mv[4];
    if (percent >= 75) return voltage_lut_mv[3];
    if (percent >= 50) return voltage_lut_mv[2];
    if (percent >= 25) return voltage_lut_mv[1];
    return voltage_lut_mv[0];
}

}  // namespace

namespace i2cdev {

bool I2cDev_IP5306::init(uint8_t addr_) {
    if (addr_ != I2CDEV_IP5306_ADDR_1) return false;
    addr = addr_;
    model = I2CDEVMDL_IP5306;
    query_interval = BATTERY_WIDGET_REFRESH_INTERVAL;
    return detect();
}

void I2cDev_IP5306::update() {
    uint8_t valid_mask = 0;
    uint8_t percent = 0;
    uint16_t voltage_mv = 0;
    bool charging = false;

    if (!decode_sample(valid_mask, percent, voltage_mv, charging)) {
        return;
    }

    BatteryStateMessage msg{
        valid_mask,
        percent,
        charging,
        voltage_mv};
    EventDispatcher::send_message(msg);
}

bool I2cDev_IP5306::getBatteryInfo(uint8_t& valid_mask, uint8_t& percent, uint16_t& voltage_mv, int32_t& current_ma) {
    bool charging = false;
    if (!decode_sample(valid_mask, percent, voltage_mv, charging)) {
        return false;
    }

    current_ma = charging ? 50 : -50;  // Coarse hint so UI can label charging state.
    return true;
}

bool I2cDev_IP5306::detect() {
    uint8_t dummy = 0;
    return read_register(REG_READ8, dummy);
}

bool I2cDev_IP5306::read_register(uint8_t reg, uint8_t& value) {
    return i2c_read(&reg, 1, &value, 1);
}

bool I2cDev_IP5306::decode_sample(uint8_t& valid_mask, uint8_t& percent, uint16_t& voltage_mv, bool& charging) {
    uint8_t status = 0;
    charging = read_register(REG_READ1, status) && ((status & READ1_CHARGE_MASK) != 0);

    uint8_t raw_level = 0;
    if (!read_register(REG_READ8, raw_level)) {
        return false;
    }

    percent = led_bits_to_percent(raw_level, charging);
    voltage_mv = estimate_voltage(percent);

    valid_mask = battery::BatteryManagement::BATT_VALID_VOLTAGE | battery::BatteryManagement::BATT_VALID_PERCENT;
    return true;
}

} /* namespace i2cdev */
