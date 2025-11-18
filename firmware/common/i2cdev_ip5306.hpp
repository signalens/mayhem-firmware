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

#ifndef __I2CDEV_IP5306_H__
#define __I2CDEV_IP5306_H__

#include <cstdint>
#include "battery.hpp"
#include "i2cdevmanager.hpp"

namespace i2cdev {

class I2cDev_IP5306 : public I2cDev {
   public:
    bool init(uint8_t addr_) override;
    void update() override;

    bool getBatteryInfo(uint8_t& valid_mask, uint8_t& percent, uint16_t& voltage_mv, int32_t& current_ma);

   private:
    bool detect();
    bool read_register(uint8_t reg, uint8_t& value);
    bool decode_sample(uint8_t& valid_mask, uint8_t& percent, uint16_t& voltage_mv, bool& charging);
};

} /* namespace i2cdev */

#endif /* __I2CDEV_IP5306_H__ */
