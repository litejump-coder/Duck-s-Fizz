// Non-Windows builds (used for testing): no SteamVR and no window.
#include "Platform.h"

namespace dfz
{
namespace
{
    struct NoVr : VrOutput
    {
        bool connect() override { return false; }
        bool isConnected() const override { return false; }
        void submit (int, const Canvas&) override {}
        void hide (int) override {}
        void recentre() override {}
        bool poll() override { return true; }
    };

    struct NoWindow : PreviewWindow
    {
        bool pump() override { return true; }
        void show (const Canvas&) override {}
        void setStatus (const std::string&) override {}
        std::vector<Command> takeCommands() override { return {}; }
    };
}

std::unique_ptr<VrOutput> VrOutput::create() { return std::make_unique<NoVr>(); }
std::unique_ptr<PreviewWindow> PreviewWindow::create (int, int) { return std::make_unique<NoWindow>(); }
} // namespace dfz
