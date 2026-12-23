#include "sensor_table.hpp"

#include "text.hpp"

#include <QHeaderView>
#include <QStringList>

using namespace magarray;

namespace {

const QStringList kColumns{"Sensor",      "State",       "x\nµT",           "y\nµT",
                           "z\nµT",       "Change\nµT",  "Signal\n× noise", "Noise x\nµT",
                           "Noise y\nµT", "Noise z\nµT", "Peak\nµT",        "Rate\n1/s"};
constexpr int kState = 1;  // the column with the longest words

/// In the order of the columns, from the state on.
QStringList cells(const SensorValues& v) {
    const auto field = [&v](std::size_t axis) { return v.field ? digits((*v.field)[axis]) : "–"; };
    return {QString::fromStdString(to_string(v.check)),
            field(0),
            field(1),
            field(2),
            digits(size_of(v.change)),
            digits(v.signal),
            digits(v.noise[0]),
            digits(v.noise[1]),
            digits(v.noise[2]),
            digits(v.peak),
            digits(v.check.rate)};
}

}  // namespace

SensorTable::SensorTable(QWidget* parent)
    : QTableWidget(static_cast<int>(kSensors), static_cast<int>(kColumns.size()), parent) {
    setHorizontalHeaderLabels(kColumns);
    horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    horizontalHeader()->setSectionResizeMode(kState, QHeaderView::Fixed);
    setColumnWidth(kState, fontMetrics().horizontalAdvance("saturated") + 16);
    verticalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    verticalHeader()->hide();
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setSelectionBehavior(QAbstractItemView::SelectRows);
    setSelectionMode(QAbstractItemView::SingleSelection);
    setFocusPolicy(Qt::NoFocus);
    for (int row = 0; row < rowCount(); ++row) {
        for (int column = 0; column < columnCount(); ++column) {
            auto* cell = new QTableWidgetItem;
            cell->setTextAlignment(Qt::AlignCenter);
            setItem(row, column, cell);
        }
        item(row, 0)->setText(QString::number(row));
    }
    connect(this, &QTableWidget::cellClicked, this,
            [this](int row, int /*column*/) { emit selected(static_cast<std::size_t>(row)); });
}

void SensorTable::set_values(const std::optional<BoardValues>& values) {
    for (int row = 0; row < rowCount(); ++row) {
        const QStringList texts =
            values ? cells(values->sensors.at(static_cast<std::size_t>(row))) : QStringList{};
        for (int column = 1; column < columnCount(); ++column) {
            item(row, column)->setText(texts.value(column - 1));
        }
    }
}

void SensorTable::select(std::size_t sensor) {
    selectRow(static_cast<int>(sensor));
}
