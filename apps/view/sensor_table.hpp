// All numbers of all sensors.
#pragma once

#include "inspector.hpp"

#include <QTableWidget>

#include <cstddef>
#include <optional>

class SensorTable : public QTableWidget {
    Q_OBJECT

public:
    explicit SensorTable(QWidget* parent = nullptr);

    void set_values(const std::optional<BoardValues>& values);
    void select(std::size_t sensor);

signals:
    void selected(std::size_t sensor);
};
