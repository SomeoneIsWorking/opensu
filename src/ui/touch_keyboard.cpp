#include "touch_keyboard.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "gpu2d/fingerprint.hpp"
#include "keyboard_letters.hpp"

namespace opensu::ui {
namespace {

constexpr float keyHeightDp = 40.0F;
constexpr float widestUnitDp = 64.0F;
constexpr float stripHeightDp = 30.0F;
constexpr float gapDp = 4.0F;
constexpr float marginDp = 6.0F;
constexpr int keyRows = 4;
/// However large the player makes it, this much of the screen at most.
constexpr float largestShare = 0.62F;
/// The keys beside the letters, in letter widths: Escape and Backspace, Shift and the last column.
constexpr float sidesUnits = 3.0F;
constexpr float toolDp = 44.0F;
/// The tool that says what it does in words.
constexpr float wordToolDp = 88.0F;
constexpr float handleDp = 72.0F;

struct RowKey {
    TouchKey key;
    float width;
    std::string_view plain{};
    std::string_view capital{};
};

using Row = std::vector<RowKey>;

RowKey character(std::string_view plain, std::string_view capital) {
    return {.key = TouchKey::Character, .width = 1.0F, .plain = plain, .capital = capital};
}

void addLetters(Row& row, std::span<const Letter> letters) {
    for (const Letter& letter : letters) {
        row.push_back(character(letter.plain, letter.capital));
    }
}

// The digits and signs, as many a row as English has letters.
constexpr std::array<Letter, 10> signsTop{{{"1", "1"},
                                           {"2", "2"},
                                           {"3", "3"},
                                           {"4", "4"},
                                           {"5", "5"},
                                           {"6", "6"},
                                           {"7", "7"},
                                           {"8", "8"},
                                           {"9", "9"},
                                           {"0", "0"}}};
constexpr std::array<Letter, 9> signsMiddle{{{"@", "["},
                                             {"#", "]"},
                                             {"$", "{"},
                                             {"%", "}"},
                                             {"&", "<"},
                                             {"*", ">"},
                                             {"(", "|"},
                                             {")", "~"},
                                             {"+", "^"}}};
constexpr std::array<Letter, 7> signsBottom{
    {{"_", "`"}, {"=", "€"}, {"/", "£"}, {"\\", "°"}, {":", "§"}, {";", "¿"}, {"\"", "¡"}}};

std::array<Row, keyRows> rowsOf(TouchKeyboard::Page page, input::KeyboardLanguage language,
                                bool system) {
    LetterRows letters{signsTop, signsMiddle, signsBottom};
    if (page == TouchKeyboard::Page::Letters) {
        letters = lettersOf(language);
    }
    std::array<Row, keyRows> rows;
    rows[0].push_back({.key = TouchKey::Escape, .width = 1.25F});
    addLetters(rows[0], letters[0]);
    rows[0].push_back({.key = TouchKey::Backspace, .width = 1.75F});
    rows[1].push_back({.key = TouchKey::Tab, .width = 1.5F});
    addLetters(rows[1], letters[1]);
    rows[1].push_back(character("'", "\""));
    rows[1].push_back({.key = TouchKey::Enter, .width = 1.5F});
    rows[2].push_back({.key = TouchKey::Shift, .width = 2.0F});
    addLetters(rows[2], letters[2]);
    rows[2].push_back(character(",", "!"));
    rows[2].push_back(character(".", "?"));
    rows[2].push_back({.key = TouchKey::Up, .width = 1.0F});
    rows[2].push_back(character("-", "_"));
    const float ends = 2.0F + 1.25F + (system ? 1.25F : 0.0F) + sidesUnits;
    rows[3].push_back({.key = TouchKey::Page, .width = 2.0F});
    rows[3].push_back({.key = TouchKey::Language, .width = 1.25F});
    if (system) {
        rows[3].push_back({.key = TouchKey::System, .width = 1.25F});
    }
    rows[3].push_back({.key = TouchKey::Space,
                       .width = static_cast<float>(letters[0].size()) + sidesUnits - ends});
    rows[3].push_back({.key = TouchKey::Left, .width = 1.0F});
    rows[3].push_back({.key = TouchKey::Down, .width = 1.0F});
    rows[3].push_back({.key = TouchKey::Right, .width = 1.0F});
    return rows;
}

/// A key that acts as its finger lands and again while it stays.
bool repeats(TouchKey key) noexcept {
    return key == TouchKey::Backspace || key == TouchKey::Left || key == TouchKey::Right ||
           key == TouchKey::Up || key == TouchKey::Down;
}

/// A key a sliding finger may change to: those that type one character.
bool slides(TouchKey key) noexcept {
    return key == TouchKey::Character || key == TouchKey::Space;
}

bool same(const TouchKeyPlace& a, const TouchKeyPlace& b) noexcept {
    return a.key == b.key && a.plain == b.plain;
}

Rect grown(const Rect& rect, float by) noexcept {
    return {rect.x - by, rect.y - by, rect.width + (2.0F * by), rect.height + (2.0F * by)};
}

bool holds(const Rect& rect, float x, float y) noexcept {
    return x >= rect.x && y >= rect.y && x < rect.right() && y < rect.bottom();
}

} // namespace

const TouchKeyPlace* TouchKeyboardLayout::at(float x, float y) const noexcept {
    for (const TouchKeyPlace& place : keys) {
        if (holds(grown(place.at, gapDp * unit * 0.5F), x, y)) {
            return &place;
        }
    }
    return nullptr;
}

void TouchKeyboard::setRoom(const Rect& room, float dp) noexcept {
    room_ = room;
    dp_ = dp;
}

void TouchKeyboard::setChoice(const input::KeyboardChoice& choice,
                              input::KeyboardLanguage system) noexcept {
    choice_ = choice;
    systemLanguage_ = system;
}

input::KeyboardLanguage TouchKeyboard::language() const noexcept {
    return choice_.language.value_or(systemLanguage_);
}

float TouchKeyboard::unit() const noexcept {
    const float tall = (static_cast<float>(keyRows) * keyHeightDp) + stripHeightDp +
                       (static_cast<float>(keyRows) * gapDp) + (2.0F * marginDp);
    const float asked = dp_ * static_cast<float>(choice_.size) / 100.0F;
    return std::min(asked, room_.height * largestShare / tall);
}

TouchKeyboardLayout TouchKeyboard::layout() const {
    TouchKeyboardLayout out;
    const float dp = unit();
    out.unit = dp;
    const float gap = gapDp * dp;
    const float margin = marginDp * dp;
    const float key = keyHeightDp * dp;
    const float strip = stripHeightDp * dp;
    const std::array<Row, keyRows> rows = rowsOf(page_, language(), system_);
    float units = 0.0F;
    for (const RowKey& place : rows[0]) {
        units += place.width;
    }
    const float across = std::min(room_.width, (units * widestUnitDp * dp) + (2.0F * margin));
    const float width = (across - (2.0F * margin) + gap) / units;
    const float height = strip + (static_cast<float>(keyRows) * (key + gap)) + (2.0F * margin);
    const float low = room_.bottom() - height;
    out.panel = Rect{room_.x + ((room_.width - across) * 0.5F),
                     std::clamp((top_ ? room_.y : low) + dragged_, room_.y, low), across, height};

    const float left = out.panel.x + margin;
    const float right = out.panel.right() - margin;
    float y = out.panel.y + margin;
    float end = right;
    const auto fromRight = [&](TouchKey what, float wide = wordToolDp) {
        end -= wide * dp;
        out.keys.push_back({.key = what, .at = Rect{end, y, wide * dp, strip}});
        end -= gap;
    };
    fromRight(TouchKey::Close, toolDp);
    fromRight(TouchKey::Settings, toolDp);
    if (settings_) {
        fromRight(TouchKey::Clearer);
        fromRight(TouchKey::Fainter);
        fromRight(TouchKey::Larger);
        fromRight(TouchKey::Smaller);
    } else {
        fromRight(TouchKey::HideTyping);
    }
    const float handle = handleDp * dp;
    out.keys.push_back({.key = TouchKey::Handle, .at = Rect{left, y, handle, strip}});
    const float line = left + handle + gap;
    out.keys.push_back({.key = TouchKey::Line, .at = Rect{line, y, end - line, strip}});
    y += strip + gap;
    for (const Row& row : rows) {
        float x = left;
        for (const RowKey& place : row) {
            out.keys.push_back({.key = place.key,
                                .plain = place.plain,
                                .capital = place.capital,
                                .at = Rect{x, y, (place.width * width) - gap, key}});
            x += place.width * width;
        }
        y += key + gap;
    }
    return out;
}

void TouchKeyboard::open(std::optional<bool> top) noexcept {
    open_ = true;
    top_ = top.value_or(top_);
    dragged_ = 0.0F;
    shift_ = Shift::Off;
    page_ = Page::Letters;
    settings_ = false;
    hidden_ = false;
    typed_.clear();
    holds_.clear();
    glows_.clear();
}

void TouchKeyboard::close() noexcept {
    open_ = false;
    typed_.clear();
    holds_.clear();
    glows_.clear();
}

void TouchKeyboard::echo(std::string_view typed) {
    typed_.append(typed);
}

void TouchKeyboard::echoErase() noexcept {
    eraseLast(typed_);
}

void TouchKeyboard::press(const TouchKeyPlace& place, Clock::time_point now,
                          std::vector<TouchPress>& out) {
    glows_.push_back({.place = place, .until = now + glow});
    switch (place.key) {
    case TouchKey::Character:
        out.push_back({.key = place.key,
                       .typed = std::string{shift_ == Shift::Off ? place.plain : place.capital}});
        if (shift_ == Shift::Once) {
            shift_ = Shift::Off;
        }
        return;
    case TouchKey::Space:
        out.push_back({.key = place.key, .typed = " "});
        return;
    case TouchKey::Shift:
        if (shift_ == Shift::Once && now - shifted_ < lockWithin) {
            shift_ = Shift::Locked;
        } else {
            shift_ = shift_ == Shift::Off ? Shift::Once : Shift::Off;
        }
        shifted_ = now;
        return;
    case TouchKey::Page:
        page_ = page_ == Page::Letters ? Page::Signs : Page::Letters;
        shift_ = Shift::Off;
        return;
    case TouchKey::HideTyping:
        hidden_ = !hidden_;
        return;
    case TouchKey::Settings:
        settings_ = !settings_;
        return;
    case TouchKey::Handle:
    case TouchKey::Line:
        return;
    case TouchKey::Smaller:
    case TouchKey::Larger:
        choice_.size =
            std::clamp(choice_.size + (place.key == TouchKey::Larger ? input::keyboardSizeStep
                                                                     : -input::keyboardSizeStep),
                       input::minKeyboardSize, input::maxKeyboardSize);
        break;
    case TouchKey::Clearer:
    case TouchKey::Fainter:
        choice_.seeThrough = std::clamp(choice_.seeThrough + (place.key == TouchKey::Fainter
                                                                  ? input::seeThroughStep
                                                                  : -input::seeThroughStep),
                                        input::minSeeThrough, input::maxSeeThrough);
        break;
    case TouchKey::Language:
        choice_.language = input::nextOf(language());
        break;
    default:
        break;
    }
    // What the keyboard alone minds is done; its owner does the rest, or keeps what was chosen.
    out.push_back({.key = place.key});
}

void TouchKeyboard::let(Hold& hold, Clock::time_point now, std::vector<TouchPress>& out) {
    if (!hold.done) {
        hold.done = true;
        press(hold.place, now, out);
    }
}

std::vector<TouchPress> TouchKeyboard::follow(std::span<const touch::Finger> fingers,
                                              Clock::time_point now) {
    std::vector<TouchPress> out;
    std::erase_if(glows_, [now](const Glow& glowing) {
        return now >= glowing.until;
    });
    if (!open_) {
        return out;
    }
    for (const touch::Finger& finger : fingers) {
        const auto held = std::ranges::find(holds_, finger.id, &Hold::finger);
        const TouchKeyboardLayout keys = layout();
        if (finger.phase == touch::Finger::Phase::Down) {
            const TouchKeyPlace* place = keys.at(finger.x, finger.y);
            if (place == nullptr) {
                continue;
            }
            // The next finger lands before this one lifts when two thumbs type fast.
            for (Hold& other : holds_) {
                if (slides(other.place.key)) {
                    let(other, now, out);
                }
            }
            Hold hold{.finger = finger.id,
                      .place = *place,
                      .next = now + repeatDelay,
                      .from = finger.y - dragged_};
            if (!slides(place->key)) {
                let(hold, now, out);
            }
            holds_.push_back(hold);
            continue;
        }
        if (held == holds_.end()) {
            continue;
        }
        if (held->place.key == TouchKey::Handle) {
            dragged_ = finger.y - held->from;
            if (finger.phase == touch::Finger::Phase::Up) {
                top_ = layout().panel.centreY() < room_.centreY();
                dragged_ = 0.0F;
            }
        } else if (slides(held->place.key) && !held->done) {
            const TouchKeyPlace* place = keys.at(finger.x, finger.y);
            if (place != nullptr && slides(place->key)) {
                held->place = *place;
            }
        }
        if (finger.phase == touch::Finger::Phase::Up) {
            if (slides(held->place.key)) {
                let(*held, now, out);
            }
            holds_.erase(held);
        }
    }
    for (Hold& hold : holds_) {
        if (repeats(hold.place.key) && now >= hold.next) {
            hold.next = now + repeatStep;
            press(hold.place, now, out);
        }
    }
    return out;
}

bool TouchKeyboard::held(const TouchKeyPlace& place) const noexcept {
    return std::ranges::any_of(holds_, [&place](const Hold& hold) {
        return same(hold.place, place);
    });
}

bool TouchKeyboard::lit(const TouchKeyPlace& place, Clock::time_point now) const noexcept {
    return held(place) || std::ranges::any_of(glows_, [&](const Glow& glowing) {
               return now < glowing.until && same(glowing.place, place);
           });
}

std::uint64_t TouchKeyboard::print() const {
    gpu2d::Fingerprint out;
    out.add(open_);
    out.add(top_);
    out.add(dragged_);
    out.add(static_cast<int>(shift_));
    out.add(static_cast<int>(page_));
    out.add(settings_);
    out.add(hidden_);
    out.add(std::string_view{typed_});
    out.add(choice_.size);
    out.add(choice_.seeThrough);
    out.add(static_cast<int>(language()));
    // One that has just stopped glowing is drawn once more.
    out.add(static_cast<int>(glows_.size()));
    return out.value();
}

bool TouchKeyboard::moving() const noexcept {
    return !holds_.empty() || !glows_.empty();
}

} // namespace opensu::ui
