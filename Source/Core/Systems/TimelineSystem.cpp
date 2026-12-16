#include "Core/Systems/TimelineSystem.h"

#include "Core/Components/TimelineComponent.h"
#include "Core/Log.h"
#include "Core/Path.h"
#include "Core/SystemRegistry.h"
#include "Core/Timeline.h"
#include "Interfaces/IAssetService.h"

namespace Elysium::Systems {

TimelineSystem::TimelineSystem(Context context) : System(context) {}

void TimelineSystem::Update(float deltaTime) {
    auto& assets = services->Get<Services::IAssetService>();
    world->Query<TimelineComponent>([&](Entity entity, TimelineComponent& timelines) {
        while (!timelines.queue.empty()) {
            TimelinePlayback& playback = timelines.queue.front();
            const Path path(playback.timeline);
            const Timeline* timeline = assets.Get<Timeline>(path);

            if (!timeline) {
                if (requested_.insert(playback.timeline).second)
                    assets.LoadAsset<Timeline>(path);

                // Nothing left loading and it isn't in: it never will be.
                if (!assets.IsLoading()) {
                    LOG_ERRORF("TimelineSystem", "%s: can't load it", playback.timeline.c_str());
                    timelines.queue.pop_front();
                    continue;
                }
                return;
            }

            float from = playback.time;
            if (!playback.started) {
                std::string error;
                if (!BindTimeline(*world, entity, *timeline, playback.parameters, playback.channels, error)) {
                    LOG_ERRORF("TimelineSystem", "%s: %s", playback.timeline.c_str(), error.c_str());
                    timelines.queue.pop_front();
                    continue;
                }
                playback.started = true;
                from = -1.0f;  // so events at 0 fire
            } else {
                playback.time += deltaTime;
            }

            ApplyChannels(*world, entity, playback.channels, timeline->LocalTime(playback.time));
            timeline->ForEachEvent(from, playback.time, [&](const TimelineEvent& e) { playback.fired.insert(e.name); });

            if (!timeline->Finished(playback.time))
                return;
            timelines.queue.pop_front();
        }
    });
}

}  // namespace Elysium::Systems

REGISTER_SYSTEM(Elysium::Systems::TimelineSystem)
