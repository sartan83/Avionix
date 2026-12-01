#include "plotpanel.h"

#include <QEvent>
#include <QMenu>
#include <QVBoxLayout>

#include "qcustomplot.h"

using Telemetry::Sensor;

namespace {
// Width of the scrolling time window, in seconds.
constexpr double kWindowSeconds = 1.0;
}

PlotPanel::PlotPanel(QWidget *parent)
    : QWidget(parent)
    , m_plot(new QCustomPlot(this))
{
    auto *layout = new QVBoxLayout(this);
    layout->addWidget(m_plot);
    setupPlot();

    connect(m_plot, &QCustomPlot::legendDoubleClick, this, &PlotPanel::onLegendDoubleClick);
    connect(m_plot, &QWidget::customContextMenuRequested, this, &PlotPanel::onContextMenuRequested);
    connect(m_plot->xAxis, QOverload<const QCPRange &>::of(&QCPAxis::rangeChanged),
            m_plot->xAxis2, QOverload<const QCPRange &>::of(&QCPAxis::setRange));
    connect(m_plot->yAxis, QOverload<const QCPRange &>::of(&QCPAxis::rangeChanged),
            m_plot->yAxis2, QOverload<const QCPRange &>::of(&QCPAxis::setRange));
}

void PlotPanel::setupPlot()
{
    struct Series { Sensor sensor; QColor color; };
    const Series series[] = {
        {Sensor::OilPressure, Qt::blue},
        {Sensor::OilTemperature, Qt::red},
        {Sensor::Fuel, Qt::green},
        {Sensor::Torque, Qt::yellow},
        {Sensor::MotorSpeed, Qt::darkCyan},
    };

    m_plot->addLayer(QStringLiteral("abovemain"), m_plot->layer(QStringLiteral("main")), QCustomPlot::limAbove);
    m_plot->addLayer(QStringLiteral("belowmain"), m_plot->layer(QStringLiteral("main")), QCustomPlot::limBelow);

    bool first = true;
    for (const Series &s : series) {
        QCPGraph *graph = m_plot->addGraph();
        graph->setPen(QPen(s.color));
        graph->setName(QString::fromLatin1(Telemetry::info(s.sensor).label));
        graph->setScatterStyle(QCPScatterStyle(QCPScatterStyle::ssCircle, QPen(Qt::black, 1.5), QBrush(Qt::white), 9));
        graph->setVisible(first);
        graph->setLayer(QStringLiteral("abovemain"));
        m_sensors.append(s.sensor);
        first = false;
    }

    QSharedPointer<QCPAxisTickerTime> timeTicker(new QCPAxisTickerTime);
    timeTicker->setTimeFormat(QStringLiteral("%h:%m:%s"));
    m_plot->xAxis->setTicker(timeTicker);
    m_plot->axisRect()->setupFullAxesBox(true);
    m_plot->setInteractions(QCP::iRangeDrag | QCP::iRangeZoom | QCP::iSelectAxes |
                            QCP::iSelectLegend | QCP::iSelectPlottables);
    m_plot->setContextMenuPolicy(Qt::CustomContextMenu);
    m_plot->legend->setVisible(true);
    m_plot->legend->setSelectableParts(QCPLegend::spItems);
    m_plot->yAxis->setRange(0, 1000);
    m_plot->xAxis->setLabel(tr("time"));
    m_plot->yAxis->setLabel(tr("sensor value"));
    m_plot->xAxis->grid()->setLayer(QStringLiteral("belowmain"));
    m_plot->yAxis->grid()->setLayer(QStringLiteral("belowmain"));

    for (QCPAxis *axis : {m_plot->xAxis, m_plot->yAxis}) {
        axis->grid()->setSubGridVisible(true);
        axis->grid()->setZeroLinePen(Qt::NoPen);
        axis->setUpperEnding(QCPLineEnding::esSpikeArrow);
    }
    applyPalette();
}

// Plot colors follow the application palette so the plot matches the active theme.
void PlotPanel::applyPalette()
{
    const QPalette pal = palette();
    const QColor fg = pal.color(QPalette::WindowText);
    const QColor bg = pal.color(QPalette::Base);
    const bool dark = bg.lightness() < 128;
    const QColor grid = dark ? bg.lighter(260) : bg.darker(140);
    const QColor subGrid = dark ? bg.lighter(170) : bg.darker(115);

    for (QCPAxis *axis : {m_plot->xAxis, m_plot->yAxis}) {
        axis->setLabelColor(fg);
        axis->setBasePen(QPen(fg, 1));
        axis->setTickPen(QPen(fg, 1));
        axis->setSubTickPen(QPen(fg, 1));
        axis->setTickLabelColor(fg);
        axis->grid()->setPen(QPen(grid, 1, Qt::DotLine));
        axis->grid()->setSubGridPen(QPen(subGrid, 1, Qt::DotLine));
    }

    QLinearGradient plotGradient(0, 0, 0, 350);
    plotGradient.setColorAt(0, dark ? bg.lighter(150) : bg);
    plotGradient.setColorAt(1, bg);
    m_plot->setBackground(plotGradient);
    QLinearGradient axisRectGradient(0, 0, 0, 350);
    axisRectGradient.setColorAt(0, dark ? bg.lighter(150) : bg);
    axisRectGradient.setColorAt(1, dark ? bg.darker(120) : bg.darker(105));
    m_plot->axisRect()->setBackground(axisRectGradient);

    QColor legendBg = pal.color(QPalette::Window);
    legendBg.setAlpha(200);
    m_plot->legend->setBrush(legendBg);
    m_plot->legend->setTextColor(fg);
    m_plot->legend->setBorderPen(QPen(fg));
    m_plot->replot();
}

void PlotPanel::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::PaletteChange || event->type() == QEvent::StyleChange)
        applyPalette();
    QWidget::changeEvent(event);
}

int PlotPanel::graphCount() const
{
    return m_plot->graphCount();
}

int PlotPanel::dataCount(int graph) const
{
    return m_plot->graph(graph)->dataCount();
}

void PlotPanel::setSnapshot(const Telemetry::TelemetrySnapshot &snapshot)
{
    if (!m_clock.isValid())
        m_clock.start();
    const double key = m_clock.elapsed() / 1000.0;

    for (int i = 0; i < m_sensors.size(); ++i) {
        QCPGraph *graph = m_plot->graph(i);
        graph->addData(key, double(snapshot.value(m_sensors.at(i))));
        graph->rescaleValueAxis(true, true);
    }
    m_plot->xAxis->rescale();
    m_plot->xAxis->setRange(m_plot->xAxis->range().upper, kWindowSeconds, Qt::AlignRight);
    m_plot->replot(QCustomPlot::rpQueuedReplot);
}

void PlotPanel::clear()
{
    for (int i = 0; i < m_plot->graphCount(); ++i)
        m_plot->graph(i)->data()->clear();
    m_clock.invalidate();
    m_plot->replot();
}

void PlotPanel::onLegendDoubleClick(QCPLegend *, QCPAbstractLegendItem *item, QMouseEvent *)
{
    if (!item)
        return;
    for (int i = 0; i < m_plot->graphCount(); ++i) {
        QCPGraph *graph = m_plot->graph(i);
        graph->setVisible(m_plot->legend->itemWithPlottable(graph) == item);
    }
    m_plot->replot();
}

void PlotPanel::onContextMenuRequested(const QPoint &pos)
{
    if (m_plot->legend->selectTest(pos, false) < 0)
        return;

    auto *menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    const struct { const char *text; Qt::Alignment align; } entries[] = {
        {QT_TR_NOOP("Move to top left"), Qt::AlignTop | Qt::AlignLeft},
        {QT_TR_NOOP("Move to top center"), Qt::AlignTop | Qt::AlignHCenter},
        {QT_TR_NOOP("Move to top right"), Qt::AlignTop | Qt::AlignRight},
        {QT_TR_NOOP("Move to bottom right"), Qt::AlignBottom | Qt::AlignRight},
        {QT_TR_NOOP("Move to bottom left"), Qt::AlignBottom | Qt::AlignLeft},
    };
    for (const auto &e : entries) {
        const Qt::Alignment align = e.align;
        menu->addAction(tr(e.text), this, [this, align] {
            m_plot->axisRect()->insetLayout()->setInsetAlignment(0, align);
            m_plot->replot();
        });
    }
    menu->popup(m_plot->mapToGlobal(pos));
}
