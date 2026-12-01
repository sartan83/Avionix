#ifndef PROCESS_MESSAGE_H
#define PROCESS_MESSAGE_H

#include <cstdint>
#include <QByteArray>
#include <QMap>
#include <QMutex>
#include <QObject>
#include <QString>

#include "core/telemetryframer.h"
#include "core/telemetryparser.h"
#include "core/telemetrysample.h"

class TelemetryModel;

// Legacy protocol IDs, kept so MainWindow / SensorErrorTable compile unchanged.
// New code should use Telemetry::Sensor, Telemetry::sensorId() and Telemetry::errorId().
constexpr quint8 HEADER_VALUE = Telemetry::kHeaderByte;
constexpr quint8 FOOTER_VALUE = Telemetry::kFooterByte;

constexpr quint8 OIL_PRESSURE       = Telemetry::sensorId(Telemetry::Sensor::OilPressure);
constexpr quint8 OIL_TEMPERATURE    = Telemetry::sensorId(Telemetry::Sensor::OilTemperature);
constexpr quint8 FUEL_FLOW          = Telemetry::sensorId(Telemetry::Sensor::FuelFlow);
constexpr quint8 FUEL               = Telemetry::sensorId(Telemetry::Sensor::Fuel);
constexpr quint8 EGT                = Telemetry::sensorId(Telemetry::Sensor::Egt);
constexpr quint8 TORQUE             = Telemetry::sensorId(Telemetry::Sensor::Torque);
constexpr quint8 INDICATED_POWER    = Telemetry::sensorId(Telemetry::Sensor::IndicatedPower);
constexpr quint8 FRICTIONAL_POWER   = Telemetry::sensorId(Telemetry::Sensor::FrictionalPower);
constexpr quint8 THERMAL_EFFICIENCY = Telemetry::sensorId(Telemetry::Sensor::ThermalEfficiency);
constexpr quint8 AIR_FUEL_RATIO     = Telemetry::sensorId(Telemetry::Sensor::AirFuelRatio);
constexpr quint8 MOTOR_SPEED        = Telemetry::sensorId(Telemetry::Sensor::MotorSpeed);
constexpr quint8 OUTPUT_AIR_SPEED   = Telemetry::sensorId(Telemetry::Sensor::OutputAirSpeed);
constexpr quint8 VIBRATION          = Telemetry::sensorId(Telemetry::Sensor::Vibration);
constexpr quint8 BODY_TEMP          = Telemetry::sensorId(Telemetry::Sensor::BodyTemp);
constexpr quint8 AIR_TEMP           = Telemetry::sensorId(Telemetry::Sensor::AirTemp);

constexpr quint8 OIL_PRESSURE_SENSOR_ERROR       = Telemetry::errorId(Telemetry::Sensor::OilPressure);
constexpr quint8 OIL_TEMPERATURE_SENSOR_ERROR    = Telemetry::errorId(Telemetry::Sensor::OilTemperature);
constexpr quint8 FUEL_FLOW_SENSOR_ERROR          = Telemetry::errorId(Telemetry::Sensor::FuelFlow);
constexpr quint8 FUEL_SENSOR_ERROR               = Telemetry::errorId(Telemetry::Sensor::Fuel);
constexpr quint8 EGT_SENSOR_ERROR                = Telemetry::errorId(Telemetry::Sensor::Egt);
constexpr quint8 TORQUE_SENSOR_ERROR             = Telemetry::errorId(Telemetry::Sensor::Torque);
constexpr quint8 INDICATED_POWER_SENSOR_ERROR    = Telemetry::errorId(Telemetry::Sensor::IndicatedPower);
constexpr quint8 FRICTIONAL_POWER_SENSOR_ERROR   = Telemetry::errorId(Telemetry::Sensor::FrictionalPower);
constexpr quint8 THERMAL_EFFICIENCY_SENSOR_ERROR = Telemetry::errorId(Telemetry::Sensor::ThermalEfficiency);
constexpr quint8 AIR_FUEL_RATIO_SENSOR_ERROR     = Telemetry::errorId(Telemetry::Sensor::AirFuelRatio);
constexpr quint8 MOTOR_SPEED_SENSOR_ERROR        = Telemetry::errorId(Telemetry::Sensor::MotorSpeed);
constexpr quint8 OUTPUT_AIR_SPEED_SENSOR_ERROR   = Telemetry::errorId(Telemetry::Sensor::OutputAirSpeed);
constexpr quint8 VIBRATION_SENSOR_ERROR          = Telemetry::errorId(Telemetry::Sensor::Vibration);
constexpr quint8 BODY_TEMP_SENSOR_ERROR          = Telemetry::errorId(Telemetry::Sensor::BodyTemp);
constexpr quint8 AIR_TEMP_SENSOR_ERROR           = Telemetry::errorId(Telemetry::Sensor::AirTemp);

// Thin QObject wrapper: raw serial chunks -> TelemetryFramer -> TelemetryParser -> TelemetryModel.
class Process_message : public QObject
{
    Q_OBJECT

public:
    // If no model is injected, an internal one (child of this object) is used.
    explicit Process_message(TelemetryModel *model = nullptr, QObject *parent = nullptr);

    void packData32(char byte1, char byte2, char byte3, char byte4, uint32_t* data);
    void packData16(char byte1, char byte2, uint16_t* data);
    // Queues a raw chunk (not necessarily frame-aligned); processData() consumes it.
    void setRawData(QByteArray data);
    // Legacy view of the model: protocol ID (sensor and error IDs) -> latest value.
    QMap<char,float> getFlags();
    void processData();

    TelemetryModel *model() const { return m_model; }
    // Frames rejected by the parser since construction (bad checksum, duplicate, ...).
    quint64 rejectedFrames() const;

private:
    TelemetryModel *m_model;
    QByteArray m_pending;
    QMutex m_pendingMtx;
    mutable QMutex m_mtx;
    TelemetryFramer m_framer;
    TelemetryParser m_parser;
    quint64 m_rejected = 0;

signals:
    void updateGauge();
    void updatePlot();
    void updateTable();
    void sampleDecoded(const Telemetry::TelemetrySample &sample);
};

#endif // PROCESS_MESSAGE_H
