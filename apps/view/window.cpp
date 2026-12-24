#include "window.hpp"

#include "text.hpp"
#include "traces.hpp"

#include <QApplication>
#include <QButtonGroup>
#include <QComboBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QShortcut>
#include <QStackedWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <array>
#include <format>
#include <ranges>
#include <utility>
#include <vector>

using namespace magarray;
using namespace std::chrono_literals;

namespace {

// The zero that a recording starts with is taken here. Up to then the noise is known as well.
constexpr auto kDefaultZero = 5s;

QString style_sheet(const Theme& theme) {
    return QString(R"(
        QPushButton {
            background: %1; color: %2; border: 1px solid %3; border-radius: 6px; padding: 5px 12px;
        }
        QPushButton:hover { border-color: %4; }
        QPushButton:checked { background: %4; color: white; border-color: %4; }
        QToolTip { background: %1; color: %2; border: 1px solid %3; padding: 4px; }
        QTableWidget { border: 1px solid %3; gridline-color: %5; }
        QHeaderView::section { background: %1; color: %6; border: 0; padding: 4px; }
    )")
        .arg(theme.surface.name(), theme.ink.name(), theme.axis.name(), theme.axes[0].name(),
             theme.grid.name(), theme.muted.name());
}

QPushButton* new_button(const QString& text, const QString& hint, const QKeySequence& key,
                        QWidget* parent) {
    auto* button = new QPushButton(text, parent);
    button->setToolTip(QString("%1 (%2)").arg(hint, key.toString()));
    button->setShortcut(key);
    button->setFocusPolicy(Qt::NoFocus);
    return button;
}

/// Rows and columns that lie edge to edge in the page.
template <typename Layout>
Layout* new_layout(QWidget* parent, int spacing) {
    auto* layout = new Layout(parent);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(spacing);
    return layout;
}

}  // namespace

// ------------------------------------------------------------------------- the parts of the window

Window::Window(Player player, const QString& path, double microtesla_per_count)
    : player_(std::move(player)), microtesla_per_count_(microtesla_per_count),
      inspector_(microtesla_per_count) {
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(18, 14, 18, 10);
    layout->setSpacing(12);
    layout->addWidget(build_header());
    auto* middle = new QHBoxLayout;
    middle->setSpacing(18);
    middle->addWidget(build_board(), 5);
    middle->addWidget(build_side(), 4);
    layout->addLayout(middle, 1);
    layout->addWidget(build_player());
    status_ = new QLabel(page);
    layout->addWidget(status_);
    setCentralWidget(page);
    resize(1280, 860);

    add_keys();
    set_look(0);
    select(selected_);
    set_dark(false);
    show_recording(path);
    connect(&timer_, &QTimer::timeout, this, &Window::tick);
    timer_.start(33ms);  // 30 pictures per second
}

QWidget* Window::build_header() {
    auto* header = new QWidget(this);
    auto* layout = new_layout<QHBoxLayout>(header, 6);
    title_ = new QLabel(header);
    title_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    layout->addWidget(title_, 1);

    boards_ = new QComboBox(header);
    boards_->setObjectName("boards");
    boards_->setFocusPolicy(Qt::NoFocus);
    connect(boards_, &QComboBox::activated, this, [this](int index) {
        player_.choose_board(static_cast<std::uint8_t>(boards_->itemData(index).toUInt()));
        show_board();
    });
    layout->addWidget(boards_);

    auto* open = new_button("Open…", "Another recording", QKeySequence::Open, header);
    connect(open, &QPushButton::clicked, this, &Window::ask_for_recording);
    layout->addWidget(open);
    auto* table = new_button("Table", "All numbers of all sensors", Qt::Key_T, header);
    table->setCheckable(true);
    connect(table, &QPushButton::clicked, this, [this](bool on) {
        pages_->setCurrentWidget(on ? static_cast<QWidget*>(table_) : board_view_);
        refresh();
    });
    layout->addWidget(table);
    auto* turn = new_button("Turn", "Turn the drawing by a quarter", Qt::Key_R, header);
    connect(turn, &QPushButton::clicked, this, [this] { board_view_->turn(); });
    layout->addWidget(turn);
    auto* colors = new_button("Light / dark", "The colors of the window", Qt::Key_D, header);
    connect(colors, &QPushButton::clicked, this, [this] { set_dark(!dark_); });
    layout->addWidget(colors);
    return header;
}

QWidget* Window::build_board() {
    auto* left = new QWidget(this);
    auto* layout = new_layout<QVBoxLayout>(left, 12);

    auto* buttons = new QHBoxLayout;
    buttons->setSpacing(6);
    looks_ = new QButtonGroup(left);
    for (int i = 0; const Look& look : looks()) {
        auto* button = new_button(look.name, look.note, static_cast<Qt::Key>(Qt::Key_1 + i), left);
        button->setCheckable(true);
        looks_->addButton(button, i++);
        buttons->addWidget(button);
    }
    connect(looks_, &QButtonGroup::idClicked, this,
            [this](int id) { set_look(static_cast<std::size_t>(id)); });
    buttons->addStretch(1);
    auto* zero = new_button("Set zero", "Take the last 2 s as the zero", Qt::Key_Z, left);
    connect(zero, &QPushButton::clicked, this, [this] {
        own_zero_ = true;
        inspector_.set_zero(player_.scans(), player_.now());
        show_overview();
        refresh();
    });
    buttons->addWidget(zero);
    layout->addLayout(buttons);

    board_view_ = new BoardView(left);
    connect(board_view_, &BoardView::selected, this, &Window::select);
    table_ = new SensorTable(left);
    connect(table_, &SensorTable::selected, this, &Window::select);
    pages_ = new QStackedWidget(left);
    pages_->addWidget(board_view_);
    pages_->addWidget(table_);
    layout->addWidget(pages_, 1);
    return left;
}

QWidget* Window::build_side() {
    auto* side = new QWidget(this);
    auto* layout = new_layout<QVBoxLayout>(side, 12);
    sensor_ = new QLabel(side);
    layout->addWidget(sensor_);
    axes_plot_ = new Plot(side);
    layout->addWidget(axes_plot_, 1);
    sensors_plot_ = new Plot(side);
    sensors_plot_->set_title("Change since the zero, all sensors [µT]");
    layout->addWidget(sensors_plot_, 1);
    findings_ = new QLabel(side);
    connect(findings_, &QLabel::linkActivated, this,
            [this](const QString& sensor) { select(sensor.toUInt()); });
    layout->addWidget(findings_);
    return side;
}

QWidget* Window::build_player() {
    auto* player = new QWidget(this);
    auto* layout = new_layout<QHBoxLayout>(player, 6);
    play_ = new_button("Play", "Play or stop", Qt::Key_Space, player);
    play_->setCheckable(true);
    connect(play_, &QPushButton::clicked, this, [this](bool on) {
        on ? player_.play() : player_.pause();
        refresh();
    });
    layout->addWidget(play_, 0, Qt::AlignTop);

    timeline_ = new Timeline(player);
    connect(timeline_, &Timeline::moved, this, &Window::go_to);
    layout->addWidget(timeline_, 1);

    speed_ = new QComboBox(player);
    speed_->setFocusPolicy(Qt::NoFocus);
    speed_->setToolTip("Speed");
    for (const double speed : {0.1, 0.5, 1.0, 2.0, 5.0, 20.0}) {
        speed_->addItem(QString("%1×").arg(speed), speed);
    }
    speed_->setCurrentText("1×");
    layout->addWidget(speed_, 0, Qt::AlignTop);

    live_ = new_button("Live", "Go to the end, and stay there while the file grows", Qt::Key_End,
                       player);
    live_->setCheckable(true);
    connect(live_, &QPushButton::clicked, this, [this](bool on) {
        on ? player_.follow() : player_.pause();
        refresh();
    });
    layout->addWidget(live_, 0, Qt::AlignTop);
    return player;
}

/// The keys that have no button.
void Window::add_keys() {
    const auto on_key = [this](const QKeySequence& key, auto action) {
        connect(new QShortcut(key, this), &QShortcut::activated, this, action);
    };
    on_key(Qt::Key_Left, [this] { go_to(seconds(player_.now()) - 1); });
    on_key(Qt::Key_Right, [this] { go_to(seconds(player_.now()) + 1); });
    on_key(Qt::Key_PageUp, [this] { go_to(seconds(player_.now()) - 10); });
    on_key(Qt::Key_PageDown, [this] { go_to(seconds(player_.now()) + 10); });
    on_key(Qt::Key_Home, [this] { go_to(0); });
    on_key(QKeySequence::Quit, [] { QApplication::quit(); });
}

// --------------------------------------------------------------------- the recording and the moment

void Window::ask_for_recording() {
    const QString path =
        QFileDialog::getOpenFileName(this, "Open a recording", {}, "Recordings (*.bsr)");
    if (path.isEmpty()) {
        return;
    }
    auto recording = Recording::open(path.toStdString());
    if (!recording) {
        QMessageBox::warning(this, "magarray-view", QString::fromStdString(recording.error()));
        return;
    }
    Player player(std::move(*recording));
    player.play();
    set_recording(std::move(player), path);
}

void Window::set_recording(Player player, const QString& path) {
    player_ = std::move(player);
    show_recording(path);
}

void Window::show_recording(const QString& path) {
    const pl::record::Reader& recording = player_.recording().file();
    const auto started = std::chrono::floor<std::chrono::seconds>(recording.started_at());
    const QFileInfo file(path);
    title_->setText(QString("<b style='font-size:large'>%1</b> &nbsp; started %2 &nbsp; %3")
                        .arg(file.fileName().toHtmlEscaped(),
                             QString::fromStdString(std::format("{:%F %T} UTC", started)),
                             file.path() == "." ? "" : "in " + file.path().toHtmlEscaped()));
    title_->setToolTip(QString::fromStdString(recording.note()).toHtmlEscaped());
    setWindowTitle(file.fileName() + " – magarray-view");
    list_boards();
    show_board();
}

void Window::list_boards() {
    boards_->clear();
    for (const auto& [id, scans] : player_.recording().boards()) {
        boards_->addItem(QString("Board %1").arg(id), id);
    }
    boards_->setCurrentIndex(boards_->findData(player_.board().value_or(0)));
    boards_->setVisible(boards_->count() > 1);
}

/// Begins afresh with the board that the player has chosen.
void Window::show_board() {
    inspector_ = Inspector(microtesla_per_count_);
    own_zero_ = false;
    set_default_zero();
    show_overview();
    refresh();
}

void Window::set_default_zero() {
    inspector_.set_zero(player_.scans(), std::min(player_.start() + kDefaultZero, player_.end()));
}

void Window::show_overview() {
    timeline_->set_overview(overview(player_.scans(), inspector_), seconds(player_.end()));
}

double Window::seconds(Time t) const {
    return std::chrono::duration<double>(t - player_.start()).count();
}

void Window::go_to(double seconds) {
    const std::chrono::duration<double> from_start(seconds);
    player_.go_to(player_.start() + std::chrono::duration_cast<Time::duration>(from_start));
    refresh();
}

void Window::tick() {
    const auto now = std::chrono::steady_clock::now();
    const auto passed = (now - std::exchange(last_tick_, now)) * speed_->currentData().toDouble();
    const bool grew = player_.read_on();
    if (grew) {
        take_new_data();
    }
    if (player_.advance(std::chrono::duration_cast<Time::duration>(passed)) || grew) {
        refresh();
    }
}

void Window::take_new_data() {
    if (boards_->count() < std::ssize(player_.recording().boards())) {
        list_boards();
    }
    if (!own_zero_ && inspector_.zero_time() < player_.start() + kDefaultZero) {
        set_default_zero();
    }
    // Every second is enough to see, and it takes 15 ms in a recording of 90 minutes.
    if (seconds(player_.end()) >= timeline_->length() + 1) {
        show_overview();
    }
}

// --------------------------------------------------------------------------------- what it shows

void Window::set_dark(bool dark) {
    dark_ = dark;
    QApplication::setPalette(qt_palette(theme()));
    setStyleSheet(style_sheet(theme()));
    board_view_->set_theme(theme());
    axes_plot_->set_theme(theme());
    sensors_plot_->set_theme(theme());
    timeline_->set_theme(theme());
    refresh();
}

void Window::set_look(std::size_t index) {
    look_ = &looks()[index];
    looks_->button(static_cast<int>(index))->setChecked(true);
    board_view_->set_look(*look_);
    refresh();
}

void Window::select(std::size_t sensor) {
    selected_ = sensor;
    board_view_->select(sensor);
    table_->select(sensor);
    refresh();
}

void Window::refresh() {
    const auto values = inspector_.at(player_.scans(), player_.now());
    board_view_->set_values(values, notice());
    if (pages_->currentWidget() == table_) {
        table_->set_values(values);
    }
    sensor_->setText(sensor_text(values, selected_, theme()));
    findings_->setText(findings_text(values, theme()));
    show_axes();
    show_changes();
    show_status();

    const bool playing = player_.state() == Player::State::playing;
    play_->setChecked(playing);
    play_->setText(playing ? "Stop" : "Play");
    live_->setChecked(player_.state() == Player::State::following);
    timeline_->set_positions(seconds(player_.now()), seconds(inspector_.zero_time()));
}

/// What to say when there is nothing to show.
QString Window::notice() const {
    if (player_.recording().report().bytes == 0) {
        return "Nothing has arrived yet";
    }
    if (player_.scans().empty()) {
        return "Bytes arrive, but no messages of a board. Check its wires, ground and power";
    }
    return "The board was not heard at this moment";
}

void Window::show_axes() {
    static constexpr std::array kNames{"x", "y", "z"};
    constexpr double kLeastWidth = 4;  // uT, ten times the noise
    const Vector zero = look_->as_read ? Vector{} : inspector_.zero()[selected_];
    auto traces = axes_traces(player_.scans(), player_.now(), inspector_, selected_, zero);
    const auto line = [](const char* name, const QColor& color, Trace& points) {
        return Line{.name = name, .color = color, .points = std::move(points)};
    };
    auto lines = std::views::zip_transform(line, kNames, theme().axes, traces) |
                 std::ranges::to<std::vector>();
    const ValueAxis axis = fitting_axis(lines, kLeastWidth);
    axes_plot_->set_title(QString("Sensor %1, %2 [µT]")
                              .arg(selected_)
                              .arg(look_->as_read ? "field" : "change since the zero"));
    axes_plot_->show_lines(std::move(lines), axis);
}

void Window::show_changes() {
    auto traces = change_traces(player_.scans(), player_.now(), inspector_);
    const auto line = [this](Trace& points) {
        return Line{.color = theme().quiet, .points = std::move(points)};
    };
    auto lines = traces | std::views::transform(line) | std::ranges::to<std::vector>();
    lines[selected_].name = QString("sensor %1").arg(selected_);
    lines[selected_].color = theme().axes[0];
    std::swap(lines[selected_], lines.back());  // the last one lies on top
    auto noise = inspector_.zero_noise();
    std::ranges::sort(noise);
    sensors_plot_->show_lines(std::move(lines), {.low = 0.1, .high = 1000, .step = 0},
                              noise[kSensors / 2], "noise of one reading");
}

void Window::show_status() {
    const LineReport report = player_.recording().report();
    const auto last_second = between(player_.scans(), player_.now() - 1s, player_.now());
    status_->setText(QString("%1 scans in the last second   ·   whole recording: %2 scans, "
                             "%3 lost, %4 checksum errors, %5 bytes outside of any message")
                         .arg(last_second.size())
                         .arg(report.scans)
                         .arg(report.lost_scans)
                         .arg(report.frames.checksum)
                         .arg(report.frames.skipped_bytes));
}
