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
                  &text_temp_f,
                  &text_pressure_hpa,
                  &text_pressure_inhg,
                  &text_altitude,
                  &text_bmp280_status,
                  &button_reset,
                  &button_exit});

    // Setup buttons
    button_exit.on_select = [&nav](Button&) {
        nav.pop();
    };

    button_reset.on_select = [this](Button&) {
        reset_minmax();
        history_index_ = 0;
        for (size_t i = 0; i < HISTORY_SIZE; i++) {
            pressure_history_[i] = 0;
        }
        set_dirty();
    };

    // Initialize QMC5883P compass sensor
    qmc5883p_.init();

    // Enable I2C device scanning for BMP280
    i2cdev::I2CDevManager::set_autoscan_interval(2);

    // Set up periodic compass polling
    signal_token_tick_second = rtc_time::signal_tick_second += [this]() {
        this->on_tick_second();
    };
}

OutdoorView::~OutdoorView() {
    // Restore default scan interval
    i2cdev::I2CDevManager::set_autoscan_interval(0);
}

void OutdoorView::focus() {
    button_exit.focus();
}

void OutdoorView::paint(Painter& painter) {
    // Draw compass rose
    draw_compass_rose(painter, heading_);

    // Draw pressure graph
    draw_pressure_graph(painter);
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

    // Update min/max
    if (temperature_ < temp_min_) temp_min_ = temperature_;
    if (temperature_ > temp_max_) temp_max_ = temperature_;
    if (pressure_ < pressure_min_) pressure_min_ = pressure_;
    if (pressure_ > pressure_max_) pressure_max_ = pressure_;

    // Add to history
    add_pressure_history(pressure_);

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

    set_dirty();  // Trigger compass rose redraw
}

void OutdoorView::update_environment_display() {
    // Temperature in Celsius
    text_temp_c.set(to_string_decimal(temperature_, 1) + " \xB0C");

    // Temperature in Fahrenheit
    float temp_f = (temperature_ * 9.0f / 5.0f) + 32.0f;
    text_temp_f.set(to_string_decimal(temp_f, 1) + " \xB0F");

    // Pressure in hPa
    text_pressure_hpa.set(to_string_decimal(pressure_, 1) + " hPa");

    // Pressure in inHg
    float pressure_inhg = pressure_ * 0.02953f;
    text_pressure_inhg.set(to_string_decimal(pressure_inhg, 2) + " inHg");

    // Calculate and display altitude
    float altitude = calculate_altitude(pressure_);
    text_altitude.set(to_string_dec_int((int)altitude) + " m (" +
                     to_string_dec_int((int)(altitude * 3.28084f)) + " ft)");

    // Update status
    text_bmp280_status.set("BMP280 OK");

    set_dirty();  // Trigger graph redraw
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

void OutdoorView::add_pressure_history(float pressure) {
    pressure_history_[history_index_] = pressure;
    history_index_ = (history_index_ + 1) % HISTORY_SIZE;
}

void OutdoorView::draw_compass_rose(Painter& painter, uint16_t heading) {
    // Compass rose area (right side of screen)
    constexpr int cx = 190;  // Center X
    constexpr int cy = 40;   // Center Y
    constexpr int radius = 30;

    // Draw outer circle using rectangles (approximation with octagon)
    auto fg_light = Theme::getInstance()->fg_light->foreground;
    auto fg_medium = Theme::getInstance()->fg_medium->foreground;

    // Draw circle approximation with 8 segments
    for (int angle = 0; angle < 360; angle += 5) {
        float rad = angle * 3.14159265f / 180.0f;
        int x = cx + (int)(radius * std::cos(rad));
        int y = cy + (int)(radius * std::sin(rad));
        painter.fill_rectangle({x, y, 1, 1}, fg_light);

        // Inner circle
        int x2 = cx + (int)((radius - 2) * std::cos(rad));
        int y2 = cy + (int)((radius - 2) * std::sin(rad));
        painter.fill_rectangle({x2, y2, 1, 1}, fg_medium);
    }

    // Draw cardinal directions
    auto style_white = *Theme::getInstance()->fg_light;
    // N
    painter.draw_string({cx - 4, cy - radius - 10}, style_white, "N");
    // S
    painter.draw_string({cx - 4, cy + radius + 2}, style_white, "S");
    // E
    painter.draw_string({cx + radius + 2, cy - 4}, style_white, "E");
    // W
    painter.draw_string({cx - radius - 10, cy - 4}, style_white, "W");

    if (heading < 400) {
        // Draw heading needle (pointing to magnetic north)
        float angle_rad = (heading - 90.0f) * 3.14159265f / 180.0f;
        int nx = cx + (int)(radius * 0.7f * std::cos(angle_rad));
        int ny = cy + (int)(radius * 0.7f * std::sin(angle_rad));

        // Draw line from center to heading using Bresenham's algorithm
        auto fg_red = Theme::getInstance()->fg_red->foreground;
        int x0 = cx, y0 = cy;
        int x1 = nx, y1 = ny;
        int dx = abs(x1 - x0);
        int dy = abs(y1 - y0);
        int sx = x0 < x1 ? 1 : -1;
        int sy = y0 < y1 ? 1 : -1;
        int err = dx - dy;

        while (true) {
            painter.fill_rectangle({x0, y0, 1, 1}, fg_red);
            if (x0 == x1 && y0 == y1) break;
            int e2 = 2 * err;
            if (e2 > -dy) {
                err -= dy;
                x0 += sx;
            }
            if (e2 < dx) {
                err += dx;
                y0 += sy;
            }
        }

        // Draw arrow tip
        painter.fill_rectangle({nx - 1, ny - 1, 3, 3}, fg_red);
    }
}

void OutdoorView::draw_pressure_graph(Painter& painter) {
    // Graph area
    constexpr int graph_x = 5;
    constexpr int graph_y = 210;
    constexpr int graph_width = 230;
    constexpr int graph_height = 40;

    // Clear graph area
    painter.fill_rectangle(
        {graph_x, graph_y, graph_width, graph_height},
        Theme::getInstance()->bg_darkest->background);

    // Draw border
    painter.draw_rectangle(
        {graph_x, graph_y, graph_width, graph_height},
        Theme::getInstance()->fg_light->foreground);

    // Find min/max in history for scaling
    float hist_min = 9999.0f;
    float hist_max = 0.0f;
    int valid_count = 0;

    for (size_t i = 0; i < HISTORY_SIZE; i++) {
        if (pressure_history_[i] > 0) {
            if (pressure_history_[i] < hist_min) hist_min = pressure_history_[i];
            if (pressure_history_[i] > hist_max) hist_max = pressure_history_[i];
            valid_count++;
        }
    }

    if (valid_count < 2) return;

    // Add margin to scale
    float range = hist_max - hist_min;
    if (range < 1.0f) range = 1.0f;
    hist_min -= range * 0.1f;
    hist_max += range * 0.1f;
    range = hist_max - hist_min;

    // Draw graph line
    int prev_x = -1;
    int prev_y = -1;
    auto fg_green = Theme::getInstance()->fg_green->foreground;

    for (size_t i = 0; i < HISTORY_SIZE; i++) {
        size_t idx = (history_index_ + i) % HISTORY_SIZE;

        if (pressure_history_[idx] > 0) {
            int x = graph_x + 2 + (i * (graph_width - 4) / HISTORY_SIZE);
            float y_val = (pressure_history_[idx] - hist_min) / range;
            int y = graph_y + graph_height - 2 - (int)(y_val * (graph_height - 4));

            // Draw point using fill_rectangle
            painter.fill_rectangle({x, y, 1, 1}, fg_green);

            // Draw line from previous point using Bresenham's algorithm
            if (prev_x >= 0) {
                int x0 = prev_x, y0 = prev_y;
                int x1 = x, y1 = y;
                int dx = abs(x1 - x0);
                int dy = abs(y1 - y0);
                int sx = x0 < x1 ? 1 : -1;
                int sy = y0 < y1 ? 1 : -1;
                int err = dx - dy;

                while (true) {
                    painter.fill_rectangle({x0, y0, 1, 1}, fg_green);
                    if (x0 == x1 && y0 == y1) break;
                    int e2 = 2 * err;
                    if (e2 > -dy) {
                        err -= dy;
                        x0 += sx;
                    }
                    if (e2 < dx) {
                        err += dx;
                        y0 += sy;
                    }
                }
            }

            prev_x = x;
            prev_y = y;
        }
    }
}

void OutdoorView::reset_minmax() {
    temp_min_ = 999.0f;
    temp_max_ = -999.0f;
    pressure_min_ = 9999.0f;
    pressure_max_ = 0.0f;
}

void OutdoorView::on_tick_second() {
    // Poll compass sensor every second
    poll_compass();
}

void OutdoorView::poll_compass() {
    if (!qmc5883p_.is_detected()) {
        return;
    }

    // Check if data is ready
    if (!qmc5883p_.data_ready()) {
        return;
    }

    // Read heading
    uint16_t new_heading = qmc5883p_.read_heading();

    if (new_heading < 400) {
        heading_ = new_heading;

        if (!compass_detected_) {
            compass_detected_ = true;
        }

        update_compass_display();
    }
}

}  // namespace ui::external_app::outdoor
