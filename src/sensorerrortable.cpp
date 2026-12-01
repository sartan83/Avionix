#include "sensorerrortable.h"
#include "ui_sensorerrortable.h"

#include <QTableWidgetItem>

#include "sensorerrordelegate.h"

namespace {
constexpr int kValueColumn = 1;
constexpr int kIconColumn = 2;

void prepareValueColumn(QTableWidget *table)
{
    for (int row = 0; row < Telemetry::kSensorCount; ++row) {
        auto *item = new QTableWidgetItem;
        item->setTextAlignment(Qt::AlignCenter);
        item->setData(Qt::EditRole, 0.0f);
        table->setItem(row, kValueColumn, item);
    }
    table->resizeColumnsToContents();
    table->resizeRowsToContents();
}
}

SensorErrorTable::SensorErrorTable(QWidget *parent)
    : QWidget(parent)
    , m_delegate(new SensorErrorDelegate(this))
    , ui(new Ui::SensorErrorTable)
{
    ui->setupUi(this);
    ui->sensorErrorTable->setItemDelegateForColumn(kIconColumn, m_delegate);
    prepareValueColumn(ui->sensorErrorTable);
    prepareValueColumn(ui->sensorOtherTable);
}

SensorErrorTable::~SensorErrorTable()
{
    delete ui;
}

void SensorErrorTable::setSnapshot(const Telemetry::TelemetrySnapshot &snapshot)
{
    for (const Telemetry::SensorInfo &info : Telemetry::sensors()) {
        const int row = Telemetry::indexOf(info.sensor);
        ui->sensorErrorTable->item(row, kValueColumn)->setData(Qt::EditRole, snapshot.error(info.sensor));
        ui->sensorOtherTable->item(row, kValueColumn)->setData(Qt::EditRole, snapshot.value(info.sensor));
    }
    // The status icon is painted from the value column, so its own cells must be repainted too.
    ui->sensorErrorTable->viewport()->update();
}
