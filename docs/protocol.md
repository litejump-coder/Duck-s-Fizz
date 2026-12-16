# Duck's Fizz spectrum protocol (v1)

## Plugin -> bridge (UDP, 127.0.0.1:47800)

One datagram per analysis frame (about 60 per second per plugin instance).
All numbers are little-endian.

| Offset | Size | Field |
|-------:|-----:|-------|
| 0 | 4 | Magic `DFZ1` (ASCII) |
| 4 | 1 | Protocol version, `1` |
| 5 | 1 | Flags. Bit 0: reserved. Bit 1: the track colour came from the DAW. Bit 2: this tap is on the Stereo Out (master) |
| 6 | 2 | `n`, number of bands (240) |
| 8 | 4 | Instance id (random per plugin instance) |
| 12 | 4 | Track colour, `0xAARRGGBB` |
| 16 | 4 | Frame sequence number |
| 20 | 4 | Sample rate (Hz, u32) |
| 24 | 1 | `L`, length of track name in bytes (UTF-8, max 63) |
| 25 | L | Track name |
| 25+L | n | Mid level per band, u8 |
| 25+L+n | n | Side level per band, u8 |

Level bytes map linearly from -96 dB (0) to 0 dBFS (240); values above 240 mean
above 0 dBFS (up to +6 dB at 255). So 1 step = 0.4 dB.

Bands are spaced logarithmically from 20 Hz to 20 kHz:
`f(i) = 20 * 1000^(i / (n - 1))`.

Mid is `(L + R) / 2`, side is `(L - R) / 2`, both Hann-windowed 4096-point FFTs.
Each band holds the loudest FFT bin inside it (so narrow peaks stay sharp).

## Bridge -> headset (WebSocket, binary)

About 60 times per second the bridge sends one message:

| Size | Field |
|-----:|-------|
| 2 | Number of packets `k` |
| then `k` times: 2 bytes length, then the plugin datagram unchanged |

Tracks that have sent nothing for 1.5 seconds are dropped.
