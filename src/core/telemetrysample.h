#ifndef TELEMETRYSAMPLE_H
#define TELEMETRYSAMPLE_H

#include <QMetaType>
#include <QString>
#include <QtGlobal>

#include <array>
#include <optional>

namespace Telemetry {

// Serial protocol constants (see README "Serial Communication").
constexpr quint8 kHeaderByte = 0xa5;
constexpr int kHeaderLength = 4;
constexpr quint8 kFooterByte = 0x55;
constexpr int kBlockLength = 10;      // ID, RESERVE, DATA (u32 LE), FACTOR (u32 LE)
constexpr int kPreambleLength = 6;    // HEADER x4, MSG COUNTER, ID NUMBER
constexpr int kTrailerLength = 3;     // CHECKSUM (u16 LE), FOOTER
constexpr quint8 kErrorIdOffset = 0x10;

constexpr int frameLength(int blockCount) { return kPreambleLength + blockCount * kBlockLength + kTrailerLength; }

enum class Sensor : quint8 {
    OilPressure = 0x01,
    OilTemperature = 0x02,
    FuelFlow = 0x03,
    Fuel = 0x04,
    Egt = 0x05,
    Torque = 0x06,
    IndicatedPower = 0x07,
    FrictionalPower = 0x08,
    ThermalEfficiency = 0x09,
    AirFuelRatio = 0x0a,
    MotorSpeed = 0x0b,
    OutputAirSpeed = 0x0c,
    Vibration = 0x0d,
    BodyTemp = 0x0e,
    AirTemp = 0x0f,
};

constexpr int kSensorCount = 15;

constexpr quint8 sensorId(Sensor s) { return static_cast<quint8>(s); }
constexpr quint8 errorId(Sensor s) { return static_cast<quint8>(static_cast<quint8>(s) + kErrorIdOffset); }
constexpr int indexOf(Sensor s) { return static_cast<int>(s) - 1; }
constexpr bool isSensorId(quint8 id) { return id >= 0x01 && id <= 0x0f; }
constexpr bool isErrorId(quint8 id) { return id >= 0x11 && id <= 0x1f; }

struct SensorInfo {
    Sensor sensor;
    const char *label;   // human readable, e.g. "OIL PRESSURE" (used by CSV/UI)
    const char *key;     // machine key, e.g. "oil_pressure" (used by JSON/settings)
    float maxValue;      // values outside [0, maxValue] are rejected by the parser
};

// All 15 sensors ordered by protocol ID (index i <-> ID i + 1).
const std::array<SensorInfo, kSensorCount> &sensors();
const SensorInfo &info(Sensor s);
constexpr float kErrorMaxValue = 1.0f;

// One decoded, checksum-validated frame. Only blocks present in the frame are set.
struct TelemetrySample {
    quint8 counter = 0;
    std::array<std::optional<float>, kSensorCount> values{};
    std::array<std::optional<float>, kSensorCount> errors{};

    std::optional<float> value(Sensor s) const { return values[indexOf(s)]; }
    std::optional<float> error(Sensor s) const { return errors[indexOf(s)]; }
    void setValue(Sensor s, float v) { values[indexOf(s)] = v; }
    void setError(Sensor s, float v) { errors[indexOf(s)] = v; }
    bool isEmpty() const;
};

// Latest known state: every sensor has a value (defaults to 0, like the legacy flag map).
struct TelemetrySnapshot {
    quint8 lastCounter = 0;
    quint64 sampleCount = 0;
    std::array<float, kSensorCount> values{};
    std::array<float, kSensorCount> errors{};

    float value(Sensor s) const { return values[indexOf(s)]; }
    float error(Sensor s) const { return errors[indexOf(s)]; }
    bool hasError(Sensor s) const { return errors[indexOf(s)] > 0.0f; }
};

} // namespace Telemetry

Q_DECLARE_METATYPE(Telemetry::TelemetrySample)
Q_DECLARE_METATYPE(Telemetry::TelemetrySnapshot)

#endif // TELEMETRYSAMPLE_H
