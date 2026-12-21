#pragma once
#include <deque>
#include <set>
#include <string>
#include <vector>
#include "Core/Component.h"
#include "Core/Timeline.h"

namespace Elysium {
struct TimelinePlayback {
    int id = 0;
    std::string timeline;
    TimelineValues parameters;

    bool started = false;
    float time = 0.0f;
    std::vector<TimelineChannel> channels;
    std::set<std::string> fired;
};

// Runtime only; scripts queue timelines with TimelinePlay. The front of the queue plays.
struct TimelineComponent {
    std::deque<TimelinePlayback> queue;
    int nextId = 1;

    int Play(const std::string& timeline, TimelineValues parameters);
    void Stop(int id);
    bool Done(int id) const;
    // A done timeline counts as having fired every event, so waiters never hang on a stopped one.
    bool Fired(int id, const std::string& name) const;

    static constexpr const char* Name() { return "Timeline"; }
};
}  // namespace Elysium
