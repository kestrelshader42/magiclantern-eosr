// Both memory tests use the same camera. Its clock moves only when the check sleeps.
// The user follows the instructions on the screen. Only the test can change the camera's memory.
#ifndef CINE_FAKE_MEMORY_CAMERA_H
#define CINE_FAKE_MEMORY_CAMERA_H

#include <gmock/gmock.h>
#include <algorithm>
#include <array>
#include <cstdarg>
#include <cstdio>
#include <functional>
#include <iomanip>
#include <optional>
#include <set>
#include <string>
#include <vector>

extern "C" {
#include "cine_waveform.h"

char camera_name[] = CINE_CAMERA;
char firmware[] = CINE_FIRMWARE;
char build_version[] = "Nightly";
char build_id[] = "1d4656d6c";
int cine_unchanged_build;
}

enum Ask { WIFI_MENU, PLAYBACK, CLIP, NOTHING };
enum class BlockContents { SameWords, DifferentWords };

constexpr uint32_t addresses[] = CINE_MEMORY;
constexpr uint32_t block_bytes = 8192;
constexpr uint32_t block_words = block_bytes / sizeof(uint32_t);
constexpr uint32_t block_count = (addresses[1] - addresses[0]) / block_bytes;

class Memory {
public:
    Memory() : words(block_count * block_words)
    {
        for (uint32_t block = 0; block < block_count; ++block)
            fill_block(block, block % 2 ? BlockContents::DifferentWords : BlockContents::SameWords);
    }

    void fill_block(uint32_t block, BlockContents contents)
    {
        const uint32_t first = block * block_words;
        for (uint32_t i = first; i < first + block_words; ++i)
            words[i] = contents == BlockContents::SameWords ? 0x55555555u : i * 0x9E3779B9u;
    }

    const uint32_t *read(uint32_t address)
    {
        reads.insert(address);
        if (address < addresses[0] || address > addresses[1] - block_bytes || address % block_bytes)
            return words.data();  // Keep the read safe so TearDown can report its address.
        return &words[(address - addresses[0]) / sizeof(uint32_t)];
    }

    void flip_after(int ms, uint32_t word, uint32_t bits = 1)
    {
        writes.push_back({ms, word, bits});
    }

    void advance(int ms)
    {
        for (auto &write : writes)
        {
            write.remaining -= ms;
            if (write.remaining <= 0)
                words.at(write.word) ^= write.bits;
        }
        writes.erase(std::remove_if(writes.begin(), writes.end(), finished), writes.end());
    }

    std::set<uint32_t> reads;
    std::vector<uint32_t> words;

private:
    struct Write {
        int remaining;
        uint32_t word;
        uint32_t bits;
    };
    static bool finished(const Write &write) { return write.remaining <= 0; }
    std::vector<Write> writes;
};

class Clock {
public:
    int now = 0;

    // The camera carries on while the task that checks the memory is asleep.
    void miss(Ask visit, int after_arrival, int duration)
    {
        gap = Gap{visit, after_arrival, duration};
    }

    void advance(int ms, Ask visit, int arrival)
    {
        now += ms;
        if (gap && visit == gap->visit && now >= arrival + gap->after_arrival)
        {
            now += gap->duration;
            gap.reset();
        }
    }

private:
    struct Gap {
        Ask visit;
        int after_arrival;
        int duration;
    };
    std::optional<Gap> gap;
};

class User {
public:
    void never_opens(Ask visit) { stays(visit, 0); }
    void stays(Ask visit, int ms) { plan[visit].duration = ms; }
    void comes_and_goes(Ask visit) { plan[visit].in_pieces = true; }
    void ends_check_after_prompt(Ask visit, int ms) { plan[visit].stop_after_ms = ms; }

    bool ends_check(int now)
    {
        waited_ms = now - prompt_at;
        stopped = stop_at && now >= *stop_at;
        return stopped;
    }

    bool confirms(int visit)
    {
        ++questions;
        return visit != WIFI_MENU || wifi_connected;
    }

    void begin()
    {
        prompts.clear();
        asked = NOTHING;
        stop_at.reset();
        stopped = false;
    }

    void hear(const std::string &text, int now)
    {
        if (text == "Wait" || (!prompts.empty() && prompts.back() == text))
            return;
        prompts.push_back(text);
        prompt_at = now;
        arrival = now + 2000;
        if (text == "Canon's menu opens: connect with Wi-Fi there, then come back here")
            asked = WIFI_MENU;
        else if (text == "Playback. Please do not touch")
            asked = PLAYBACK;
        else if (text == "A short clip. Please do not touch")
            asked = CLIP;
        else
        {
            ADD_FAILURE() << "Unexpected instruction: " << text;
            return;
        }
        auto &delay = plan[asked].stop_after_ms;
        if (delay)
        {
            stop_at = now + *delay;
            delay.reset();
        }
    }

    Ask activity(int now) const
    {
        if (asked == NOTHING || now < arrival)
            return NOTHING;
        const int elapsed = now - arrival;
        const auto &visit = plan[asked];
        if (elapsed >= visit.duration || (visit.in_pieces && elapsed / 1000 % 2))
            return NOTHING;
        return asked;
    }

    bool wifi_connected = true;
    bool stopped = false;
    int waited_ms = 0;
    int questions = 0;
    std::vector<std::string> prompts;
    Ask asked = NOTHING;
    int arrival = 0;

private:
    struct Visit {
        int duration = 7000;
        bool in_pieces = false;
        std::optional<int> stop_after_ms;
    };
    std::array<Visit, CINE_MEMORY_ASKS> plan{};
    int prompt_at = 0;
    std::optional<int> stop_at;
};

class Camera {
public:
    inline static Camera *current;
    Clock clock;
    Memory memory;
    User user;
    Ask activity = NOTHING;
    bool own_menu = false;
    bool closing_file = false;
    std::string log;
    std::vector<std::string> misplaced_text;
    std::function<void(int visit)> after_visit = [](int) {};

    void say(const std::string &text)
    {
        if (activity != NOTHING)
            misplaced_text.push_back(text + " at " + std::to_string(clock.now) + " ms");
        user.hear(text, clock.now);
    }

    void advance(int ms)
    {
        const int before = clock.now;
        clock.advance(ms, user.asked, user.arrival);
        memory.advance(clock.now - before);
        const Ask next = user.activity(clock.now);
        if (activity == CLIP && next != CLIP)
            file_closed_at = clock.now + 1500;
        activity = next;
        closing_file = clock.now < file_closed_at;
        if (change && user.asked == change->visit && clock.now >= user.arrival + change->offset)
        {
            memory.words[0] ^= 0x10;
            change.reset();
        }
    }

    // Time counts from the start of the user's visit. A negative offset means before it begins.
    void change_bit_at(Ask visit, int offset)
    {
        change = Change{visit, offset};
    }

private:
    struct Change {
        Ask visit;
        int offset;
    };
    std::optional<Change> change;
    int file_closed_at = 0;
};

extern "C" {
int camera_time_ms(void) { return Camera::current->clock.now; }
void camera_sleep(int ms) { Camera::current->advance(ms); }
int camera_shows_own_menu(void) { return Camera::current->own_menu; }
int camera_is_recording(void) { return Camera::current->activity == CLIP; }
uint32_t cine_camera_is_busy(void) { return Camera::current->closing_file; }
int camera_gui_mode(int playback, int menu)
{
    if (Camera::current->activity == PLAYBACK)
        return playback;
    if (Camera::current->activity == WIFI_MENU)
        return menu;
    return 0;
}

const volatile uint32_t *camera_read_block(uint32_t address)
{
    return Camera::current->memory.read(address);
}

static void say(const char *text) { Camera::current->say(text); }
static int sure(int visit)
{
    Camera::current->after_visit(visit);
    return Camera::current->user.confirms(visit);
}
static int ended()
{
    return Camera::current->user.ends_check(Camera::current->clock.now);
}
static void note(const char *format, ...)
{
    char line[200] = {};
    va_list values;
    va_start(values, format);
    const int length = vsnprintf(line, sizeof(line), format, values);
    va_end(values);
    EXPECT_GE(length, 0);
    EXPECT_LT(length, static_cast<int>(sizeof(line)));
    Camera::current->log += line;
}
}

class MemoryCheck : public testing::Test {
protected:
    Camera camera;
    User &user = camera.user;
    Memory &memory = camera.memory;
    Clock &clock = camera.clock;

    void SetUp() override { Camera::current = &camera; }

    const char *check()
    {
        const cine_memory_host host = {say, note, nullptr, ended, sure};
        camera.log.clear();
        user.begin();
        return cine_memory_watch_changes(&host);
    }

    // The page keeps the build setting when the camera loses its record of the check.
    void power_off_and_on() { cine_memory = {}; }

    void TearDown() override
    {
        EXPECT_THAT(camera.misplaced_text, testing::IsEmpty());
        for (const uint32_t address : memory.reads)
        {
            SCOPED_TRACE(testing::Message() << "Read an 8 KB block at 0x" << std::hex << address);
            EXPECT_GE(address, addresses[0]);
            EXPECT_LE(address, addresses[1] - block_bytes);
            EXPECT_EQ(address % block_bytes, 0u);
        }
        Camera::current = nullptr;
    }
};
#endif
