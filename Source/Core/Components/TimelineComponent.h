#pragma once
#include "Core/Component.h"
#include "Core/Timeline.h"
#include <deque>
#include <set>
#include <string>
#include <vector>

namespace Elysium {
    struct TimelinePlayback {
        int id = 0;
        std::string timeline;       // a Timelines/ asset
        TimelineValues parameters;  // as given

        // Runtime, from when it starts.
        bool started = false;
        float time = 0.0f;          // seconds played
        std::vector<TimelineChannel> channels;
        std::set<std::string> fired;  // events play has passed
    };

    // Timelines queued to play on this entity and its children, one after another
    // (TimelineSystem plays the front one). Runtime only: scripts queue them (TimelinePlay).
    struct TimelineComponent {
        std::deque<TimelinePlayback> queue;
        int nextId = 1;

        // Queues `timeline`; returns its id.
        int Play(const std::string& timeline, TimelineValues parameters);
        // Ends it now, or takes it out of the queue. Fields keep the values it last wrote.
        void Stop(int id);
        bool Done(int id) const;
        // Whether play has passed its event `name`. A timeline that's done has passed them all,
        // so nothing waiting on one is left hanging when it's stopped or can't play.
        bool Fired(int id, const std::string& name) const;

        static constexpr const char* Name() { return "Timeline"; }
    };
}
