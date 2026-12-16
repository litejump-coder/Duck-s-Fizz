#pragma once
// The two Windows-only parts, behind small interfaces so the rest builds and tests anywhere.

#include "Canvas.h"

#include <memory>
#include <string>
#include <vector>

namespace dfz
{
/** SteamVR overlays: layer 0 is the grid, 1 the mastering panel, 2.. the tracks. */
class VrOutput
{
public:
    virtual ~VrOutput() = default;

    /** Tries to connect to SteamVR. Safe to call repeatedly; returns true while connected. */
    virtual bool connect() = 0;
    virtual bool isConnected() const = 0;

    virtual void submit (int layer, const Canvas& canvas) = 0;
    virtual void hide (int layer) = 0;

    /** Puts the display in front of where the headset is looking now. */
    virtual void recentre() = 0;

    /** Handles SteamVR events. Returns false if SteamVR asked us to quit. */
    virtual bool poll() = 0;

    static std::unique_ptr<VrOutput> create();
};

/** The desktop window: shows the same picture, handy without a headset or for Virtual Desktop mirroring. */
class PreviewWindow
{
public:
    virtual ~PreviewWindow() = default;

    /** Pumps window messages. Returns false once the window is closed. */
    virtual bool pump() = 0;
    virtual void show (const Canvas& image) = 0;
    virtual void setStatus (const std::string& text) = 0;

    enum class Command { recentre, levelUp, levelDown, zoomIn, zoomOut };

    /** Keys pressed since last time: in the window, or with Ctrl+Alt from anywhere (also while in VR). */
    virtual std::vector<Command> takeCommands() = 0;

    static std::unique_ptr<PreviewWindow> create (int width, int height);
};
} // namespace dfz
