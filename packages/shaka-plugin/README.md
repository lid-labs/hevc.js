# @hevcjs/shaka-plugin

HEVC/H.265 playback plugin for [Shaka Player](https://github.com/shaka-project/shaka-player). Registers a custom Shaka `Transmuxer` that ingests HEVC fMP4 segments and emits H.264 fMP4 that any browser can play via MSE.

Tracks issue [#101](https://github.com/lid-labs/hevc.js/issues/101).

## Install

```bash
npm install @hevcjs/shaka-plugin shaka-player
```

## Usage

```js
import shaka from 'shaka-player';
import { registerHevcTransmuxer } from '@hevcjs/shaka-plugin';

const handle = registerHevcTransmuxer(shaka, {
  workerUrl: '/transcode-worker.js',
  wasmUrl:   '/hevc-decode.js',
});

const player = new shaka.Player();
await player.attach(document.querySelector('video'));
handle.attachComputeAware(player);          // compute-aware ABR (on by default)
await player.load('https://example.com/stream/manifest.mpd');

// later: handle(); // unregisters transmuxer AND detaches compute-aware
```

`handle` is callable for backward compatibility (`handle()` unregisters), and exposes `handle.unregister()` / `handle.attachComputeAware(player, options?)` for explicit control. The unified teardown tears down both the transmuxer registration and any active compute-aware listener.

## Compute-aware ABR

The plugin watches per-segment transcode `speedX` (`segDurMs / wallClockMs`). When the device can't keep up, it asks Shaka to narrow its variant ceiling via `player.configure({ abr: { restrictions } })` — Shaka's own bandwidth-based ABR keeps picking freely from what's left. **On by default.**

```js
// Tune the decider (defaults: measureWindow 2, lowerAfter 1, raiseAfter 6, targetSpeedX 1.3)
registerHevcTransmuxer(shaka, {
  adaptiveCompute: { targetSpeedX: 1.5, lowerAfter: 2 },
});

// Telemetry hook — fires per segment, not just on cap changes
handle.attachComputeAware(player, {
  onObservation: (stat, avgSpeedX, capIndex, reason) => {
    console.log(`speedX=${stat.speedX.toFixed(2)} cap=${capIndex} (${reason})`);
  },
});

// Opt out
registerHevcTransmuxer(shaka, { adaptiveCompute: false });
```

Options passed at `attachComputeAware` time merge on top of options passed at register time — convenient when `onObservation` is only known once the UI exists.

## Performance & tuning

Shaka's `Transmuxer.transmux()` contract returns one `Uint8Array` per segment — in 5.x as in 4.x, where its `TransmuxerOutput` form is `{data, init}`, still one buffer — so the buffered range can only grow in whole-segment jumps. On hardware where WASM transcoding runs near real time, the playback head skirts the edge of that range: playback stutters in a few-second rhythm even though the buffer is contiguous and nothing is out of spec. The dash.js plugin does not show this, because it appends transcoded chunks to MSE progressively as the encoder emits them.

A deeper buffer gives transcoding room to stay ahead:

```js
import { registerHevcTransmuxer, recommendedBufferConfig } from '@hevcjs/shaka-plugin';

const player = new shaka.Player();
player.configure(recommendedBufferConfig());   // before load()
await player.load(manifestUrl);
```

That raises `streaming.bufferingGoal` to 30s, against Shaka's default of 10. Startup takes longer to fill the buffer, in exchange for playback that absorbs slower-than-real-time stretches instead of stalling on them. `configure()` deep-merges, so the rest of your configuration is untouched; only a later `configure()` setting `bufferingGoal` itself would override it.

It leaves `rebufferingGoal` alone on purpose. That setting decides whether Shaka gates playback on buffer depth at all — it defaults to 0 on Shaka 5, where the buffer poller never runs and the playback rate is never held back. Turning it on would mean that a device transcoding at around real time freezes until the goal is re-accumulated, trading a stutter for a longer hard stall. Raise it only if you have measured that it helps on your content and hardware.

This is a mitigation, not a cure: it buys headroom, it does not make transcoding faster. If `speedX` stays below 1 for long enough, the buffer drains whatever its depth. Two things help there:

- **Use the Worker** (`workerUrl`), which keeps decoding off the main thread.
- **Leave compute-aware ABR on** (the default), so the variant ceiling drops when the device cannot keep up.

### How fast the cap reaches the screen

Compute-aware ABR narrows `abr.restrictions`, which Shaka honours at its next ABR decision — and `SimpleAbrManager` declines to take one while `abr.switchInterval` has not elapsed. At Shaka's default of 8s, a cap that fired on time can sit unapplied for several segments, and every one of them is transcoded at the resolution the cap already rejected. Measured against one deployment on a device transcoding at ~0.4x, six runs per setting: the variant on screen obeyed the cap after 9.3-9.9s at Shaka's default, against 3.3-6.9s at 2s. What is left at 2s is the rate segments arrive at — ~5s for 2s of media at 0.4x — so lowering it further buys nothing.

`recommendedPlayerConfig()` therefore carries `abr.switchInterval: 2` — about one segment for this pipeline — alongside the buffer depth:

```js
import { registerHevcTransmuxer, recommendedPlayerConfig } from '@hevcjs/shaka-plugin';

const player = new shaka.Player();
player.configure(recommendedPlayerConfig());   // before load()
```

The plugin does not set this behind your back, deliberately: `switchInterval` governs network-driven ABR as well as the cap, so it stays yours. If you would rather the adapter set it, pass the value when attaching — it only ever lowers it, so a player already more reactive keeps its own:

```js
handle.attachComputeAware(player, { switchInterval: 2 });
```

Going below 2s buys nothing: ABR decisions ride on segment arrivals, and 2s of media at ~0.4x transcode arrives every ~5s. That ~5s is the floor, and it is set by decode throughput rather than by this setting. The cap has its own hysteresis (`raiseAfter` defaults to 6 windows against `lowerAfter` 1), so a shorter interval does not make it oscillate.

`recommendedBufferConfig()` still exists and still returns buffer settings only; it is deprecated in favour of `recommendedPlayerConfig()`.

`subscribeSegmentStat` reports the per-segment `speedX` if you want to see where a given device actually lands.

## How It Works

Shaka exposes a `TransmuxerEngine` that lets plugins convert one container/codec into another before MSE sees the bytes. This package follows the same pattern as Shaka's built-in `AacTransmuxer`:

1. `registerHevcTransmuxer(shaka)` calls `shaka.transmuxer.TransmuxerEngine.registerTransmuxer()` for `video/mp4; codecs="hev1"` and `hvc1`.
2. When Shaka encounters HEVC content it can't play natively, it instantiates `HevcTransmuxer` and feeds it segments via `transmux(data, stream, reference, duration)`.
3. The transmuxer decodes HEVC via `@hevcjs/core` (WASM) and re-encodes to H.264 via WebCodecs, returning an MSE-ready fMP4 segment.
4. A segment that fails to transcode rejects with a `shaka.util.Error` (`CRITICAL`, `MEDIA`, `TRANSMUXING_FAILED` = 3018), as Shaka's built-in transmuxers do: `error.data[0]` is the segment URI and `error.data[1]` the original error (with `workerUrl`, an `Error` carrying its message). A WebCodecs encoder that stops answering fails the segment after 10 s without output, instead of stalling playback with no error.

## Requirements

- Chrome 94+, Edge 94+, or Firefox with WebCodecs H.264 encoding support
- Secure Context (HTTPS or localhost)
- shaka-player >= 4.0.0

## License

MIT
