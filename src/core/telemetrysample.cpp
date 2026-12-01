#include "telemetrysample.h"

namespace Telemetry {

const std::array<SensorInfo, kSensorCount> &sensors()
{
    static const std::array<SensorInfo, kSensorCount> table{{
        {Sensor::OilPressure,       "OIL PRESSURE",       "oil_pressure",       1000.0f},
        {Sensor::OilTemperature,    "OIL TEMPERATURE",    "oil_temperature",    400.0f},
        {Sensor::FuelFlow,          "FUEL FLOW",          "fuel_flow",          800.0f},
        {Sensor::Fuel,              "FUEL",               "fuel",               800.0f},
        {Sensor::Egt,               "EGT",                "egt",                400.0f},
        {Sensor::Torque,            "TORQUE",             "torque",             400.0f},
        {Sensor::IndicatedPower,    "INDICATED POWER",    "indicated_power",    400.0f},
        {Sensor::FrictionalPower,   "FRICTIONAL POWER",   "frictional_power",   400.0f},
        {Sensor::ThermalEfficiency, "THERMAL EFFICIENCY", "thermal_efficiency", 100.0f},
        {Sensor::AirFuelRatio,      "AIR FUEL RATIO",     "air_fuel_ratio",     20.0f},
        {Sensor::MotorSpeed,        "MOTOR SPEED",        "motor_speed",        1000.0f},
        {Sensor::OutputAirSpeed,    "OUTPUT AIR SPEED",   "output_air_speed",   1000.0f},
        {Sensor::Vibration,         "VIBRATION",          "vibration",          100.0f},
        {Sensor::BodyTemp,          "BODY TEMP",          "body_temp",          400.0f},
        {Sensor::AirTemp,           "AIR TEMP",           "air_temp",           400.0f},
    }};
    return table;
}

const SensorInfo &info(Sensor s)
{
    return sensors()[static_cast<size_t>(indexOf(s))];
}

bool TelemetrySample::isEmpty() const
{
    for (int i = 0; i < kSensorCount; ++i) {
        if (values[i] || errors[i])
            return false;
    }
    return true;
}

} // namespace Telemetry
