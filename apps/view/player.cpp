#include "player.hpp"

#include <algorithm>
#include <utility>

using namespace magarray;

Player::Player(Recording recording) : recording_(std::move(recording)) {
    choose_first_board();
}

bool Player::read_on() {
    if (!recording_.update()) {
        return false;
    }
    if (!board_) {
        choose_first_board();
    }
    return true;
}

void Player::choose_first_board() {
    if (const auto& boards = recording_.boards(); !boards.empty()) {
        choose_board(boards.begin()->first);
    }
}

void Player::choose_board(std::uint8_t id) {
    board_ = id;
    now_ = state_ == State::following ? end() : start();
}

std::span<const Scan> Player::scans() const {
    return board_ ? std::span(recording_.boards().at(*board_)) : std::span<const Scan>{};
}

Time Player::start() const {
    return scans().empty() ? Time{} : scans().front().arrival;
}

Time Player::end() const {
    return scans().empty() ? Time{} : scans().back().arrival;
}

void Player::go_to(Time moment) {
    if (state_ == State::following) {
        state_ = State::paused;
    }
    now_ = std::clamp(moment, start(), end());
}

void Player::play() {
    if (now_ == end()) {
        now_ = start();
    }
    state_ = State::playing;
}

void Player::follow() {
    state_ = State::following;
    advance({});
}

void Player::pause() {
    state_ = State::paused;
}

bool Player::advance(Time::duration passed) {
    const auto before = std::pair(now_, state_);
    if (state_ == State::following) {
        now_ = end();
    } else if (state_ == State::playing) {
        now_ = std::min(now_ + passed, end());
        state_ = now_ == end() ? State::paused : State::playing;
    }
    return std::pair(now_, state_) != before;
}
