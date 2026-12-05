// SPDX-License-Identifier: GPL-2.0-or-later
#include "CommandQueue.h"

#include "Settings.h"

#include <algorithm>

namespace hass
{

CommandQueue::CommandQueue(int minIntervalMs)
    : minIntervalMs_(std::clamp(minIntervalMs, Settings::kMinIntervalFloorMs, Settings::kMinIntervalCeilingMs))
{
}

void CommandQueue::setMinInterval(int minIntervalMs)
{
    const std::lock_guard lock(mutex_);
    minIntervalMs_ = std::clamp(minIntervalMs, Settings::kMinIntervalFloorMs, Settings::kMinIntervalCeilingMs);
}

void CommandQueue::submit(const QString& entityId, const LightCommand& command)
{
    const std::lock_guard lock(mutex_);
    Slot& slot = slots_[entityId];

    if(slot.lastSent && *slot.lastSent == command)
    {
        slot.pending.reset();   // back to what the light already shows
        return;
    }
    slot.pending = command;
}

QList<QueuedCommand> CommandQueue::takeDue(std::int64_t nowMs)
{
    const std::lock_guard lock(mutex_);
    QList<QueuedCommand>  due;

    for(auto it = slots_.begin(); it != slots_.end(); ++it)
    {
        Slot& slot = it.value();
        if(!slot.pending)
        {
            continue;
        }
        if(slot.everSent && nowMs - slot.lastSentMs < minIntervalMs_)
        {
            continue;
        }

        due.append({it.key(), *slot.pending});
        slot.lastSent   = std::move(slot.pending);
        slot.pending.reset();
        slot.lastSentMs = nowMs;
        slot.everSent   = true;
    }
    return due;
}

void CommandQueue::invalidate(const QString& entityId)
{
    const std::lock_guard lock(mutex_);
    const auto it = slots_.find(entityId);
    if(it != slots_.end())
    {
        it->lastSent.reset();
    }
}

void CommandQueue::remove(const QString& entityId)
{
    const std::lock_guard lock(mutex_);
    slots_.remove(entityId);
}

void CommandQueue::clear()
{
    const std::lock_guard lock(mutex_);
    slots_.clear();
}

bool CommandQueue::hasPending() const
{
    const std::lock_guard lock(mutex_);
    return std::any_of(slots_.cbegin(), slots_.cend(), [](const Slot& s) { return s.pending.has_value(); });
}

}
