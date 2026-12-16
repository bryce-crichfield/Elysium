#include "Core/Components/TimelineComponent.h"
#include "Core/ComponentRegistry.h"

#include <algorithm>

namespace Elysium {

    int TimelineComponent::Play(const std::string& timeline, TimelineValues parameters) {
        TimelinePlayback playback;
        playback.id = nextId++;
        playback.timeline = timeline;
        playback.parameters = std::move(parameters);
        queue.push_back(std::move(playback));
        return queue.back().id;
    }

    void TimelineComponent::Stop(int id) {
        std::erase_if(queue, [id](const TimelinePlayback& p) { return p.id == id; });
    }

    bool TimelineComponent::Done(int id) const {
        return std::none_of(queue.begin(), queue.end(), [id](const TimelinePlayback& p) { return p.id == id; });
    }

    bool TimelineComponent::Fired(int id, const std::string& name) const {
        auto it = std::find_if(queue.begin(), queue.end(), [id](const TimelinePlayback& p) { return p.id == id; });
        return it == queue.end() || it->fired.count(name) > 0;
    }

    REGISTER_COMPONENT(TimelineComponent);
}
