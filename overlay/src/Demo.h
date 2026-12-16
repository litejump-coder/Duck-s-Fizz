#pragma once
// Demo mode: pretends to be Cubase with a few tracks and a Stereo Out, so you can
// try the display (in the headset or the preview window) without opening Cubase.

namespace dfz
{
class Demo
{
public:
    /** Sends one frame of fake taps to the overlay's own UDP port. */
    void sendFrame (double timeSeconds);

private:
    unsigned sequence = 0;
    int meterCountdown = 0;
};
} // namespace dfz
