// Run with Node.js. The fixtures have no network access or browser profile.
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { runInNewContext } from "node:vm";

function read(name) {
    return readFileSync(new URL(name, import.meta.url), "utf8");
}

const manifest = JSON.parse(read("./addon/manifest.json"));
assert.equal(manifest.version, "0.4.0");
assert.deepEqual(manifest.permissions, ["nativeMessaging"]);
assert.deepEqual(manifest.content_scripts[0].matches, ["https://music.youtube.com/*"]);
assert(read("./host.cpp").includes(manifest.browser_specific_settings.gecko.id));

function listener() {
    return {addListener(callback) { this.call = callback; }};
}

function port() {
    return {
        name: "song", onMessage: listener(), onDisconnect: listener(),
        sent: [], postMessage(packet) { this.sent.push(packet); },
        disconnect() { this.closed = true; }
    };
}

const tab = port();
const media = {readyState: 4, paused: false};
// Reading either clock would give the duration or position of a longer stream.
for (const name of ["currentTime", "duration"])
    Object.defineProperty(media, name, {get() { throw new Error("Read the song clock from the playback bar."); }});
const events = {};
let tick, ad = false, clicks = 0;
const timers = [];
let title = "Singing in June";
let clock = "0:32 / 2:59";
let slider;
const bar = {
    querySelector(selector) {
        if (selector === ".title") return {textContent: title};
        if (selector === ".time-info") return clock === null ? null : {textContent: clock};
        if (selector === "#progress-bar") return slider;
        if (selector.startsWith(".byline")) return {textContent: "The Trio • An Album • 1988"};
        if (selector.startsWith("#thumbnail")) return {src: "https://example.test/a.jpg"};
        if (selector === ".next-button") return {click() { ++clicks; }};
    }
};

const context = {
    document: {
        querySelector(selector) {
            if (selector === "ytmusic-player-bar") return bar;
            if (selector === "#movie_player.ad-showing") return ad;
            if (selector.includes("video")) return media;
        },
        addEventListener(event, callback) { events[event] = callback; }
    },
    URL,
    location: {href: "https://music.youtube.com/watch?v=example&list=private"},
    setInterval(callback) { tick = callback; },
    setTimeout(callback) { timers.push(callback); },
    chrome: {runtime: {connect() { return tab; }}}
};
runInNewContext(read("./addon/song.js"), context);
assert.deepEqual(JSON.parse(JSON.stringify(tab.sent[0])), {
    title: "Singing in June", artist: "The Trio", album: "An Album", year: "1988",
    durationMs: 179000, positionMs: 32000, playing: true, id: "example",
    artUrl: "https://example.test/a.jpg"
});
tab.onMessage.call("Next");
tab.onMessage.call("NotACommand");
assert.equal(clicks, 1);
media.paused = true;
events.pause();
assert.equal(tab.sent.at(-1).playing, false);
function expectTime(position, duration) {
    const message = tab.sent.at(-1);
    assert.equal(message.title, title);
    assert.equal(message.positionMs, position);
    assert.equal(message.durationMs, duration);
}
function settle() {
    for (const callback of timers.splice(0)) callback();
    assert.equal(timers.length, 0);
}
expectTime(32000, 179000);
media.paused = false;
clock = "2:58 / 2:59";
events.seeked();
expectTime(178000, 179000);

// Metadata arrives first, while playback of the underlying stream continues.
title = "A quiet bridge";
context.location.href = "https://music.youtube.com/watch?v=bridge";
tick();
expectTime(-1, 0);
clock = "2:59 / 2:59";
tick();
expectTime(-1, 0);
clock = "0:00 / 2:59";
tick();
expectTime(0, 0);
clock = "0:00 / 4:32";
settle();
expectTime(0, 272000);
clock = "1:15 / 4:32";
events.seeked();
expectTime(75000, 272000);

// Two consecutive songs may have exactly the same total duration.
title = "Same length";
clock = "0:00 / 4:32";
tick();
settle();
expectTime(0, 272000);
clock = "4:31 / 4:32";
tick();
expectTime(271000, 272000);

// Here the clock resets before the title. Do not report a replay of the old title.
const beforeChange = tab.sent.length;
clock = "0:00 / 1:02:03";
tick();
assert.equal(tab.sent.length, beforeChange);
title = "The long song";
settle();
expectTime(0, 3723000);
clock = "1:02:02 / 1:02:03";
tick();
expectTime(3722000, 3723000);
clock = "0:00 / 1:02:03";
tick();
settle();
expectTime(0, 3723000);

// Missing, partial, inconsistent and localized readings.
clock = null;
tick();
expectTime(-1, 0);
clock = "--:-- / 1:02:03";
tick();
expectTime(-1, 3723000);
clock = "1:11 / --:--";
tick();
expectTime(71000, 0);
clock = "0:67 / 0:00";
tick();
expectTime(-1, 0);
clock = "2:01 / 1:59";
tick();
expectTime(-1, 0);
clock = "٠:٠٢\u200e\u00a0/\u00a0٢:٥٩";
tick();
expectTime(2000, 179000);

// Some bar layouts expose the slider but no readable clock text.
clock = null;
const attributes = {"aria-valuenow": "19.75", "aria-valuemax": "179"};
slider = {getAttribute: name => attributes[name] ?? null};
tick();
expectTime(19750, 179000);
attributes["aria-valuetext"] = "75%";
tick();
expectTime(-1, 0);
delete attributes["aria-valuetext"];
attributes["aria-valuenow"] = "NaN";
tick();
expectTime(-1, 179000);
attributes["aria-valuenow"] = "183";
tick();
expectTime(-1, 0);
slider = {getAttribute: () => null, value: 45, max: 179};
tick();
expectTime(45000, 179000);
clock = "0:48 / 2:59";
tick();
expectTime(48000, 179000);
ad = true;
tick();
assert.equal(Object.keys(tab.sent.at(-1)).length, 0);

const host = port();
const runtime = {
    onConnect: listener(),
    connectNative(name) {
        assert.equal(name, "prettypresenterbridge");
        return host;
    }
};
runInNewContext(read("./addon/connection.js"), {browser: {runtime}});
const privateTab = port();
privateTab.sender = {tab: {incognito: true}, url: context.location.href};
runtime.onConnect.call(privateTab);
assert(privateTab.closed);
const normalTab = port();
normalTab.sender = {tab: {incognito: false}, url: context.location.href};
runtime.onConnect.call(normalTab);
normalTab.onMessage.call(tab.sent[0]);
assert.equal(host.sent[0].title, "Singing in June");
host.onMessage.call({action: "PlayPause"});
host.onMessage.call({action: "NotACommand"});
assert.deepEqual(normalTab.sent, ["PlayPause"]);
normalTab.onDisconnect.call();
assert(host.closed);
console.log("Playback bar timing, song changes, repeats, pause, seeking, ads, private tabs and controls passed.");
