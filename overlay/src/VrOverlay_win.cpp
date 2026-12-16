// SteamVR overlays, drawn with Direct3D 11 textures.
//
// Overlays are the method SteamVR gives for drawing on top of whatever VR app is
// running (the same one XSOverlay and OVR Toolkit use). With Virtual Desktop or
// Steam Link streaming SteamVR to a Quest or Pico, they show over the streamed game too.

#include "Draw.h"
#include "Platform.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>

#include <openvr.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace dfz
{
namespace
{
    constexpr int numLayers = 2 + 16;               // grid, mastering panel, 16 tracks
    constexpr float panelWidthMetres = 1.25f;
    constexpr float meterWidthMetres = panelWidthMetres * Layout::meterWidth / Layout::width;
    constexpr float distanceMetres = 1.0f;          // in front of your eyes
    constexpr float belowEyesMetres = 0.12f;
    constexpr float layerSpacingMetres = 0.03f;     // depth between track layers
    constexpr float layerRiseMetres = 0.004f;

    struct Mat34
    {
        float m[3][4] {};

        static Mat34 yawAt (float yaw, float x, float y, float z)
        {
            Mat34 r;
            const float c = std::cos (yaw), s = std::sin (yaw);
            r.m[0][0] = c;  r.m[0][1] = 0; r.m[0][2] = s;  r.m[0][3] = x;
            r.m[1][0] = 0;  r.m[1][1] = 1; r.m[1][2] = 0;  r.m[1][3] = y;
            r.m[2][0] = -s; r.m[2][1] = 0; r.m[2][2] = c;  r.m[2][3] = z;
            return r;
        }

        Mat34 operator* (const Mat34& o) const
        {
            Mat34 r;
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 4; ++j)
                {
                    float v = 0;
                    for (int k = 0; k < 3; ++k)
                        v += m[i][k] * o.m[k][j];
                    r.m[i][j] = v + (j == 3 ? m[i][3] : 0.0f);
                }
            return r;
        }

        vr::HmdMatrix34_t toVr() const
        {
            vr::HmdMatrix34_t out;
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 4; ++j)
                    out.m[i][j] = m[i][j];
            return out;
        }
    };

    template <typename T> void release (T*& p) { if (p) { p->Release(); p = nullptr; } }

    class SteamVrOverlays : public VrOutput
    {
    public:
        ~SteamVrOverlays() override { disconnect(); }

        bool connect() override
        {
            if (connected)
                return true;

            // Don't start SteamVR ourselves; only join it when it is already running.
            if (! vr::VR_IsRuntimeInstalled() || ! vr::VR_IsHmdPresent())
                return false;

            vr::EVRInitError err = vr::VRInitError_None;
            vr::VR_Init (&err, vr::VRApplication_Overlay);

            if (err != vr::VRInitError_None)
                return false;

            if (! createDevice())
            {
                vr::VR_Shutdown();
                return false;
            }

            layers.assign (numLayers, {});

            for (int i = 0; i < numLayers; ++i)
            {
                char key[64], name[64];
                std::snprintf (key, sizeof (key), "ducksfizz.layer.%d", i);
                std::snprintf (name, sizeof (name), "Duck's Fizz %d", i);

                if (vr::VROverlay()->CreateOverlay (key, name, &layers[(size_t) i].handle) != vr::VROverlayError_None)
                {
                    // An old copy may still own the key (e.g. after a crash): reuse it.
                    vr::VROverlay()->FindOverlay (key, &layers[(size_t) i].handle);
                }

                auto h = layers[(size_t) i].handle;
                vr::VROverlay()->SetOverlayWidthInMeters (h, i == 1 ? meterWidthMetres : panelWidthMetres);
                vr::VROverlay()->SetOverlaySortOrder (h, (uint32_t) (i == 1 ? 1 : (i == 0 ? 0 : i)));
            }

            connected = true;
            return true;
        }

        bool isConnected() const override { return connected; }

        void submit (int layer, const Canvas& canvas) override
        {
            if (! connected || layer < 0 || layer >= numLayers)
                return;

            auto& l = layers[(size_t) layer];

            if (l.texture == nullptr || l.width != canvas.width() || l.height != canvas.height())
            {
                release (l.texture);
                D3D11_TEXTURE2D_DESC desc {};
                desc.Width = (UINT) canvas.width();
                desc.Height = (UINT) canvas.height();
                desc.MipLevels = 1;
                desc.ArraySize = 1;
                desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
                desc.SampleDesc.Count = 1;
                desc.Usage = D3D11_USAGE_DEFAULT;
                desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

                if (FAILED (device->CreateTexture2D (&desc, nullptr, &l.texture)))
                    return;

                l.width = canvas.width();
                l.height = canvas.height();
            }

            context->UpdateSubresource (l.texture, 0, nullptr, canvas.pixels(), (UINT) canvas.width() * 4, 0);
            context->Flush();

            vr::Texture_t tex { (void*) l.texture, vr::TextureType_DirectX, vr::ColorSpace_Auto };
            vr::VROverlay()->SetOverlayTexture (l.handle, &tex);

            if (! l.visible)
            {
                vr::VROverlay()->ShowOverlay (l.handle);
                l.visible = true;
            }
        }

        void hide (int layer) override
        {
            if (! connected || layer < 0 || layer >= numLayers)
                return;

            auto& l = layers[(size_t) layer];
            if (l.visible)
            {
                vr::VROverlay()->HideOverlay (l.handle);
                l.visible = false;
            }
        }

        void recentre() override
        {
            if (! connected)
                return;

            vr::TrackedDevicePose_t pose {};
            vr::VRSystem()->GetDeviceToAbsoluteTrackingPose (vr::TrackingUniverseStanding, 0, &pose, 1);

            float x = 0, y = 1.2f, z = 0, yaw = 0;

            if (pose.bPoseIsValid)
            {
                const auto& m = pose.mDeviceToAbsoluteTracking.m;
                x = m[0][3]; y = m[1][3]; z = m[2][3];
                // Facing direction is the headset's -Z, flattened so the display stands upright.
                yaw = std::atan2 (m[0][2], m[2][2]);
            }

            // Overlays face their +Z, so using the headset's yaw makes them face you.
            const float fx = -std::sin (yaw), fz = -std::cos (yaw);
            const Mat34 base = Mat34::yawAt (yaw, x + fx * distanceMetres, y - belowEyesMetres, z + fz * distanceMetres);

            for (int i = 0; i < numLayers; ++i)
            {
                Mat34 local;

                if (i == 1)
                {
                    // Mastering panel to the right, turned in towards you.
                    local = Mat34::yawAt (-0.45f, panelWidthMetres / 2 + 0.06f + meterWidthMetres / 2 * 0.9f, 0.0f,
                                          meterWidthMetres / 2 * 0.43f);
                }
                else
                {
                    // Grid at the back; each track layer a little closer to you.
                    const int depth = i == 0 ? 0 : i - 1;
                    local = Mat34::yawAt (0.0f, 0.0f, depth * layerRiseMetres, depth * layerSpacingMetres);
                }

                const auto world = (base * local).toVr();
                vr::VROverlay()->SetOverlayTransformAbsolute (layers[(size_t) i].handle, vr::TrackingUniverseStanding, &world);
            }
        }

        bool poll() override
        {
            if (! connected)
                return true;

            vr::VREvent_t event;
            while (vr::VRSystem()->PollNextEvent (&event, sizeof (event)))
            {
                if (event.eventType == vr::VREvent_Quit)
                {
                    vr::VRSystem()->AcknowledgeQuit_Exiting();
                    disconnect();
                    return true;   // keep running in the preview window; reconnect when SteamVR returns
                }
            }

            return true;
        }

    private:
        struct Layer
        {
            vr::VROverlayHandle_t handle = vr::k_ulOverlayHandleInvalid;
            ID3D11Texture2D* texture = nullptr;
            int width = 0, height = 0;
            bool visible = false;
        };

        bool createDevice()
        {
            if (device != nullptr)
                return true;

            // Use the same graphics card SteamVR renders on.
            int32_t adapterIndex = 0;
            vr::VRSystem()->GetDXGIOutputInfo (&adapterIndex);

            IDXGIFactory1* factory = nullptr;
            IDXGIAdapter1* adapter = nullptr;

            if (SUCCEEDED (CreateDXGIFactory1 (__uuidof (IDXGIFactory1), (void**) &factory)))
                factory->EnumAdapters1 ((UINT) std::max (0, adapterIndex), &adapter);

            HRESULT hr = D3D11CreateDevice (adapter, adapter ? D3D_DRIVER_TYPE_UNKNOWN : D3D_DRIVER_TYPE_HARDWARE,
                                            nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &device, nullptr, &context);
            release (adapter);
            release (factory);
            return SUCCEEDED (hr);
        }

        void disconnect()
        {
            if (! connected)
                return;

            for (auto& l : layers)
            {
                if (l.handle != vr::k_ulOverlayHandleInvalid)
                    vr::VROverlay()->DestroyOverlay (l.handle);
                release (l.texture);
            }

            layers.clear();
            vr::VR_Shutdown();
            connected = false;
        }

        bool connected = false;
        std::vector<Layer> layers;
        ID3D11Device* device = nullptr;
        ID3D11DeviceContext* context = nullptr;
    };
}

std::unique_ptr<VrOutput> VrOutput::create() { return std::make_unique<SteamVrOverlays>(); }
} // namespace dfz
