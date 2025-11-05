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

#ifndef __UI_OUTDOOR_H__
#define __UI_OUTDOOR_H__

#include "ui.hpp"
#include "ui_navigation.hpp"
#include "ui_widget.hpp"
#include "ui_painter.hpp"
#include "message.hpp"
#include "i2cdev_qmc5883p.hpp"
#include "portapack.hpp"

using namespace ui;

namespace ui::external_app::outdoor {

class OutdoorView : public View {
   public:
    OutdoorView(NavigationView& nav);
    ~OutdoorView();

    void focus() override;
    void paint(Painter& painter) override;
    std::string title() const override { return "Outdoor Sensors"; }

   private:
    NavigationView& nav_;

    // QMC5883P compass sensor
    QMC5883P qmc5883p_{portapack::i2c0};

    // BMP280 sensor data
    float temperature_ = 0.0f;
    float pressure_ = 0.0f;
    bool bmp280_detected_ = false;

    // QMC5883P compass data
    uint16_t heading_ = 400;  // 400 = no data
    bool compass_detected_ = false;

    // Min/Max tracking for temperature and pressure
    float temp_min_ = 999.0f;
    float temp_max_ = -999.0f;
    float pressure_min_ = 9999.0f;
    float pressure_max_ = 0.0f;

    // Pressure history for graph
    static constexpr size_t HISTORY_SIZE = 60;
    float pressure_history_[HISTORY_SIZE] = {0};
    size_t history_index_ = 0;

    // Reference pressure for altitude calculation
    float ref_pressure_ = 1013.25f;  // hPa

    // UI Labels
    Labels labels{
        {{0, 2}, "Compass:", Theme::getInstance()->fg_light->foreground},
        {{0, 80}, "Temperature:", Theme::getInstance()->fg_light->foreground},
        {{0, 120}, "Pressure:", Theme::getInstance()->fg_light->foreground},
        {{0, 160}, "Altitude:", Theme::getInstance()->fg_light->foreground},
        {{0, 195}, "Pressure Trend:", Theme::getInstance()->fg_light->foreground}};

    // Compass displays
    Text text_heading{
        {0, 20, 120, 24},
        "--- deg"};

    Text text_direction{
        {0, 44, 120, 20},
        "---"};

    Text text_compass_status{
        {130, 20, 110, 20},
        "No compass"};

    // Temperature displays
    Text text_temp_c{
        {0, 95, 120, 20},
        "--.- \xB0C"};
    Text text_temp_f{
        {130, 95, 110, 20},
        "--.- \xB0F"};

    // Pressure displays
    Text text_pressure_hpa{
        {0, 135, 120, 20},
        "---- hPa"};
    Text text_pressure_inhg{
        {130, 135, 110, 20},
        "-- inHg"};

    // Altitude display
    Text text_altitude{
        {0, 175, 240, 20},
        "---- m"};

    // Status text
    Text text_bmp280_status{
        {130, 44, 110, 20},
        "No BMP280"};

    // Buttons
    Button button_reset{
        {160, 255, 70, 32},
        "Reset"};

    Button button_exit{
        {10, 255, 70, 32},
        "Exit"};

    // Calculate altitude from pressure
    float calculate_altitude(float pressure_hpa);

    // Get cardinal direction from heading
    const char* get_direction(uint16_t heading);

    // Update displays
    void update_compass_display();
    void update_environment_display();

    // Add pressure reading to history
    void add_pressure_history(float pressure);

    // Draw pressure graph
    void draw_pressure_graph(Painter& painter);

    // Draw compass rose
    void draw_compass_rose(Painter& painter, uint16_t heading);

    // Reset min/max values
    void reset_minmax();

    // Sensor polling
    void poll_compass();

    // Message handlers
    void on_orientation(const OrientationDataMessage* msg);
    void on_environment(const EnvironmentDataMessage* msg);

    // Timer for compass polling
    void on_tick_second();
    SignalToken signal_token_tick_second{};

    MessageHandlerRegistration message_handler_orientation{
        Message::ID::OrientationData,
        [this](Message* const p) {
            const auto message = static_cast<const OrientationDataMessage*>(p);
            this->on_orientation(message);
        }};

    MessageHandlerRegistration message_handler_environment{
        Message::ID::EnvironmentData,
        [this](Message* const p) {
            const auto message = static_cast<const EnvironmentDataMessage*>(p);
            this->on_environment(message);
        }};
};

}  // namespace ui::external_app::outdoor

#endif  // __UI_OUTDOOR_H__
