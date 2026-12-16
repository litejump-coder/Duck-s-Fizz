// Duck's Fizz overlay: receives spectra from the Duck's Fizz Tap plugins in Cubase and
// shows them as SteamVR overlay layers (over any VR app, also through Virtual Desktop)
// and in a desktop preview window.
//
// Options:
//   --demo          fake Cubase tracks, to try it without Cubase
//   --png FILE      (testing) render a few seconds, save the preview as a PNG and exit
//   --no-vr         don't connect to SteamVR, preview window only
//   --range DB      level window height: 6, 30 (default), 60 or 90
//   --top DB        level at the top of the window (default 0)

#include "Demo.h"
#include "Draw.h"
#include "Net.h"
#include "Platform.h"
#include "Tracks.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <future>
#include <string>
#include <thread>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBIW_WINDOWS_UTF8
#include "stb_image_write.h"

#ifdef _WIN32
  #define WIN32_LEAN_AND_MEAN
  #include <windows.h>
  #include <mmsystem.h>
#endif

using namespace dfz;

namespace
{
    constexpr double framesPerSecond = 90.0;
    constexpr int gridLayer = 0, meterLayer = 1, firstTrackLayer = 2;

    constexpr int previewGap = 24;
    constexpr int previewWidth = Layout::width + previewGap + Layout::meterWidth;
    constexpr int previewHeight = Layout::meterHeight > Layout::height ? Layout::meterHeight : Layout::height;

    // The level window is remembered between runs (in %APPDATA%\DucksFizz\view.txt).
    std::string viewFile()
    {
#ifdef _WIN32
        if (const char* appData = std::getenv ("APPDATA"))
        {
            const std::string dir = std::string (appData) + "\\DucksFizz";
            CreateDirectoryA (dir.c_str(), nullptr);
            return dir + "\\view.txt";
        }
#endif
        return {};
    }

    void clampView()
    {
        Layout::rangeDb = std::clamp (Layout::rangeDb, 6.0f, 90.0f);
        Layout::topDb = std::clamp (Layout::topDb, -84.0f, 6.0f);
    }

    void loadView()
    {
        const auto path = viewFile();
        if (path.empty())
            return;

        if (FILE* f = std::fopen (path.c_str(), "r"))
        {
            float top, range;
            if (std::fscanf (f, "%f %f", &top, &range) == 2)
            {
                Layout::topDb = top;
                Layout::rangeDb = range;
            }
            std::fclose (f);
        }
    }

    void saveView()
    {
        const auto path = viewFile();
        if (path.empty())
            return;

        if (FILE* f = std::fopen (path.c_str(), "w"))
        {
            std::fprintf (f, "%g %g\n", (double) Layout::topDb, (double) Layout::rangeDb);
            std::fclose (f);
        }
    }

    void composePreview (Canvas& out, const Canvas& grid, const std::vector<std::pair<int, const Canvas*>>& layers,
                         const Canvas& meter)
    {
        out.clear ({ 0.02f, 0.02f, 0.03f, 1.0f });
        const int y0 = (previewHeight - Layout::height) / 2;
        out.composite (grid, 0, y0);

        // Draw the layers back to front, each nudged a little, to hint at the depth you see in VR.
        for (auto& [slot, canvas] : layers)
            out.composite (*canvas, slot * 2, y0 - slot * 2);

        out.composite (meter, Layout::width + previewGap, (previewHeight - Layout::meterHeight) / 2);
    }
}

int runApp (int argc, char** argv)
{
    bool demo = false, useVr = true;
    float rangeArg = 0, topArg = 1000;
    std::string pngPath;

    for (int i = 1; i < argc; ++i)
    {
        if (std::strcmp (argv[i], "--demo") == 0) demo = true;
        else if (std::strcmp (argv[i], "--no-vr") == 0) useVr = false;
        else if (std::strcmp (argv[i], "--png") == 0 && i + 1 < argc) pngPath = argv[++i];
        else if (std::strcmp (argv[i], "--range") == 0 && i + 1 < argc) rangeArg = (float) std::atof (argv[++i]);
        else if (std::strcmp (argv[i], "--top") == 0 && i + 1 < argc) topArg = (float) std::atof (argv[++i]);
    }

    const bool headless = ! pngPath.empty();

    loadView();
    if (rangeArg > 0) Layout::rangeDb = rangeArg;
    if (topArg < 999) Layout::topDb = topArg;
    clampView();

    UdpReceiver receiver;
    if (! receiver.open (kUdpPort))
    {
        std::fprintf (stderr, "Port %d is busy: is Duck's Fizz already running?\n", kUdpPort);
#ifdef _WIN32
        MessageBoxA (nullptr, "Duck's Fizz is already running (UDP port 47800 is in use).", "Duck's Fizz", MB_ICONINFORMATION);
#endif
        return 1;
    }

    TrackStore store;
    Demo demoSource;
    auto vr = VrOutput::create();
    auto window = headless ? nullptr : PreviewWindow::create (previewWidth, previewHeight);

    Canvas grid (Layout::width, Layout::height);
    Canvas meter (Layout::meterWidth, Layout::meterHeight);
    Canvas waiting (Layout::width, Layout::height);
    Canvas preview (previewWidth, previewHeight);
    std::vector<Canvas> trackCanvases (TrackStore::maxSlots, Canvas (Layout::width, Layout::height));
    std::vector<bool> slotShown (TrackStore::maxSlots, false);

    // Bake every text size used while drawing layers, so tracks can be drawn in parallel.
    Canvas::prepareFontSizes ({ 17, 19, 21, 23, 24, 26, 32, 34, 64 });

    drawGrid (grid);
    drawWaiting (waiting);

    bool vrWasConnected = false;
    bool waitingShown = false;
    double nextVrTry = 0;
    int frame = 0;
    const int headlessFrames = (int) (framesPerSecond * 3);

    const auto start = std::chrono::steady_clock::now();
    auto nextFrame = start;
    double lastTime = 0;

    for (;;)
    {
        const double now = headless ? frame / framesPerSecond
                                    : std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count();
        const float dt = (float) std::max (0.0, now - lastTime);
        lastTime = now;

        if (demo)
            demoSource.sendFrame (now);

        // 1. Take in everything the plugins sent since last frame.
        uint8_t buffer[2048];
        SpectrumFrame spectrum;
        MeterFrame meterFrame;

        while (const size_t got = receiver.read (buffer, sizeof (buffer)))
        {
            switch (parsePacket (buffer, got, spectrum, meterFrame))
            {
                case PacketType::spectrum: store.onSpectrum (spectrum, now); break;
                case PacketType::meter:    store.onMeter (meterFrame, now); break;
                case PacketType::none:     break;
            }
        }

        store.tick (now, dt);

        // 2. SteamVR: connect when it is running, put everything in front of the user.
        if (useVr && ! headless && ! vr->isConnected() && now >= nextVrTry)
        {
            vr->connect();
            nextVrTry = now + 3.0;
        }

        const bool vrOn = vr->isConnected();
        const bool vrJustConnected = vrOn && ! vrWasConnected;
        vrWasConnected = vrOn;

        if (vrJustConnected)
        {
            vr->recentre();
            vr->submit (gridLayer, grid);
            std::fill (slotShown.begin(), slotShown.end(), false);
            waitingShown = false;
        }

        if (window)
        {
            bool viewChanged = false;

            for (auto command : window->takeCommands())
            {
                using C = PreviewWindow::Command;
                auto& ranges = Layout::ranges;
                const int count = (int) (sizeof (ranges) / sizeof (ranges[0]));
                int idx = 0;
                while (idx < count - 1 && ranges[idx] < Layout::rangeDb) ++idx;

                switch (command)
                {
                    case C::recentre:  if (vrOn) vr->recentre(); break;
                    case C::levelUp:   Layout::topDb += 3; viewChanged = true; break;
                    case C::levelDown: Layout::topDb -= 3; viewChanged = true; break;
                    case C::zoomIn:    Layout::rangeDb = ranges[std::max (0, idx - 1)]; viewChanged = true; break;
                    case C::zoomOut:   Layout::rangeDb = ranges[std::min (count - 1, idx + 1)]; viewChanged = true; break;
                }
            }

            if (viewChanged)
            {
                clampView();
                saveView();
                drawGrid (grid);
                drawWaiting (waiting);
                if (vrOn)
                    vr->submit (gridLayer, grid);
                store.markAllChanged();
                waitingShown = false;
            }
        }

        // 3. Draw what changed.
        std::vector<bool> slotUsed (TrackStore::maxSlots, false);
        std::vector<std::pair<int, const Canvas*>> layers;

        std::vector<Track*> toDraw;

        for (auto& t : store.tracks())
        {
            slotUsed[(size_t) t->slot] = true;
            layers.emplace_back (t->slot, &trackCanvases[(size_t) t->slot]);

            if (t->changed || vrJustConnected || ! slotShown[(size_t) t->slot])
                toDraw.push_back (t.get());
        }

        // Each layer is independent, so draw them on several cores at once.
        {
            std::vector<std::future<void>> jobs;
            for (size_t i = 1; i < toDraw.size(); ++i)
                jobs.push_back (std::async (std::launch::async, [&, t = toDraw[i]] { drawTrack (trackCanvases[(size_t) t->slot], *t); }));
            if (! toDraw.empty())
                drawTrack (trackCanvases[(size_t) toDraw[0]->slot], *toDraw[0]);
            for (auto& j : jobs)
                j.get();
        }

        for (Track* t : toDraw)
        {
            t->changed = false;
            if (vrOn)
                vr->submit (firstTrackLayer + t->slot, trackCanvases[(size_t) t->slot]);
            slotShown[(size_t) t->slot] = true;
        }

        std::sort (layers.begin(), layers.end());

        for (int s = 0; s < TrackStore::maxSlots; ++s)
            if (! slotUsed[(size_t) s] && slotShown[(size_t) s])
            {
                if (vrOn)
                    vr->hide (firstTrackLayer + s);
                slotShown[(size_t) s] = false;
            }

        // "Waiting for Cubase" on the first layer when nothing is connected.
        const bool nothing = store.tracks().empty();
        if (nothing)
            layers.emplace_back (0, &waiting);

        if (vrOn && nothing != waitingShown)
        {
            if (nothing) vr->submit (firstTrackLayer, waiting);
            waitingShown = nothing;
        }

        if (frame % 9 == 0 || vrJustConnected)   // the mastering panel: 10 times a second
        {
            drawMeterPanel (meter, store, store.hasMeter (now));
            if (vrOn)
                vr->submit (meterLayer, meter);
        }

        // 4. Preview window at 30 frames a second.
        if (window && frame % 3 == 0)
        {
            composePreview (preview, grid, layers, meter);
            window->show (preview);
            window->setStatus (vrOn ? "Duck's Fizz - showing in VR (press R to recentre)"
                                    : "Duck's Fizz - SteamVR not running (preview only)");
        }

        if (vrOn && ! vr->poll())
            break;   // SteamVR is closing

        if (window && ! window->pump())
            break;   // window closed

        ++frame;

        if (headless)
        {
            if (frame >= headlessFrames)
            {
                composePreview (preview, grid, layers, meter);
                drawMeterPanel (meter, store, store.hasMeter (now));
                composePreview (preview, grid, layers, meter);
                stbi_write_png (pngPath.c_str(), preview.width(), preview.height(), 4, preview.pixels(), preview.width() * 4);
                std::printf ("wrote %s (%zu tracks)\n", pngPath.c_str(), store.tracks().size());
                break;
            }
            continue;
        }

        nextFrame += std::chrono::microseconds ((long long) (1e6 / framesPerSecond));
        const auto t = std::chrono::steady_clock::now();
        if (nextFrame < t)
            nextFrame = t;
        std::this_thread::sleep_until (nextFrame);
    }

    return 0;
}

#ifdef _WIN32
int WINAPI WinMain (HINSTANCE, HINSTANCE, LPSTR, int)
{
    timeBeginPeriod (1);   // accurate 90 fps pacing
    const int result = runApp (__argc, __argv);
    timeEndPeriod (1);
    return result;
}
#else
int main (int argc, char** argv)
{
    return runApp (argc, argv);
}
#endif
