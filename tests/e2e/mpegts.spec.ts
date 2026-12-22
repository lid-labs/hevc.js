import { test, expect } from '@playwright/test';
import {
  collectConsoleErrors,
  loadDemoPage,
  loadPreset,
  assertStatus,
  assertNoWasmCrash,
  enableForceTranscode,
  getLog,
} from './helpers';

/**
 * mpegts.js plays HEVC over MPEG-TS and FLV through the core MSE intercept
 * alone, with no plugin (#395). Rendered video frames are what is checked, not
 * currentTime: when the video SourceBuffer is refused, the AAC track alone
 * keeps currentTime moving on a black picture.
 */
test.describe('mpegts.js Player', () => {
  test('page loads without fatal errors', async ({ page }) => {
    const errors = collectConsoleErrors(page);
    await loadDemoPage(page, 'mpegts.html');

    await assertStatus(page, /Ready/);
    const fatalErrors = errors.filter(
      (e) =>
        !e.includes('VideoEncoder') &&
        !e.includes('NotSupportedError') &&
        !e.includes('404') &&
        !e.includes('Failed to load resource')
    );
    expect(fatalErrors).toHaveLength(0);
  });

  for (const preset of [
    { label: 'MPEG-TS 720p + audio (10s)', name: 'MPEG-TS' },
    { label: 'FLV 720p + audio (10s)', name: 'FLV' },
  ]) {
    test(`${preset.name} — forced WASM transcode renders video frames`, async ({ page }) => {
      test.setTimeout(60_000);
      const errors = collectConsoleErrors(page);

      await loadDemoPage(page, 'mpegts.html');
      await enableForceTranscode(page);
      await loadPreset(page, preset.label);

      await page.waitForFunction(
        () => {
          const v = document.querySelector<HTMLVideoElement>('#player');
          return !!v && v.getVideoPlaybackQuality().totalVideoFrames > 30 && v.videoWidth > 0;
        },
        { timeout: 45_000 },
      );

      const log = await getLog(page);
      expect(log).toContain('creating H.264 proxy');
      expect(log).toContain('Worker transcoder ready');
      assertNoWasmCrash(errors);
    });
  }
});
