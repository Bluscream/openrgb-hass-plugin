// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "ColorMapping.h"

#include <QHash>
#include <QList>
#include <QString>
#include <cstdint>
#include <mutex>
#include <optional>

namespace hass
{

struct QueuedCommand
{
    QString      entityId;
    LightCommand command;
};

// Latest-wins command buffer with a per-light rate limit.
//
// OpenRGB effects push colours at 30-60 fps from their own threads; Zigbee and cloud
// lights cope with roughly one or two commands per second. submit() only remembers the
// newest command per light; takeDue() hands out at most one command per light per
// interval and drops commands identical to the last one sent. Thread-safe.
class CommandQueue
{
public:
    explicit CommandQueue(int minIntervalMs);

    void setMinInterval(int minIntervalMs);
    void submit(const QString& entityId, const LightCommand& command);

    // Commands whose light has not been sent anything for minIntervalMs, as of nowMs.
    [[nodiscard]] QList<QueuedCommand> takeDue(std::int64_t nowMs);

    // Forget what was sent to a light (e.g. after HA changed it), so the next command goes out.
    void invalidate(const QString& entityId);
    void remove(const QString& entityId);
    void clear();

    [[nodiscard]] bool hasPending() const;

private:
    struct Slot
    {
        std::optional<LightCommand> pending;
        std::optional<LightCommand> lastSent;
        std::int64_t                lastSentMs = 0;
        bool                        everSent   = false;
    };

    mutable std::mutex    mutex_;
    QHash<QString, Slot>  slots_;
    int                   minIntervalMs_;
};

}
