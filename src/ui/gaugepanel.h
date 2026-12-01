#ifndef GAUGEPANEL_H
#define GAUGEPANEL_H

#include <QWidget>
#include <QVector>

#include "core/telemetrysample.h"

class QcGaugeWidget;
class QcNeedleItem;

namespace Ui { class GaugePanel; }

class GaugePanel : public QWidget
{
    Q_OBJECT
public:
    explicit GaugePanel(QWidget *parent = nullptr);
    ~GaugePanel() override;

public slots:
    void setSnapshot(const Telemetry::TelemetrySnapshot &snapshot);
    void reset();

private:
    struct Gauge {
        Telemetry::Sensor sensor;
        QcNeedleItem *needle = nullptr;
    };
    void setupGauge(QcGaugeWidget *gauge, Telemetry::Sensor sensor, const QString &unit,
                    int range, const QList<QPair<QColor, float>> &bands);

    Ui::GaugePanel *ui;
    QVector<Gauge> m_gauges;
};

#endif // GAUGEPANEL_H
