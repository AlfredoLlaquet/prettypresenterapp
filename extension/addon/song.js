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
    const unknownTime = {positionMs: -1, durationMs: 0};

    function clockMilliseconds(value) {
        const parts = value.trim().match(/^(\d{1,6}):([0-5]\d)(?::([0-5]\d))?$/);
        if (!parts) return -1;
        const firstTwo = Number(parts[1]) * 60 + Number(parts[2]);
        const seconds = parts[3] === undefined ? firstTwo : firstTwo * 60 + Number(parts[3]);
        return seconds * 1000;
    }

    function sliderMilliseconds(slider, attribute, property) {
        const value = slider.getAttribute(attribute) ?? slider.getAttribute(property) ?? slider[property];
        if (!/^\d+(?:\.\d+)?$/.test(String(value))) return -1;
        const milliseconds = Math.round(Number(value) * 1000);
        return Number.isSafeInteger(milliseconds) ? milliseconds : -1;
    }

    // During gapless playback the video element can cover several songs.
    // The playback bar shows the clock of the individual song.
    function readTime(bar) {
        const label = text(bar.querySelector(".time-info")).normalize("NFKC")
            .replace(/[\u200e\u200f\u202a-\u202e\u2066-\u2069]/g, "")
            .replace(/[٠-٩۰-۹]/g, digit => String(digit.charCodeAt(0) & 15));
        const pair = label.split("/");
        if (pair.length === 2) {
            const positionMs = clockMilliseconds(pair[0]);
            const durationMs = clockMilliseconds(pair[1]);
            if (durationMs === 0 || (durationMs > 0 && positionMs > durationMs)) return unknownTime;
            if (positionMs >= 0 || durationMs > 0)
                return {positionMs, durationMs: Math.max(0, durationMs)};
        }

        const slider = bar.querySelector("#progress-bar");
        if (!slider || slider.getAttribute("aria-valuetext")?.includes("%")) return unknownTime;
        const positionMs = sliderMilliseconds(slider, "aria-valuenow", "value");
        const durationMs = sliderMilliseconds(slider, "aria-valuemax", "max");
        if (durationMs === 0 || (durationMs > 0 && positionMs > durationMs)) return unknownTime;
        return {positionMs, durationMs: Math.max(0, durationMs)};
    }

    let previousSong, previousTime, waitingForClock, waitingForTitle = false;
    function songTime(song, bar) {
        const time = readTime(bar);
        const changed = previousSong && (previousSong.title !== song.title ||
            (previousSong.artist && song.artist && previousSong.artist !== song.artist) ||
            (previousSong.id && song.id && previousSong.id !== song.id));
        previousSong = song;
        const old = previousTime;
        if (!old) {
            if (time.durationMs || time.positionMs >= 0) previousTime = time;
            return time;
        }
        const newLength = time.durationMs > 0 && time.durationMs !== old.durationMs;
        const newPosition = time.positionMs >= 0 && time.positionMs !== old.positionMs;

        // The title and clock can change in either order. Give a changing bar
        // another reading before counting a repeat or comparing recording lengths.
        if (changed) {
            waitingForClock = true;
            waitingForTitle = false;
        }
        if (waitingForClock) {
            if (!newLength && !newPosition) return unknownTime;
            // The final second of the earlier song can arrive after the next title.
            if (!newLength && old.durationMs > 3500 && old.positionMs >= old.durationMs - 2000 &&
                time.positionMs >= old.positionMs) return unknownTime;
            waitingForClock = false;
            if (newLength && !newPosition && old.positionMs > 0) time.positionMs = -1;
            if (!newLength && old.durationMs) {
                // A reset can precede the new duration, even for equal-length songs.
                time.durationMs = 0;
                setTimeout(update, 200);
            }
        } else if (waitingForTitle) {
            return null;
        } else if ((old.durationMs && newLength) ||
                   (old.durationMs > 3500 && old.positionMs >= old.durationMs - 2000 &&
                    time.positionMs >= 0 && time.positionMs <= 1800)) {
            waitingForTitle = true;
            setTimeout(() => {
                if (!waitingForTitle) return;
                waitingForTitle = false;
                previousTime = undefined;
                update();
            }, 200);
            return null;
        }
        if (time.durationMs || time.positionMs >= 0) previousTime = time;
        return time;
    }

    function snapshot() {
        const bar = playerBar();
        const video = document.querySelector("#movie_player video, video.html5-main-video");
        if (!bar || !video || video.ended || video.readyState < 1 ||
            document.querySelector("#movie_player.ad-showing")) return {};

        const labels = text(bar.querySelector(".byline, .subtitle")).split(/\s*[•·]\s*/);
        const title = text(bar.querySelector(".title")) || navigator.mediaSession?.metadata?.title;
        if (!title) return {};
        const year = labels.length > 1 && /^\d{4}$/.test(labels[labels.length - 1]) ? labels.pop() : "";
        const album = labels[1] || "";
        const image = bar.querySelector("#thumbnail img, img.image, img");
        const song = {
            year,
            title: title.slice(0, 2048),
            artist: (labels[0] || navigator.mediaSession?.metadata?.artist || "").slice(0, 2048),
            album: (album || navigator.mediaSession?.metadata?.album || "").slice(0, 2048),
            id: new URL(location.href).searchParams.get("v")?.slice(0, 64) ?? "",
            artUrl: (image?.currentSrc || image?.src || "").slice(0, 2048),
            playing: !video.paused
        };
        const time = songTime(song, bar);
        return time ? {...song, ...time} : null;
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
            try {
                const song = snapshot();
                if (song) port.postMessage(song);
            } catch { port = null; }
        }
    }

    for (const event of ["play", "pause", "ended", "seeked", "loadedmetadata"])
        document.addEventListener(event, update, true);
    setInterval(update, 1000);
    update();
})();
