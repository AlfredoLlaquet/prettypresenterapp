"use strict";

(() => {
    const api = globalThis.browser ?? globalThis.chrome;
    if (api.extension?.inIncognitoContext) return;

    const selectors = {
        PlayPause: "#play-pause-button, .play-pause-button",
        Next: ".next-button",
        Previous: ".previous-button"
    };
    const playerBar = () => document.querySelector("ytmusic-player-bar");
    const text = node => node?.textContent?.trim() ?? "";
    const milliseconds = (seconds, fallback) =>
        Number.isFinite(seconds) ? Math.round(seconds * 1000) : fallback;

    function snapshot() {
        const bar = playerBar();
        const video = document.querySelector("#movie_player video, video.html5-main-video");
        if (!bar || !video || video.ended || video.readyState < 1 ||
            document.querySelector("#movie_player.ad-showing")) return {};

        const labels = text(bar.querySelector(".byline, .subtitle")).split(/\s*[•·]\s*/);
        const title = text(bar.querySelector(".title")) || navigator.mediaSession?.metadata?.title;
        if (!title) return {};
        const album = labels[1] && !/^\d{4}$/.test(labels[1]) ? labels[1] : "";
        const image = bar.querySelector("#thumbnail img, img.image, img");
        return {
            title: title.slice(0, 2048),
            artist: (labels[0] || navigator.mediaSession?.metadata?.artist || "").slice(0, 2048),
            album: (album || navigator.mediaSession?.metadata?.album || "").slice(0, 2048),
            id: new URL(location.href).searchParams.get("v")?.slice(0, 64) ?? "",
            artUrl: (image?.currentSrc || image?.src || "").slice(0, 2048),
            playing: !video.paused,
            durationMs: milliseconds(video.duration, 0),
            positionMs: milliseconds(video.currentTime, -1)
        };
    }

    let port;
    let retryAt = 0;
    function update() {
        if (!port && Date.now() >= retryAt) {
            retryAt = Date.now() + 15000;
            try {
                port = api.runtime.connect({name: "song"});
                port.onDisconnect.addListener(() => {
                    void api.runtime.lastError;
                    port = null;
                });
                port.onMessage.addListener(action => {
                    if (Object.hasOwn(selectors, action))
                        playerBar()?.querySelector(selectors[action])?.click();
                });
            } catch {
                port = null;
            }
        }
        if (port) {
            try { port.postMessage(snapshot()); }
            catch { port = null; }
        }
    }

    for (const event of ["play", "pause", "ended", "seeked", "loadedmetadata"])
        document.addEventListener(event, update, true);
    setInterval(update, 1000);
    update();
})();
