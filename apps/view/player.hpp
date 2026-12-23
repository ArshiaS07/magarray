// A recording that plays: one of its boards, and the moment that is looked at.
#pragma once

#include "../recording.hpp"

#include <magarray/scans.hpp>

#include <cstdint>
#include <optional>
#include <span>

class Player {
public:
    enum class State {
        paused,
        playing,
        following,  ///< stays at the end while the file grows
    };

    /// Stands at the beginning of the first board.
    explicit Player(Recording recording);

    /// Reads what the file has got meanwhile. False if there was nothing.
    bool read_on();

    const Recording& recording() const { return recording_; }

    /// The board that is looked at. Nothing as long as none was heard.
    std::optional<std::uint8_t> board() const { return board_; }

    /// Goes to the beginning of a board of the recording, or to its end when following.
    void choose_board(std::uint8_t id);

    /// All scans of the board, in the order of arrival.
    std::span<const magarray::Scan> scans() const;

    // The arrival of the first scan and of the last one. Without scans, both are the clock's epoch.
    magarray::Time start() const;
    magarray::Time end() const;

    magarray::Time now() const { return now_; }
    State state() const { return state_; }

    /// Goes to a moment of the recording, or to the end of it that is closer. Ends following.
    void go_to(magarray::Time moment);

    /// Plays on from here, or from the beginning if this is the end.
    void play();
    void follow();
    void pause();

    /// Lets time pass. True if this changed the moment or the state.
    bool advance(magarray::Time::duration passed);

private:
    void choose_first_board();

    Recording recording_;
    std::optional<std::uint8_t> board_;
    magarray::Time now_;
    State state_ = State::paused;
};
