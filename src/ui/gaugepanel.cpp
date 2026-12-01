#include "gaugepanel.h"
#include "ui_gaugepanel.h"

#include "gaugewidget.h"

#include <utility>

using Telemetry::Sensor;

namespace {
// Gauges show sensor values scaled by 1/10 (dial is labelled "x 10").
constexpr float kGaugeScale = 10.0f;
}

GaugePanel::GaugePanel(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::GaugePanel)
{
    ui->setupUi(this);

    const QList<QPair<QColor, float>> rising{{Qt::darkGreen, 30}, {Qt::yellow, 70}, {Qt::red, 100}};
    const QList<QPair<QColor, float>> falling{{Qt::red, 30}, {Qt::yellow, 70}, {Qt::darkGreen, 100}};
    const QList<QPair<QColor, float>> speed{{Qt::darkGreen, 50}, {Qt::yellow, 80}, {Qt::red, 100}};

    setupGauge(ui->oilPressureGauge, Sensor::OilPressure, QStringLiteral("PSI"), 100, rising);
    setupGauge(ui->oilTemperatureGauge, Sensor::OilTemperature, QStringLiteral(" C\u00B0"), 40, rising);
    setupGauge(ui->fuelGauge, Sensor::Fuel, QStringLiteral("Liter"), 80, falling);
    setupGauge(ui->torqueGauge, Sensor::Torque, QStringLiteral("N.m"), 40, rising);
    setupGauge(ui->motorSpeedGauge, Sensor::MotorSpeed, QStringLiteral("Km/h"), 100, speed);
}

GaugePanel::~GaugePanel()
{
    delete ui;
}

void GaugePanel::setupGauge(QcGaugeWidget *gauge, Sensor sensor, const QString &unit,
                            int range, const QList<QPair<QColor, float>> &bands)
{
    gauge->addBackground(99);
    QcBackgroundItem *outer = gauge->addBackground(92);
    outer->clearrColors();
    outer->addColor(0.1F, Qt::black);
    outer->addColor(1.0F, Qt::white);

    QcBackgroundItem *inner = gauge->addBackground(88);
    inner->clearrColors();
    inner->addColor(0.1F, Qt::gray);
    inner->addColor(1.0F, Qt::darkGray);

    gauge->addArc(55);
    gauge->addDegrees(65)->setValueRange(0, range);
    gauge->addColorBand(50, bands);
    gauge->addValues(80)->setValueRange(0, range);

    gauge->addLabel(55)->setText(QStringLiteral("\u00D7 10"));
    gauge->addLabel(70)->setText(unit);
    QcLabelItem *valueLabel = gauge->addLabel(35);
    valueLabel->setText(QStringLiteral("0"));

    auto *needle = new QcNeedleItem(gauge);
    gauge->addNeedle(60, needle);
    needle->setLabel(valueLabel);
    needle->setColor(Qt::white);
    needle->setValueRange(0, range);
    gauge->addBackground(7);
    gauge->addGlass(88);

    m_gauges.append({sensor, needle});
}

void GaugePanel::setSnapshot(const Telemetry::TelemetrySnapshot &snapshot)
{
    for (const Gauge &g : std::as_const(m_gauges))
        g.needle->setCurrentValue(snapshot.value(g.sensor) / kGaugeScale);
}

void GaugePanel::reset()
{
    for (const Gauge &g : std::as_const(m_gauges))
        g.needle->setCurrentValue(0);
}
