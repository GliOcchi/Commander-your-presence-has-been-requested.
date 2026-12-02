#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

namespace normandy {

class PhraseOrder {
public:
    static constexpr std::size_t phraseCount = 8;
    static constexpr std::size_t repeatGap = 5;

    template<class Generator>
    std::size_t next(Generator& generator) {
        std::array<std::size_t, phraseCount> choices{};
        std::size_t count = 0;
        for (std::size_t i = 0; i < phraseCount; ++i) {
            if (std::find(recent.begin(), recent.end(), i) == recent.end()) choices[count++] = i;
        }
        const auto phrase = choices[std::uniform_int_distribution<std::size_t>(0, count - 1)(generator)];
        recent[cursor] = phrase;
        cursor = (cursor + 1) % recent.size();
        return phrase;
    }

private:
    std::array<std::size_t, repeatGap> recent{phraseCount, phraseCount, phraseCount, phraseCount, phraseCount};
    std::size_t cursor{};
};

using Time = std::uint64_t;

inline float progress(Time now, Time start, Time duration) {
    return now > start ? std::min(1.0f, static_cast<float>(now - start) / static_cast<float>(duration)) : 0.0f;
}

inline float easeOut(float t) {
    const auto remaining = 1.0f - t;
    return 1.0f - remaining * remaining * remaining;
}

struct Toast {
    static constexpr Time fadeIn = 360;
    static constexpr Time hold = 6000;
    static constexpr Time fadeOut = 720;

    std::wstring text;
    std::uint64_t serial{};
    int key{};
    Time start{};
    Time fadeAt{};
    Time movedAt{};
    float from{}, target{};
    int rows{1};

    float position(Time now) const { return from + (target - from) * easeOut(progress(now, movedAt, fadeIn)); }
    float opacity(Time now) const {
        return easeOut(progress(now, start, fadeIn)) * (1.0f - progress(now, fadeAt, fadeOut));
    }
};

// Restack older notices when a new one slides in.
class ToastStack {
public:
    static constexpr std::size_t capacity = 12;
    static constexpr int query = -2;

    void push(std::wstring text, int key, Time now, int rows = 1, Time hold = Toast::hold) {
        std::erase_if(items, [key](const auto& toast) { return toast.key == key; });
        if (items.size() == capacity) items.pop_back();
        items.insert(items.begin(), Toast{std::move(text), ++serial, key, now, now + Toast::fadeIn + hold,
            now, -0.65f, 0.0f, rows});
        layout(now);
    }

    void dismiss(int key, Time now) {
        for (auto& toast : items) {
            if (toast.key == key) toast.fadeAt = std::min(toast.fadeAt, now);
        }
    }

    void advance(Time now) {
        const auto removed = std::erase_if(items, [now](const auto& toast) { return now >= toast.fadeAt + Toast::fadeOut; });
        if (removed) layout(now);
    }

    void clear() { items.clear(); }
    const std::vector<Toast>& entries() const { return items; }

private:
    void layout(Time now) {
        float row = 0;
        for (auto& toast : items) {
            if (toast.target != row) {
                toast.from = toast.position(now);
                toast.target = row;
                toast.movedAt = now;
            }
            row += static_cast<float>(toast.rows);
        }
    }

    std::uint64_t serial{};
    std::vector<Toast> items;
};

} // namespace normandy
