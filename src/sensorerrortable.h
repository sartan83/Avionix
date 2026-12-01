#ifndef SENSORERRORTABLE_H
#define SENSORERRORTABLE_H

#include <QWidget>

#include "core/telemetrysample.h"

class SensorErrorDelegate;

namespace Ui {
class SensorErrorTable;
}

// Two tables, one row per sensor in protocol ID order: error flag (with icon) and latest value.
class SensorErrorTable : public QWidget
{
    Q_OBJECT

public:
    explicit SensorErrorTable(QWidget *parent = nullptr);
    ~SensorErrorTable() override;

public slots:
    void setSnapshot(const Telemetry::TelemetrySnapshot &snapshot);

private:
    SensorErrorDelegate *m_delegate;
    Ui::SensorErrorTable *ui;
};

#endif // SENSORERRORTABLE_H
