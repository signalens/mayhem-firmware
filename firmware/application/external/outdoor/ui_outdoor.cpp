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

#include "ui_outdoor.hpp"
#include "portapack.hpp"
#include "string_format.hpp"
#include "i2cdevmanager.hpp"
#include "event_m0.hpp"
#include <cmath>

using namespace portapack;

namespace ui::external_app::outdoor {

OutdoorView::OutdoorView(NavigationView& nav)
    : nav_(nav) {
    add_children({&labels,
                  &text_heading,
                  &text_direction,
                  &text_compass_status,
                  &text_temp_c,
                  &text_pressure_hpa,
                  &text_altitude,
                  &text_bmp280_status,
                  &button_exit});

    // Setup button
    button_exit.on_select = [&nav](Button&) {
        nav.pop();
    };

    // Quick check of common I2C addresses only
    std::string scan_result = "Scan:";
    uint8_t test_addrs[] = {0x0D, 0x1E, 0x36, 0x76, 0x77};
    uint8_t found_count = 0;

    for (uint8_t i = 0; i < 5; i++) {
        if (portapack::i2c0.probe(test_addrs[i], 50)) {
            scan_result += to_string_hex(test_addrs[i], 2);
            scan_result += " ";
            found_count++;
        }
    }

    if (found_count == 0) {
        scan_result = "Scan:NONE";
    }

    // Enable I2C device scanning for BMP280
    i2cdev::I2CDevManager::set_autoscan_interval(2);

    // Initialize QMC5883P compass sensor
    uint8_t chip_id = 0;
    uint8_t detected_addr = 0;
    uint8_t diag_code = 0;
    if (qmc5883p_.init()) {
        // Show chip ID and address for debugging
        chip_id = qmc5883p_.get_chip_id();
        detected_addr = qmc5883p_.get_detected_addr();
        text_compass_status.set("OK @" + to_string_hex(detected_addr, 2) +
                                " ID:" + to_string_hex(chip_id, 2));
    } else {
        // Show scan result + diagnostic
        chip_id = qmc5883p_.get_chip_id();
        detected_addr = qmc5883p_.get_detected_addr();
        diag_code = qmc5883p_.get_diag_code();

        // Show what we found on bus
        text_compass_status.set(scan_result);
        text_heading.set("Err:" + to_string_hex(diag_code, 2));
        text_direction.set("@" + to_string_hex(detected_addr, 2) +
                          " ID:" + to_string_hex(chip_id, 2));
    }

    // Set up periodic compass polling
    signal_token_tick_second = rtc_time::signal_tick_second += [this]() {
        this->on_tick_second();
    };
}

OutdoorView::~OutdoorView() {
    // Unregister timer callback to prevent crash
    rtc_time::signal_tick_second -= signal_token_tick_second;

    // Restore default scan interval
    i2cdev::I2CDevManager::set_autoscan_interval(0);
}

void OutdoorView::focus() {
    button_exit.focus();
}

void OutdoorView::on_orientation(const OrientationDataMessage* msg) {
    if (msg->angle < 400) {  // Valid heading data
        heading_ = msg->angle;

        if (!compass_detected_) {
            compass_detected_ = true;
        }

        update_compass_display();
    }
}

void OutdoorView::on_environment(const EnvironmentDataMessage* msg) {
    temperature_ = msg->temperature;
    pressure_ = msg->pressure;

    if (!bmp280_detected_) {
        bmp280_detected_ = true;
    }

    update_environment_display();
}

void OutdoorView::update_compass_display() {
    if (heading_ < 400) {
        // Display heading
        text_heading.set(to_string_dec_uint(heading_) + " deg");

        // Display cardinal direction
        text_direction.set(get_direction(heading_));

        // Update status
        text_compass_status.set("QMC5883P OK");
    }
}

void OutdoorView::update_environment_display() {
    // Temperature in Celsius only
    text_temp_c.set(to_string_decimal(temperature_, 1) + " \xB0C");

    // Pressure in hPa only
    text_pressure_hpa.set(to_string_decimal(pressure_, 1) + " hPa");

    // Calculate and display altitude in meters only
    float altitude = calculate_altitude(pressure_);
    text_altitude.set(to_string_dec_int((int)altitude) + " m");

    // Update status
    text_bmp280_status.set("BMP280 OK");
}

const char* OutdoorView::get_direction(uint16_t heading) {
    // Convert heading to 16-point compass
    const char* directions[] = {
        "N", "NNE", "NE", "ENE",
        "E", "ESE", "SE", "SSE",
        "S", "SSW", "SW", "WSW",
        "W", "WNW", "NW", "NNW"};

    int index = (int)((heading + 11.25f) / 22.5f) % 16;
    return directions[index];
}

float OutdoorView::calculate_altitude(float pressure_hpa) {
    if (pressure_hpa <= 0) return 0;

    float ratio = pressure_hpa / ref_pressure_;
    float altitude = 44330.0f * (1.0f - std::pow(ratio, 0.1903f));
    return altitude;
}

void OutdoorView::on_tick_second() {
    // Poll compass sensor every second
    poll_compass();
}

void OutdoorView::poll_compass() {
    static uint8_t poll_count = 0;

    if (!qmc5883p_.is_detected()) {
        // Don't overwrite the diagnostic message from init - just return
        // The init already set a detailed error message
        return;
    }

    // Check if data is ready
    if (!qmc5883p_.data_ready()) {
        // Show poll count to debug timing
        poll_count++;
        text_compass_status.set("Wait:" + to_string_dec_uint(poll_count));
        return;
    }

    // Read heading
    uint16_t new_heading = qmc5883p_.read_heading();

    if (new_heading < 400) {
        heading_ = new_heading;
        poll_count = 0;  // Reset counter

        if (!compass_detected_) {
            compass_detected_ = true;
        }

        update_compass_display();
    } else {
        text_compass_status.set("Bad reading");
    }
}

}  // namespace ui::external_app::outdoor
