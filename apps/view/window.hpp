// The window: one recording, one board, one moment.
#pragma once

#include "board_view.hpp"
#include "inspector.hpp"
#include "looks.hpp"
#include "player.hpp"
#include "plot.hpp"
#include "sensor_table.hpp"
#include "theme.hpp"
#include "timeline.hpp"

#include <QMainWindow>
#include <QTimer>

#include <chrono>
#include <cstddef>

class QButtonGroup;
class QComboBox;
class QLabel;
class QPushButton;
class QStackedWidget;

class Window : public QMainWindow {
    Q_OBJECT

public:
    /// `path` names the recording that `player` plays.
    Window(Player player, const QString& path, double microtesla_per_count);

    /// Shows another recording.
    void set_recording(Player player, const QString& path);

    void set_dark(bool dark);
    void set_look(std::size_t index);  ///< of looks()
    void select(std::size_t sensor);

private:
    // The parts of the window
    QWidget* build_header();
    QWidget* build_board();
    QWidget* build_side();
    QWidget* build_player();
    void add_keys();

    // The recording and the moment
    void ask_for_recording();
    void show_recording(const QString& path);
    void show_board();
    void list_boards();
    void show_overview();
    void set_default_zero();
    void tick();
    void take_new_data();
    void go_to(double seconds);
    double seconds(magarray::Time t) const;  // from the start of the recording

    // What it shows
    void refresh();
    void show_axes();
    void show_changes();
    void show_status();
    QString notice() const;
    const Theme& theme() const { return dark_ ? dark_theme() : light_theme(); }

    Player player_;
    double microtesla_per_count_;
    Inspector inspector_;
    bool own_zero_ = false;  // set by the user, not the default one

    const Look* look_ = nullptr;
    std::size_t selected_ = magarray::kSensors / 2;
    bool dark_ = false;

    QTimer timer_;
    std::chrono::steady_clock::time_point last_tick_ = std::chrono::steady_clock::now();

    QLabel* title_ = nullptr;
    QComboBox* boards_ = nullptr;
    QButtonGroup* looks_ = nullptr;
    QStackedWidget* pages_ = nullptr;
    BoardView* board_view_ = nullptr;
    SensorTable* table_ = nullptr;
    QLabel* sensor_ = nullptr;
    Plot* axes_plot_ = nullptr;
    Plot* sensors_plot_ = nullptr;
    QLabel* findings_ = nullptr;
    QPushButton* play_ = nullptr;
    Timeline* timeline_ = nullptr;
    QComboBox* speed_ = nullptr;
    QPushButton* live_ = nullptr;
    QLabel* status_ = nullptr;
};
