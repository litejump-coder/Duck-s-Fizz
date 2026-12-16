# Duck's Fizz spectrum protocol (v2)

## Plugin -> bridge (UDP, 127.0.0.1:47800)

One spectrum datagram per analysis frame (90 per second per plugin instance).
All numbers are little-endian.

| Offset | Size | Field |
|-------:|-----:|-------|
| 0 | 4 | Magic `DFZ1` (ASCII) |
| 4 | 1 | Protocol version, `2` |
| 5 | 1 | Flags. Bit 0: reserved. Bit 1: the track colour came from the DAW. Bit 2: this tap is on the Stereo Out (master) |
| 6 | 2 | `n`, number of bands (240) |
| 8 | 4 | Instance id (random per plugin instance) |
| 12 | 4 | Track colour, `0xAARRGGBB` |
| 16 | 4 | Frame sequence number |
| 20 | 4 | Sample rate (Hz, u32) |
| 24 | 1 | `L`, length of track name in bytes (UTF-8, max 63) |
| 25 | L | Track name |
| 25+L | 2n | Mid level per band, u16 |
| 25+L+2n | 2n | Side level per band, u16 |

Levels are hundredths of a dB above -120 dBFS: `dB = -120 + value / 100`.
(0.01 dB steps keep lines smooth even on the 6 dB fine-detail zoom.)

Bands are spaced logarithmically from 20 Hz to 20 kHz:
`f(i) = 20 * 1000^(i / (n - 1))`.

Mid is `(L + R) / 2`, side is `(L - R) / 2`, both Hann-windowed 4096-point FFTs.
Each band holds the loudest FFT bin inside it (so narrow peaks stay sharp).

## Stereo Out meter packet (UDP, same port, 10 per second)

Sent only by a tap whose Role is "Stereo Out".

| Offset | Size | Field |
|-------:|-----:|-------|
| 0 | 4 | Magic `DFM1` |
| 4 | 1 | Version `1` |
| 5 | 1 | Flags (0) |
| 6 | 2 | Number of values (12) |
| 8 | 4 | Instance id |
| 12 | 48 | 12 x float32: momentary, short-term, integrated LUFS; true peak L (3 s), R (3 s), max (dBTP); RMS L, R (dB); correlation; balance R-L (dB); side/mid (dB); side/mid below 120 Hz (dB). -200 means "no reading". |

## Overlay -> headset (future standalone app) (WebSocket, binary)

Not used yet. A later standalone Pico/Quest app would get the same packets
relayed over Wi-Fi, about 90 times per second, one message each:

| Size | Field |
|-----:|-------|
| 2 | Number of packets `k` |
| then `k` times: 2 bytes length, then the plugin datagram unchanged |

Taps that have sent nothing for 1.5 seconds are dropped.
