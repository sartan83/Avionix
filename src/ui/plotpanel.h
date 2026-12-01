#ifndef PLOTPANEL_H
#define PLOTPANEL_H

#include <QWidget>
#include <QElapsedTimer>
#include <QVector>

#include "core/telemetrysample.h"

class QCustomPlot;
class QCPLegend;
class QCPAbstractLegendItem;
class QMouseEvent;

class PlotPanel : public QWidget
{
    Q_OBJECT
public:
    explicit PlotPanel(QWidget *parent = nullptr);

    QCustomPlot *plot() const { return m_plot; }
    int graphCount() const;
    int dataCount(int graph) const;

public slots:
    void setSnapshot(const Telemetry::TelemetrySnapshot &snapshot);
    void clear();

private slots:
    void onLegendDoubleClick(QCPLegend *legend, QCPAbstractLegendItem *item, QMouseEvent *event);
    void onContextMenuRequested(const QPoint &pos);

protected:
    void changeEvent(QEvent *event) override;

private:
    void setupPlot();
    void applyPalette();

    QCustomPlot *m_plot;
    QVector<Telemetry::Sensor> m_sensors;
    QElapsedTimer m_clock;
};

#endif // PLOTPANEL_H
