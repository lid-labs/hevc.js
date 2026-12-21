// Shared helpers for the demo pages. Loaded via <script src> before each
// page's inline script (no bundler for the inline demo scripts).
(function (global) {
  // Loopback hostnames — used only when the page itself is served from
  // loopback (local dev / the cross-origin E2E test on 127.0.0.1).
  var LOOPBACK = ["localhost", "127.0.0.1", "[::1]"];
  var pageIsLoopback = LOOPBACK.indexOf(location.hostname) !== -1;

  /**
   * Validate a transcoder-asset URL override (?workerUrl=, ?wasmUrl=,
   * ?wasmBinaryUrl=). Accepts ONLY the page's own origin (same protocol),
   * or a loopback origin when the page is itself on loopback. Everything
   * else is rejected — including public CDNs, which serve arbitrary
   * third-party scripts: @hevcjs/core wraps a cross-origin worker in a
   * same-origin blob and executes it, so an attacker-controlled workerUrl
   * from a shared link would be a script-execution gadget on this origin.
   * `'off'` is a sentinel ("no worker / main thread") → undefined, no warn.
   */
  function safeAssetUrl(value, name) {
    if (!value || value === "off") return undefined;
    try {
      var u = new URL(value, location.href);
      if (u.origin === location.origin && u.protocol === location.protocol) return value;
      if (pageIsLoopback &&
          (u.protocol === "http:" || u.protocol === "https:") &&
          LOOPBACK.indexOf(u.hostname) !== -1) {
        return value;
      }
    } catch (_) { /* malformed URL → warn below */ }
    console.warn("[demo] ignoring " + name + "=" + value + " (origin not allowed)");
    return undefined;
  }

  /**
   * Mirror the resolution the video element actually decodes into `el`.
   *
   * The other readouts name the variant the player decided to fetch, which
   * is not necessarily what reaches the screen: on an ABR switch the two
   * parted ways for a whole stream (issue #258). `resize` fires whenever the
   * intrinsic dimensions change, so the screen always has the last word.
   */
  function trackDecodedResolution(video, el) {
    function show() {
      el.textContent = "on screen: " +
        (video.videoWidth ? video.videoWidth + "x" + video.videoHeight : "—");
    }
    video.addEventListener("resize", show);
    video.addEventListener("loadedmetadata", show);
    video.addEventListener("emptied", show);
    show();
  }

  /**
   * Mark the preset the page is currently on. Each page's loader calls it, so a
   * manual click moves the marker too, not only the load on arrival.
   */
  function markActivePreset(url) {
    var buttons = document.querySelectorAll(".demo-presets .demo-btn[data-src]");
    for (var i = 0; i < buttons.length; i++) {
      buttons[i].classList.toggle("demo-btn-active", !!url && buttons[i].dataset.src === url);
    }
  }

  /**
   * Load the first preset on arrival, so the player shows media instead of an
   * empty box. `load` is the page's own loader, called without autoplay: browsers
   * block it unmuted anyway, and what matters here is the first frame.
   *
   * ?autoload=0 opts out. The E2E helpers pass it, so their own preset clicks stay
   * the only load — otherwise two loads would race, and `waitUntil: networkidle`
   * would wait on a stream the test never asked for.
   */
  function autoloadFirstPreset(load) {
    if (new URLSearchParams(location.search).get("autoload") === "0") return;
    function start() {
      initTranscodeToggle();
      var first = document.querySelector(".demo-presets .demo-btn[data-src]");
      if (first) load(first.dataset.src, { autoplay: false });
    }
    // The inline script calling this may run before or after DOMContentLoaded,
    // depending on where the page puts its <script>: a listener alone would never
    // fire in the second case.
    if (document.readyState === "loading") {
      document.addEventListener("DOMContentLoaded", start);
    } else {
      start();
    }
  }

  /**
   * Set up the "Force transcoding" toggle.
   *
   * Disable it where it cannot work. The intercept patches classic MediaSource,
   * and iPhone Safari exposes only ManagedMediaSource (iOS 17.1+), so checking
   * the box there used to start a load that stopped with an error message. Say
   * so on the label instead, before the click. A page whose toggle carries
   * `data-managed-mse-ok` is exempt: Shaka's forceTransmux feeds its own
   * SourceBuffers and never goes through the intercept.
   *
   * `?force=1` then checks the box, so a forced-transcode run can be started
   * from a link — on iPhone there is no other way to reach the toggle's state
   * before the autoloaded preset starts. Idempotent: autoloadFirstPreset calls
   * it again so the order of the two DOMContentLoaded listeners does not matter.
   */
  function initTranscodeToggle() {
    var box = document.getElementById("force-transcode");
    if (!box) return;
    if (typeof MediaSource === "undefined" && !box.hasAttribute("data-managed-mse-ok")) {
      var label = document.querySelector('label[for="force-transcode"]');
      box.checked = false;
      box.disabled = true;
      if (label) {
        label.textContent =
          "Force transcoding — unavailable here: this browser exposes only " +
          "ManagedMediaSource, which the intercept cannot patch. HEVC plays natively.";
      }
      return;
    }
    if (new URLSearchParams(location.search).get("force") === "1") box.checked = true;
  }

  // Runs on load for every page carrying the toggle; the inline script may run
  // before or after DOMContentLoaded, so handle both as autoloadFirstPreset does.
  if (document.readyState === "loading") {
    document.addEventListener("DOMContentLoaded", initTranscodeToggle);
  } else {
    initTranscodeToggle();
  }

  global.hevcDemo = {
    safeAssetUrl: safeAssetUrl,
    trackDecodedResolution: trackDecodedResolution,
    markActivePreset: markActivePreset,
    autoloadFirstPreset: autoloadFirstPreset,
  };
})(window);
